#pragma once
#include <Windows.h>
#include <atomic>

namespace zLegit {

class Hooks {
public:
    bool Install();
    void Uninstall();

    bool IsInstalled() const { return installed_; }

private:
    bool installed_ = false;
    HWND targetHwnd_ = nullptr;
};

inline Hooks g_Hooks;

} // namespace zLegit
