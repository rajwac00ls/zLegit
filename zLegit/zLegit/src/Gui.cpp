#include "pch.h"
#include "Gui.hpp"
#include "Config.hpp"
#include "JvmBridge.hpp"

#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_opengl3.h"

#include <gl/GL.h>
#include <unordered_map>
#include <algorithm>
#include <cmath>

namespace zLegit {

namespace {

using PFNGLACTIVETEXTUREPROC = void(APIENTRY*)(GLenum);
using PFNGLBINDBUFFERPROC = void(APIENTRY*)(GLenum, GLuint);
using PFNGLBINDFRAMEBUFFERPROC = void(APIENTRY*)(GLenum, GLuint);

struct GlStateGuard {
    bool funcsLoaded = false;
    PFNGLACTIVETEXTUREPROC fnActiveTexture = nullptr;
    PFNGLBINDBUFFERPROC fnBindBuffer = nullptr;
    PFNGLBINDFRAMEBUFFERPROC fnBindFramebuffer = nullptr;

    GLint activeTex = 0x84C0;
    GLint drawFbo = 0;
    GLint readFbo = 0;
    GLint unpackPbo = 0;
    GLint unpackSwap = 0;
    GLint unpackLsb = 0;
    GLint unpackRowLen = 0;
    GLint unpackSkipRows = 0;
    GLint unpackSkipPixels = 0;
    GLint unpackAlign = 4;
    GLint unpackImgHeight = 0;
    GLint unpackSkipImages = 0;
    GLboolean logicOp = GL_FALSE;
    GLboolean srgb = GL_FALSE;
    GLboolean alphaToCov = GL_FALSE;
    GLboolean colorMask[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
    GLboolean depthMask = GL_TRUE;

    void LoadFuncs() {
        if (funcsLoaded) return;
        fnActiveTexture = reinterpret_cast<PFNGLACTIVETEXTUREPROC>(wglGetProcAddress("glActiveTexture"));
        fnBindBuffer = reinterpret_cast<PFNGLBINDBUFFERPROC>(wglGetProcAddress("glBindBuffer"));
        fnBindFramebuffer = reinterpret_cast<PFNGLBINDFRAMEBUFFERPROC>(wglGetProcAddress("glBindFramebuffer"));
        funcsLoaded = true;
    }

    void Begin() {
        LoadFuncs();

        glGetIntegerv(0x84E0 /*GL_ACTIVE_TEXTURE*/, &activeTex);
        glGetIntegerv(0x8CA6 /*GL_DRAW_FRAMEBUFFER_BINDING*/, &drawFbo);
        glGetIntegerv(0x8CAA /*GL_READ_FRAMEBUFFER_BINDING*/, &readFbo);
        glGetIntegerv(0x88EF /*GL_PIXEL_UNPACK_BUFFER_BINDING*/, &unpackPbo);

        glGetIntegerv(GL_UNPACK_SWAP_BYTES, &unpackSwap);
        glGetIntegerv(GL_UNPACK_LSB_FIRST, &unpackLsb);
        glGetIntegerv(GL_UNPACK_ROW_LENGTH, &unpackRowLen);
        glGetIntegerv(GL_UNPACK_SKIP_ROWS, &unpackSkipRows);
        glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &unpackSkipPixels);
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &unpackAlign);
        glGetIntegerv(0x806E /*GL_UNPACK_IMAGE_HEIGHT*/, &unpackImgHeight);
        glGetIntegerv(0x806D /*GL_UNPACK_SKIP_IMAGES*/, &unpackSkipImages);

        logicOp = glIsEnabled(GL_COLOR_LOGIC_OP);
        srgb = glIsEnabled(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/);
        alphaToCov = glIsEnabled(0x809E /*GL_SAMPLE_ALPHA_TO_COVERAGE*/);
        glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);

        if (fnBindFramebuffer) fnBindFramebuffer(0x8D40 /*GL_FRAMEBUFFER*/, 0);
        if (fnActiveTexture) fnActiveTexture(0x84C0 /*GL_TEXTURE0*/);
        if (fnBindBuffer) fnBindBuffer(0x88EC /*GL_PIXEL_UNPACK_BUFFER*/, 0);

        glPixelStorei(GL_UNPACK_SWAP_BYTES, 0);
        glPixelStorei(GL_UNPACK_LSB_FIRST, 0);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glPixelStorei(0x806E /*GL_UNPACK_IMAGE_HEIGHT*/, 0);
        glPixelStorei(0x806D /*GL_UNPACK_SKIP_IMAGES*/, 0);

        glDisable(GL_COLOR_LOGIC_OP);
        glDisable(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/);
        glDisable(0x809E /*GL_SAMPLE_ALPHA_TO_COVERAGE*/);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_FALSE);
    }

    void End() {
        glPixelStorei(GL_UNPACK_SWAP_BYTES, unpackSwap);
        glPixelStorei(GL_UNPACK_LSB_FIRST, unpackLsb);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, unpackRowLen);
        glPixelStorei(GL_UNPACK_SKIP_ROWS, unpackSkipRows);
        glPixelStorei(GL_UNPACK_SKIP_PIXELS, unpackSkipPixels);
        glPixelStorei(GL_UNPACK_ALIGNMENT, unpackAlign);
        glPixelStorei(0x806E /*GL_UNPACK_IMAGE_HEIGHT*/, unpackImgHeight);
        glPixelStorei(0x806D /*GL_UNPACK_SKIP_IMAGES*/, unpackSkipImages);

        if (logicOp) glEnable(GL_COLOR_LOGIC_OP); else glDisable(GL_COLOR_LOGIC_OP);
        if (srgb) glEnable(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/); else glDisable(0x8DB9 /*GL_FRAMEBUFFER_SRGB*/);
        if (alphaToCov) glEnable(0x809E /*GL_SAMPLE_ALPHA_TO_COVERAGE*/); else glDisable(0x809E /*GL_SAMPLE_ALPHA_TO_COVERAGE*/);

        glColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        glDepthMask(depthMask);

        if (fnBindBuffer) fnBindBuffer(0x88EC /*GL_PIXEL_UNPACK_BUFFER*/, static_cast<GLuint>(unpackPbo));
        if (fnActiveTexture) fnActiveTexture(static_cast<GLenum>(activeTex));
        if (fnBindFramebuffer) {
            fnBindFramebuffer(0x8CA9 /*GL_DRAW_FRAMEBUFFER*/, static_cast<GLuint>(drawFbo));
            fnBindFramebuffer(0x8CA8 /*GL_READ_FRAMEBUFFER*/, static_cast<GLuint>(readFbo));
        }
    }
};

GlStateGuard g_GlGuard;

float ExpLerp(float current, float target, float speed, float dt) {
    float t = 1.0f - std::exp(-speed * dt);
    return current + (target - current) * t;
}

ImU32 ColWithAlpha(ImU32 col, float alpha) {
    ImVec4 v = ImGui::ColorConvertU32ToFloat4(col);
    v.w *= alpha;
    return ImGui::ColorConvertFloat4ToU32(v);
}
} // namespace

void Gui::Init(HWND hwnd) {
    if (initialized_) return;

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;

    // Load crisp Segoe UI font if available
    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", 16.5f);
    if (!font) {
        io.Fonts->AddFontDefault();
    }

    ApplyTheme();

    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    ImGui_ImplWin32_InitForOpenGL(hwnd);
    ImGui_ImplOpenGL3_Init("#version 150");
    ImGui_ImplOpenGL3_SetClipOrigin(0);

    initialized_ = true;
}

void Gui::Shutdown() {
    if (!initialized_) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    initialized_ = false;
}

void Gui::ApplyTheme() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 12.0f;
    s.ChildRounding = 10.0f;
    s.FrameRounding = 7.0f;
    s.GrabRounding = 7.0f;
    s.PopupRounding = 8.0f;
    s.ScrollbarRounding = 8.0f;
    s.WindowBorderSize = 1.0f;
    s.ChildBorderSize = 1.0f;
    s.FrameBorderSize = 0.0f;
    s.WindowPadding = ImVec2(16.0f, 16.0f);
    s.FramePadding = ImVec2(10.0f, 6.0f);
    s.ItemSpacing = ImVec2(10.0f, 8.0f);
    s.ScrollbarSize = 8.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.95f, 0.94f, 0.99f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.55f, 0.52f, 0.65f, 1.00f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.045f, 0.040f, 0.065f, 0.96f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.075f, 0.065f, 0.110f, 0.96f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.060f, 0.052f, 0.090f, 0.98f);
    c[ImGuiCol_Border]               = ImVec4(0.28f, 0.18f, 0.45f, 0.55f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.11f, 0.09f, 0.16f, 1.00f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.16f, 0.13f, 0.24f, 1.00f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.22f, 0.16f, 0.34f, 1.00f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.58f, 0.33f, 0.96f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.70f, 0.48f, 1.00f, 1.00f);
    c[ImGuiCol_Button]               = ImVec4(0.14f, 0.11f, 0.21f, 1.00f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.32f, 0.20f, 0.52f, 1.00f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.48f, 0.28f, 0.78f, 1.00f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.68f, 0.44f, 1.00f, 1.00f);
    c[ImGuiCol_Header]               = ImVec4(0.48f, 0.28f, 0.78f, 0.45f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.56f, 0.32f, 0.90f, 0.65f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.62f, 0.38f, 0.98f, 0.85f);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.05f, 0.04f, 0.08f, 0.60f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.35f, 0.22f, 0.55f, 0.80f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.55f, 0.34f, 0.88f, 1.00f);
}

bool Gui::HandleKeybindCapture(int vk) {
    if (!bindingTarget_) return false;
    if (vk == VK_ESCAPE) {
        *bindingTarget_ = 0;
    } else {
        *bindingTarget_ = vk;
    }
    bindingTarget_ = nullptr;
    return true;
}

bool Gui::ToggleSwitch(const char* id, bool* v, float alpha) {
    static std::unordered_map<ImGuiID, float> animState;
    ImGuiID key = ImGui::GetID(id);
    auto [it, inserted] = animState.try_emplace(key, *v ? 1.0f : 0.0f);
    float& t = it->second;

    float dt = (std::min)(ImGui::GetIO().DeltaTime, 0.05f);
    t = ExpLerp(t, *v ? 1.0f : 0.0f, 14.0f, dt);

    const float height = 22.0f;
    const float width = 42.0f;
    const float radius = height * 0.5f;

    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    ImGui::InvisibleButton(id, ImVec2(width, height));
    bool clicked = ImGui::IsItemClicked();
    if (clicked) {
        *v = !(*v);
    }

    ImU32 colOff = IM_COL32(36, 31, 52, 255);
    ImU32 colOn = IM_COL32(139, 92, 246, 255);
    ImVec4 c0 = ImGui::ColorConvertU32ToFloat4(colOff);
    ImVec4 c1 = ImGui::ColorConvertU32ToFloat4(colOn);
    ImVec4 mix(
        c0.x + (c1.x - c0.x) * t,
        c0.y + (c1.y - c0.y) * t,
        c0.z + (c1.z - c0.z) * t,
        alpha
    );

    if (t > 0.05f) {
        dl->AddRectFilled(
            ImVec2(p.x - 2.0f, p.y - 2.0f),
            ImVec2(p.x + width + 2.0f, p.y + height + 2.0f),
            IM_COL32(168, 85, 247, static_cast<int>(65.0f * t * alpha)),
            radius + 2.0f
        );
    }

    dl->AddRectFilled(p, ImVec2(p.x + width, p.y + height), ImGui::ColorConvertFloat4ToU32(mix), radius);

    float knobX = p.x + radius + t * (width - height);
    float knobY = p.y + radius;
    dl->AddCircleFilled(
        ImVec2(knobX, knobY),
        radius - 3.0f,
        IM_COL32(246, 243, 255, static_cast<int>(255.0f * alpha)),
        24
    );

    return clicked;
}

void Gui::KeybindButton(const char* id, int* keybind, float alpha) {
    bool isListening = (bindingTarget_ == keybind);
    std::string label = isListening ? "[ ... ]" : ("[" + GetKeyName(*keybind) + "]");

    ImGui::PushID(id);
    if (isListening) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.55f, 0.30f, 0.95f, 0.90f * alpha));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.62f, 0.38f, 1.00f, 0.95f * alpha));
    } else {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.12f, 0.10f, 0.18f, 0.95f * alpha));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.24f, 0.17f, 0.38f, 0.95f * alpha));
    }
    if (ImGui::Button(label.c_str(), ImVec2(92.0f, 24.0f))) {
        bindingTarget_ = isListening ? nullptr : keybind;
    }
    ImGui::PopStyleColor(2);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip(isListening ? "Press any key (ESC to clear)" : "Click to set keybind");
    }
    ImGui::PopID();
}

void Gui::DrawWatermark() {
    if (!g_Config.showWatermark) return;

    ImGui::SetNextWindowPos(ImVec2(14.0f, 14.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.82f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 9.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 7.0f));
    if (ImGui::Begin("##zLegitHud", nullptr, flags)) {
        ImGui::TextColored(ImVec4(0.68f, 0.42f, 1.00f, 1.0f), "zLegit");
        ImGui::SameLine(0.0f, 6.0f);
        ImGui::TextDisabled("|");
        ImGui::SameLine(0.0f, 6.0f);

        bool tbActive = g_Config.triggerBot.holdMode
            ? (g_Config.triggerBot.keybind != 0 && (GetAsyncKeyState(g_Config.triggerBot.keybind) & 0x8000))
            : g_Config.triggerBot.enabled;

        ImGui::TextColored(
            tbActive ? ImVec4(0.75f, 0.55f, 1.00f, 1.0f) : ImVec4(0.45f, 0.42f, 0.55f, 1.0f),
            "TriggerBot"
        );
        ImGui::SameLine(0.0f, 8.0f);
        ImGui::TextColored(
            g_Config.crystalOptimizer.enabled ? ImVec4(0.75f, 0.55f, 1.00f, 1.0f) : ImVec4(0.45f, 0.42f, 0.55f, 1.0f),
            "CrystalOpt"
        );
    }
    ImGui::End();
    ImGui::PopStyleVar(2);
}

void Gui::DrawCombatTab(float alpha) {
    ImGui::BeginChild("##CombatScroll", ImVec2(0.0f, 0.0f), false);

    // === TRIGGERBOT CARD ===
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.07f, 0.12f, 0.94f * alpha));
    ImGui::BeginChild("##TriggerBotCard", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImVec4(0.75f, 0.53f, 1.00f, alpha), "TriggerBot");
        ImGui::SameLine();
        ImGui::TextDisabled("(%d hits)", g_Jvm.GetTriggerHitsCount());

        float rightStart = ImGui::GetWindowWidth() - 196.0f;
        ImGui::SameLine(rightStart);
        KeybindButton("tb_key", &g_Config.triggerBot.keybind, alpha);
        ImGui::SameLine();
        if (ImGui::Button(tbExpanded_ ? "v" : ">", ImVec2(26.0f, 24.0f))) {
            tbExpanded_ = !tbExpanded_;
        }
        ImGui::SameLine();
        ToggleSwitch("##tb_toggle", &g_Config.triggerBot.enabled, alpha);

        if (tbExpanded_) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            auto& tb = g_Config.triggerBot;
            ImGui::Checkbox("Hold Keybind Mode", &tb.holdMode);
            ImGui::SameLine(210.0f);
            ImGui::Checkbox("Ignore Invisible", &tb.ignoreInvisible);

            ImGui::Checkbox("Target Players", &tb.targetPlayers);
            ImGui::SameLine(210.0f);
            ImGui::Checkbox("Target Mobs", &tb.targetMobs);

            ImGui::Checkbox("Target Crystals", &tb.targetCrystals);
            ImGui::SameLine(210.0f);
            ImGui::Checkbox("Ignore Using Item", &tb.ignoreUsingItem);

            ImGui::Checkbox("Respect 1.9+ Cooldown", &tb.respectCooldown);
            if (tb.respectCooldown) {
                ImGui::SliderFloat("Cooldown Threshold", &tb.cooldownThreshold, 0.50f, 1.00f, "%.2f");
            }

            ImGui::SliderInt("Min Delay (ms)", &tb.minDelayMs, 0, 250);
            ImGui::SliderInt("Max Delay (ms)", &tb.maxDelayMs, 0, 250);
            if (tb.maxDelayMs < tb.minDelayMs) tb.maxDelayMs = tb.minDelayMs;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::Spacing();

    // === CRYSTAL OPTIMIZER CARD ===
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.07f, 0.12f, 0.94f * alpha));
    ImGui::BeginChild("##CrystalOptCard", ImVec2(0.0f, 0.0f), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    {
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImVec4(0.75f, 0.53f, 1.00f, alpha), "Crystal Optimizer");
        ImGui::SameLine();
        ImGui::TextDisabled("(%d cleared)", g_Jvm.GetCrystalOptimizedCount());

        float rightStart = ImGui::GetWindowWidth() - 196.0f;
        ImGui::SameLine(rightStart);
        KeybindButton("co_key", &g_Config.crystalOptimizer.keybind, alpha);
        ImGui::SameLine();
        if (ImGui::Button(coExpanded_ ? "v" : ">", ImVec2(26.0f, 24.0f))) {
            coExpanded_ = !coExpanded_;
        }
        ImGui::SameLine();
        ToggleSwitch("##co_toggle", &g_Config.crystalOptimizer.enabled, alpha);

        if (coExpanded_) {
            ImGui::Spacing();
            ImGui::Separator();
            ImGui::Spacing();

            ImGui::SliderInt("Remove Delay (ms)", &g_Config.crystalOptimizer.removeDelayMs, 0, 100);
            ImGui::TextDisabled("Removes attacked EndCrystal client-side to reduce placement block.");
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::EndChild();
}

void Gui::DrawSettingsTab(float alpha) {
    ImGui::BeginChild("##SettingsScroll", ImVec2(0.0f, 0.0f), false);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.07f, 0.12f, 0.94f * alpha));
    ImGui::BeginChild("##GeneralCard", ImVec2(0.0f, 165.0f), true);
    {
        ImGui::TextColored(ImVec4(0.75f, 0.53f, 1.00f, alpha), "Interface & Keybinds");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::AlignTextToFramePadding();
        ImGui::Text("Menu Toggle Keybind");
        ImGui::SameLine(ImGui::GetWindowWidth() - 115.0f);
        KeybindButton("menu_key", &g_Config.menuKeybind, alpha);

        ImGui::Spacing();
        ImGui::AlignTextToFramePadding();
        ImGui::Text("HUD Watermark");
        ImGui::SameLine(ImGui::GetWindowWidth() - 62.0f);
        ToggleSwitch("##hud_watermark", &g_Config.showWatermark, alpha);

        ImGui::Spacing();
        if (ImGui::Button("Unload / Uninject DLL", ImVec2(180.0f, 30.0f))) {
            g_Config.menuOpen = false;
            g_Config.uninjectRequested = true;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::Spacing();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.08f, 0.07f, 0.12f, 0.94f * alpha));
    ImGui::BeginChild("##StatusCard", ImVec2(0.0f, 110.0f), true);
    {
        ImGui::TextColored(ImVec4(0.75f, 0.53f, 1.00f, alpha), "Environment Status");
        ImGui::Separator();
        ImGui::Spacing();
        ImGui::Text("Bridge: %s", g_Jvm.GetStatusText().c_str());
        ImGui::Text("World: %s", g_Jvm.IsInWorld() ? "In-Game" : "Menu / Loading");
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::EndChild();
}

void Gui::DrawMainWindow(float alpha) {
    ImGuiIO& io = ImGui::GetIO();
    ImVec2 center(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f);

    float slideOffset = (1.0f - alpha) * 14.0f;
    ImGui::SetNextWindowSize(ImVec2(560.0f, 520.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(ImVec2(center.x - 280.0f, center.y - 260.0f + slideOffset), ImGuiCond_FirstUseEver);

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse;

    if (ImGui::Begin("##zLegitMain", nullptr, flags)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 wp = ImGui::GetWindowPos();
        ImVec2 ws = ImGui::GetWindowSize();

        // Top subtle purple gradient strip
        dl->AddRectFilledMultiColor(
            ImVec2(wp.x, wp.y),
            ImVec2(wp.x + ws.x, wp.y + 4.0f),
            ColWithAlpha(IM_COL32(109, 40, 217, 255), alpha),
            ColWithAlpha(IM_COL32(168, 85, 247, 255), alpha),
            ColWithAlpha(IM_COL32(168, 85, 247, 255), alpha),
            ColWithAlpha(IM_COL32(109, 40, 217, 255), alpha)
        );

        // Header
        ImGui::SetCursorPosY(14.0f);
        ImGui::TextColored(ImVec4(0.72f, 0.45f, 1.00f, alpha), "zLegit");
        ImGui::SameLine();
        ImGui::TextDisabled("1.21.11");

        ImGui::SameLine(ws.x - 190.0f);
        ImVec4 statusCol = g_Jvm.IsAttached()
            ? ImVec4(0.65f, 0.90f, 0.65f, alpha)
            : ImVec4(0.95f, 0.70f, 0.40f, alpha);
        ImGui::TextColored(statusCol, g_Jvm.IsAttached() ? "JVM Connected" : "Attaching...");

        ImGui::Spacing();

        // Smooth Tab Bar
        float dt = (std::min)(io.DeltaTime, 0.05f);
        tabAnim_ = ExpLerp(tabAnim_, static_cast<float>(activeTab_), 16.0f, dt);

        if (ImGui::Button("Combat", ImVec2(110.0f, 30.0f))) activeTab_ = 0;
        ImGui::SameLine();
        if (ImGui::Button("Settings", ImVec2(110.0f, 30.0f))) activeTab_ = 1;

        // Animated purple underline beneath active tab
        ImVec2 tabMin = ImGui::GetItemRectMin();
        float baseX = wp.x + 16.0f;
        float underlineX = baseX + tabAnim_ * 120.0f;
        float underlineY = tabMin.y + 32.0f;
        dl->AddRectFilled(
            ImVec2(underlineX, underlineY),
            ImVec2(underlineX + 110.0f, underlineY + 2.5f),
            ColWithAlpha(IM_COL32(168, 85, 247, 255), alpha),
            2.0f
        );

        ImGui::Dummy(ImVec2(0.0f, 6.0f));
        ImGui::Separator();
        ImGui::Spacing();

        if (activeTab_ == 0) {
            DrawCombatTab(alpha);
        } else {
            DrawSettingsTab(alpha);
        }
    }
    ImGui::End();
    ImGui::PopStyleVar();
}

void Gui::Render() {
    if (!initialized_) return;

    ImGuiIO& io = ImGui::GetIO();
    float dt = (std::min)(io.DeltaTime, 0.05f);
    float targetAlpha = g_Config.menuOpen ? 1.0f : 0.0f;
    menuAlpha_ = ExpLerp(menuAlpha_, targetAlpha, 15.0f, dt);

    io.MouseDrawCursor = g_Config.menuOpen;

    g_GlGuard.Begin();
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    DrawWatermark();

    if (menuAlpha_ > 0.01f) {
        DrawMainWindow(menuAlpha_);
    }

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    g_GlGuard.End();
}

} // namespace zLegit
