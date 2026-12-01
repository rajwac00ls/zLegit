#pragma once
#include <Windows.h>

namespace zLegit {

class Gui {
public:
    void Init(HWND hwnd);
    void Shutdown();
    void Render();

    bool IsInitialized() const { return initialized_; }
    bool IsBindingKey() const { return bindingTarget_ != nullptr; }

    // Called from WndProc when a key/mouse button is pressed while listening for a keybind
    bool HandleKeybindCapture(int vk);

private:
    void ApplyTheme();
    void DrawWatermark();
    void DrawMainWindow(float alpha);
    void DrawCombatTab(float alpha);
    void DrawSettingsTab(float alpha);

    bool ToggleSwitch(const char* id, bool* v, float alpha);
    void KeybindButton(const char* id, int* keybind, float alpha);

    bool initialized_ = false;
    int activeTab_ = 0; // 0 = Combat, 1 = Settings
    float menuAlpha_ = 0.0f;
    float tabAnim_ = 0.0f;
    float tbExpandAnim_ = 1.0f;
    float coExpandAnim_ = 1.0f;
    bool tbExpanded_ = true;
    bool coExpanded_ = true;

    int* bindingTarget_ = nullptr;
};

inline Gui g_Gui;

} // namespace zLegit
