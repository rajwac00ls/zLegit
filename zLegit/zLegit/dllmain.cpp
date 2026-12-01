// dllmain.cpp : Defines the entry point for the DLL application.
#include "pch.h"
#include "src/Config.hpp"
#include "src/Hooks.hpp"

namespace {

DWORD WINAPI MainThread(LPVOID lpParam) {
    HMODULE hModule = static_cast<HMODULE>(lpParam);

    if (!zLegit::g_Hooks.Install()) {
        FreeLibraryAndExitThread(hModule, 1);
        return 1;
    }

    while (!zLegit::g_Config.uninjectRequested) {
        Sleep(100);
    }

    zLegit::g_Hooks.Uninstall();
    Sleep(50);
    FreeLibraryAndExitThread(hModule, 0);
    return 0;
}

} // namespace

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved) {
    if (ul_reason_for_call == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(hModule);
        HANDLE hThread = CreateThread(nullptr, 0, MainThread, hModule, 0, nullptr);
        if (hThread) {
            CloseHandle(hThread);
        }
    }
    return TRUE;
}
