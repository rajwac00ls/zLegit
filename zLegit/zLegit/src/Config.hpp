#pragma once
#include <Windows.h>
#include <string>

namespace zLegit {

struct TriggerBotSettings {
    bool enabled = false;
    int keybind = 0; // Virtual-key code (0 = Unbound)
    bool holdMode = false; // false = Toggle, true = Hold

    bool targetPlayers = true;
    bool targetMobs = false;
    bool targetCrystals = true;
    bool ignoreInvisible = true;
    bool ignoreUsingItem = true;
    bool respectCooldown = true;
    float cooldownThreshold = 0.92f;
    int minDelayMs = 10;
    int maxDelayMs = 35;
};

struct CrystalOptimizerSettings {
    bool enabled = false;
    int keybind = 0; // Virtual-key code (0 = Unbound)
    int removeDelayMs = 0; // 0 = Instant client-side removal after attack packet
};

struct Config {
    bool menuOpen = true;
    bool showWatermark = true;
    int menuKeybind = VK_INSERT;
    bool uninjectRequested = false;

    TriggerBotSettings triggerBot;
    CrystalOptimizerSettings crystalOptimizer;
};

inline Config g_Config;

inline std::string GetKeyName(int vk) {
    if (vk == 0) return "None";
    switch (vk) {
        case VK_LBUTTON: return "LMB";
        case VK_RBUTTON: return "RMB";
        case VK_MBUTTON: return "MMB";
        case VK_XBUTTON1: return "X1";
        case VK_XBUTTON2: return "X2";
        case VK_SHIFT:
        case VK_LSHIFT: return "LShift";
        case VK_RSHIFT: return "RShift";
        case VK_CONTROL:
        case VK_LCONTROL: return "LCtrl";
        case VK_RCONTROL: return "RCtrl";
        case VK_MENU:
        case VK_LMENU: return "LAlt";
        case VK_RMENU: return "RAlt";
        case VK_INSERT: return "Insert";
        case VK_DELETE: return "Delete";
        case VK_HOME: return "Home";
        case VK_END: return "End";
        case VK_PRIOR: return "PgUp";
        case VK_NEXT: return "PgDn";
        case VK_SPACE: return "Space";
        case VK_TAB: return "Tab";
        case VK_CAPITAL: return "Caps";
        default: break;
    }

    UINT scanCode = MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    LONG lParam = static_cast<LONG>(scanCode) << 16;
    if (vk == VK_LEFT || vk == VK_RIGHT || vk == VK_UP || vk == VK_DOWN ||
        vk == VK_DIVIDE || vk == VK_NUMLOCK) {
        lParam |= (1 << 24);
    }
    char buf[64] = {};
    if (GetKeyNameTextA(lParam, buf, sizeof(buf)) > 0) {
        return std::string(buf);
    }
    char fallback[16];
    snprintf(fallback, sizeof(fallback), "VK_%02X", vk);
    return std::string(fallback);
}

} // namespace zLegit
