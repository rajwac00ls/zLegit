#include <Windows.h>
#include <TlHelp32.h>
#include <iostream>
#include <string>
#include <vector>
#include <filesystem>

namespace fs = std::filesystem;

struct ProcessCandidate {
    DWORD pid = 0;
    std::wstring exeName;
    std::wstring windowTitle;
};

BOOL CALLBACK EnumWindowsProc(HWND hwnd, LPARAM lParam) {
    if (!IsWindowVisible(hwnd)) return TRUE;

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) return TRUE;

    wchar_t title[256] = {};
    GetWindowTextW(hwnd, title, 256);
    if (wcslen(title) == 0) return TRUE;

    auto* list = reinterpret_cast<std::vector<ProcessCandidate>*>(lParam);
    for (auto& item : *list) {
        if (item.pid == pid && item.windowTitle.empty()) {
            item.windowTitle = title;
        }
    }
    return TRUE;
}

std::vector<ProcessCandidate> FindJavaProcesses() {
    std::vector<ProcessCandidate> results;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return results;

    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"javaw.exe") == 0 ||
                _wcsicmp(pe.szExeFile, L"java.exe") == 0) {
                results.push_back({ pe.th32ProcessID, pe.szExeFile, L"" });
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);

    EnumWindows(EnumWindowsProc, reinterpret_cast<LPARAM>(&results));
    return results;
}

bool IsModuleLoaded(DWORD pid, const std::wstring& dllName) {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
    if (snap == INVALID_HANDLE_VALUE) return false;

    MODULEENTRY32W me{};
    me.dwSize = sizeof(me);
    bool found = false;
    if (Module32FirstW(snap, &me)) {
        do {
            if (_wcsicmp(me.szModule, dllName.c_str()) == 0) {
                found = true;
                break;
            }
        } while (Module32NextW(snap, &me));
    }
    CloseHandle(snap);
    return found;
}

fs::path ResolveDllPath(int argc, wchar_t* argv[]) {
    if (argc >= 2) {
        fs::path argPath(argv[1]);
        if (fs::exists(argPath)) return fs::absolute(argPath);
    }

    wchar_t exeBuf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exeBuf, MAX_PATH);
    fs::path exeDir = fs::path(exeBuf).parent_path();

    std::vector<fs::path> candidates = {
        exeDir / L"zLegit.dll",
        exeDir.parent_path().parent_path().parent_path() / L"zLegit" / L"x64" / L"Release" / L"zLegit.dll",
        exeDir.parent_path().parent_path().parent_path() / L"zLegit" / L"x64" / L"Debug" / L"zLegit.dll",
        fs::current_path() / L"zLegit.dll"
    };

    for (const auto& p : candidates) {
        if (fs::exists(p)) return fs::absolute(p);
    }
    return {};
}

bool InjectDll(DWORD pid, const std::wstring& dllPath) {
    HANDLE hProc = OpenProcess(
        PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION |
        PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ,
        FALSE, pid
    );
    if (!hProc) {
        std::wcerr << L"[!] OpenProcess failed. Error: " << GetLastError() << L"\n";
        return false;
    }

    size_t bytes = (dllPath.size() + 1) * sizeof(wchar_t);
    LPVOID remoteMem = VirtualAllocEx(hProc, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (!remoteMem) {
        std::wcerr << L"[!] VirtualAllocEx failed. Error: " << GetLastError() << L"\n";
        CloseHandle(hProc);
        return false;
    }

    if (!WriteProcessMemory(hProc, remoteMem, dllPath.c_str(), bytes, nullptr)) {
        std::wcerr << L"[!] WriteProcessMemory failed. Error: " << GetLastError() << L"\n";
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    HMODULE hKernel32 = GetModuleHandleW(L"kernel32.dll");
    auto pLoadLibraryW = reinterpret_cast<LPTHREAD_START_ROUTINE>(
        GetProcAddress(hKernel32, "LoadLibraryW")
    );
    if (!pLoadLibraryW) {
        std::wcerr << L"[!] LoadLibraryW not found.\n";
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    HANDLE hThread = CreateRemoteThread(hProc, nullptr, 0, pLoadLibraryW, remoteMem, 0, nullptr);
    if (!hThread) {
        std::wcerr << L"[!] CreateRemoteThread failed. Error: " << GetLastError() << L"\n";
        VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
        CloseHandle(hProc);
        return false;
    }

    WaitForSingleObject(hThread, 5000);
    DWORD exitCode = 0;
    GetExitCodeThread(hThread, &exitCode);

    CloseHandle(hThread);
    VirtualFreeEx(hProc, remoteMem, 0, MEM_RELEASE);
    CloseHandle(hProc);

    if (exitCode == 0) {
        std::wcerr << L"[!] Remote LoadLibraryW returned NULL.\n";
        return false;
    }
    return true;
}

int wmain(int argc, wchar_t* argv[]) {
    std::wcout << L"=== zInject for zLegit (Minecraft 1.21.11) ===\n";

    fs::path dllPath = ResolveDllPath(argc, argv);
    if (dllPath.empty()) {
        std::wcerr << L"[!] zLegit.dll not found. Place zLegit.dll next to zInject.exe or pass its path.\n";
        return 1;
    }
    std::wcout << L"[+] DLL: " << dllPath.wstring() << L"\n";

    auto procs = FindJavaProcesses();
    if (procs.empty()) {
        std::wcerr << L"[!] No running javaw.exe / java.exe process found. Launch Minecraft 1.21.11 first.\n";
        return 1;
    }

    // Prefer process with "Minecraft" in window title
    ProcessCandidate chosen = procs[0];
    for (const auto& p : procs) {
        if (p.windowTitle.find(L"Minecraft") != std::wstring::npos) {
            chosen = p;
            break;
        }
    }

    std::wcout << L"[+] Target PID: " << chosen.pid << L" (" << chosen.exeName << L")";
    if (!chosen.windowTitle.empty()) {
        std::wcout << L" - \"" << chosen.windowTitle << L"\"";
    }
    std::wcout << L"\n";

    if (IsModuleLoaded(chosen.pid, dllPath.filename().wstring())) {
        std::wcout << L"[*] zLegit.dll is already injected in this process.\n";
        return 0;
    }

    if (InjectDll(chosen.pid, dllPath.wstring())) {
        std::wcout << L"[+] Injected successfully! Press INSERT in-game to toggle GUI.\n";
        return 0;
    }
    return 1;
}
