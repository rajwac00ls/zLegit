#include "pch.h"
#include "Hooks.hpp"
#include "Config.hpp"
#include "Gui.hpp"
#include "JvmBridge.hpp"

#include "MinHook.h"
#include "imgui.h"
#include "imgui_impl_win32.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace zLegit {

namespace {

using FnWglSwapBuffers = BOOL(WINAPI*)(HDC);
using FnSetCursorPos = BOOL(WINAPI*)(int, int);
using FnClipCursor = BOOL(WINAPI*)(const RECT*);

FnWglSwapBuffers oWglSwapBuffers = nullptr;
FnSetCursorPos oSetCursorPos = nullptr;
FnClipCursor oClipCursor = nullptr;
WNDPROC oWndProc = nullptr;
HWND g_Hwnd = nullptr;
std::atomic<bool> g_Uninstalling{ false };
std::atomic<bool> g_RenderCleaned{ false };

bool IsInputMessage(UINT msg) {
    switch (msg) {
        case WM_INPUT:
        case WM_MOUSEMOVE:
        case WM_LBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_LBUTTONDBLCLK:
        case WM_RBUTTONDOWN:
        case WM_RBUTTONUP:
        case WM_RBUTTONDBLCLK:
        case WM_MBUTTONDOWN:
        case WM_MBUTTONUP:
        case WM_MBUTTONDBLCLK:
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL:
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
        case WM_XBUTTONDBLCLK:
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP:
        case WM_CHAR:
            return true;
        default:
            return false;
    }
}

int ExtractButtonVk(UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
        if ((lParam & 0x40000000) != 0) return 0; // Ignore key auto-repeat
        return static_cast<int>(wParam);
    }
    if (msg == WM_MBUTTONDOWN) return VK_MBUTTON;
    if (msg == WM_XBUTTONDOWN) {
        return (GET_XBUTTON_WPARAM(wParam) == XBUTTON1) ? VK_XBUTTON1 : VK_XBUTTON2;
    }
    return 0;
}

LRESULT CALLBACK HookedWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_Uninstalling) {
        return CallWindowProcW(oWndProc, hWnd, msg, wParam, lParam);
    }

    int pressedVk = ExtractButtonVk(msg, wParam, lParam);

    // 1. Keybind capture mode inside GUI
    if (g_Config.menuOpen && g_Gui.IsBindingKey() && pressedVk != 0) {
        if (g_Gui.HandleKeybindCapture(pressedVk)) {
            return 0;
        }
    }

    // 2. Menu toggle keybind
    if (pressedVk != 0 && pressedVk == g_Config.menuKeybind && !g_Gui.IsBindingKey()) {
        g_Config.menuOpen = !g_Config.menuOpen;
        if (g_Config.menuOpen && oClipCursor) {
            oClipCursor(nullptr);
        }
        return 0;
    }

    // 3. Module toggle keybinds (when menu is closed)
    if (!g_Config.menuOpen && pressedVk != 0) {
        if (!g_Config.triggerBot.holdMode && g_Config.triggerBot.keybind != 0 &&
            pressedVk == g_Config.triggerBot.keybind) {
            g_Config.triggerBot.enabled = !g_Config.triggerBot.enabled;
        }
        if (g_Config.crystalOptimizer.keybind != 0 &&
            pressedVk == g_Config.crystalOptimizer.keybind) {
            g_Config.crystalOptimizer.enabled = !g_Config.crystalOptimizer.enabled;
        }
    }

    // 4. Notify Crystal Optimizer of manual left clicks in-game
    if (!g_Config.menuOpen && msg == WM_LBUTTONDOWN) {
        g_Jvm.NotifyLeftClick();
    }

    // 5. Route input to ImGui when menu is open
    if (g_Config.menuOpen) {
        if (msg == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT) {
            SetCursor(nullptr); // ImGui draws its own smooth cursor
            return TRUE;
        }

        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
            return TRUE;
        }

        if (IsInputMessage(msg)) {
            return DefWindowProcW(hWnd, msg, wParam, lParam);
        }
    }

    return CallWindowProcW(oWndProc, hWnd, msg, wParam, lParam);
}

BOOL WINAPI HookedSetCursorPos(int X, int Y) {
    if (g_Config.menuOpen && !g_Uninstalling) {
        return TRUE;
    }
    return oSetCursorPos(X, Y);
}

BOOL WINAPI HookedClipCursor(const RECT* lpRect) {
    if (g_Config.menuOpen && !g_Uninstalling) {
        return oClipCursor(nullptr);
    }
    return oClipCursor(lpRect);
}

BOOL WINAPI HookedWglSwapBuffers(HDC hDc) {
    if (g_Uninstalling.load(std::memory_order_acquire)) {
        if (!g_RenderCleaned.load(std::memory_order_acquire)) {
            if (g_Gui.IsInitialized()) {
                g_Gui.Shutdown();
            }
            g_Jvm.Shutdown();
            g_RenderCleaned.store(true, std::memory_order_release);
        }
        return oWglSwapBuffers(hDc);
    }

    if (!g_Config.uninjectRequested) {
        HWND hWnd = WindowFromDC(hDc);
        if (hWnd && !g_Gui.IsInitialized()) {
            g_Hwnd = hWnd;
            oWndProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(hWnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(HookedWndProc))
            );
            g_Gui.Init(hWnd);
            if (g_Config.menuOpen && oClipCursor) {
                oClipCursor(nullptr);
            }
        }

        if (g_Gui.IsInitialized()) {
            g_Jvm.TickOnRenderThread(hWnd && GetForegroundWindow() == hWnd);
            g_Gui.Render();
        }
    }

    return oWglSwapBuffers(hDc);
}

} // namespace

bool Hooks::Install() {
    if (installed_) return true;
    g_Uninstalling.store(false, std::memory_order_release);
    g_RenderCleaned.store(false, std::memory_order_release);

    if (MH_Initialize() != MH_OK) {
        return false;
    }

    HMODULE hOpenGL = GetModuleHandleA("opengl32.dll");
    if (!hOpenGL) {
        hOpenGL = LoadLibraryA("opengl32.dll");
    }
    void* pSwapBuffers = hOpenGL ? reinterpret_cast<void*>(GetProcAddress(hOpenGL, "wglSwapBuffers")) : nullptr;

    HMODULE hUser32 = GetModuleHandleA("user32.dll");
    void* pSetCursorPos = hUser32 ? reinterpret_cast<void*>(GetProcAddress(hUser32, "SetCursorPos")) : nullptr;
    void* pClipCursor = hUser32 ? reinterpret_cast<void*>(GetProcAddress(hUser32, "ClipCursor")) : nullptr;

    if (!pSwapBuffers) {
        MH_Uninitialize();
        return false;
    }

    if (MH_CreateHook(pSwapBuffers, reinterpret_cast<void*>(HookedWglSwapBuffers), reinterpret_cast<void**>(&oWglSwapBuffers)) != MH_OK) {
        MH_Uninitialize();
        return false;
    }

    if (pSetCursorPos) {
        MH_CreateHook(pSetCursorPos, reinterpret_cast<void*>(HookedSetCursorPos), reinterpret_cast<void**>(&oSetCursorPos));
    }
    if (pClipCursor) {
        MH_CreateHook(pClipCursor, reinterpret_cast<void*>(HookedClipCursor), reinterpret_cast<void**>(&oClipCursor));
    }

    if (MH_EnableHook(MH_ALL_HOOKS) != MH_OK) {
        MH_Uninitialize();
        return false;
    }

    installed_ = true;
    return true;
}

void Hooks::Uninstall() {
    if (!installed_) return;
    g_Uninstalling.store(true, std::memory_order_release);

    if (g_Hwnd && oWndProc) {
        SetWindowLongPtrW(g_Hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(oWndProc));
        oWndProc = nullptr;
    }

    // Wait up to 500ms for the Render thread to cleanly destroy GL/ImGui/JNI state
    for (int i = 0; i < 50 && !g_RenderCleaned.load(std::memory_order_acquire); ++i) {
        Sleep(10);
    }

    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();

    installed_ = false;
}

} // namespace zLegit
