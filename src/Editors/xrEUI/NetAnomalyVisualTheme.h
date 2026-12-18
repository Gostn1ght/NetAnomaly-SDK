#pragma once

#include <imgui.h>

#if IMGUI_VERSION_NUM < 18900
#error "NetAnomaly Studio VisualTheme requires Dear ImGui 1.89 or newer."
#endif

namespace NetAnomaly::Studio
{
    namespace VisualTheme
    {
        constexpr unsigned Canvas = 0x141517;
        constexpr unsigned Panel = 0x1D1F22;
        constexpr unsigned Raised = 0x282B30;
        constexpr unsigned Border = 0x42464E;
        constexpr unsigned Text = 0xF0F1F3;
        constexpr unsigned TextMuted = 0xA4AAB4;
        constexpr unsigned Accent = 0x398CDE;
        constexpr unsigned Focus = 0x83C4FF;

        inline ImVec4 Color(unsigned rgb, float alpha = 1.0f)
        {
            constexpr float Unit = 1.0f / 255.0f;
            return ImVec4(float((rgb >> 16) & 255) * Unit,
                          float((rgb >> 8) & 255) * Unit,
                          float(rgb & 255) * Unit, alpha);
        }
    }

    // Rebase from defaults on each call so changing display scale never compounds
    // rounding or padding. Call after ImGui context creation, outside a frame.
    // Font DPI and enabling keyboard navigation/docking remain application-owned.
    inline void ApplyVisualTheme(ImGuiStyle& style, float density = 1.0f)
    {
        using namespace VisualTheme;
        if (!(density >= 0.75f && density <= 3.0f)) density = 1.0f;
        style = ImGuiStyle{};
        ImGui::StyleColorsDark(&style);

        style.WindowPadding = ImVec2(8, 7);
        style.FramePadding = ImVec2(7, 4);
        style.CellPadding = ImVec2(6, 3);
        style.ItemSpacing = ImVec2(6, 4);
        style.ItemInnerSpacing = ImVec2(5, 3);
        style.IndentSpacing = 15.0f;
        style.ScrollbarSize = 12.0f;
        style.GrabMinSize = 9.0f;
        style.WindowMinSize = ImVec2(90, 45);
        style.WindowRounding = 2.0f;
        style.ChildRounding = 0.0f;
        style.PopupRounding = 2.0f;
        style.FrameRounding = 2.0f;
        style.TabRounding = 1.0f;
        style.ScrollbarRounding = 2.0f;
        style.GrabRounding = 1.0f;
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 1.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 1.0f;
        style.TabBorderSize = 0.0f;
        style.WindowTitleAlign = ImVec2(0, 0.5f);
        style.DisabledAlpha = 0.65f;
        style.ScaleAllSizes(density);

        auto& c = style.Colors;
        c[ImGuiCol_Text] = Color(Text);
        c[ImGuiCol_TextDisabled] = Color(TextMuted);
        c[ImGuiCol_WindowBg] = Color(Panel);
        c[ImGuiCol_ChildBg] = Color(Canvas);
        c[ImGuiCol_PopupBg] = Color(0x23252A);
        c[ImGuiCol_Border] = Color(Border);
        c[ImGuiCol_BorderShadow] = Color(Canvas, 0);
        c[ImGuiCol_TitleBg] = Color(0x181A1D);
        c[ImGuiCol_TitleBgActive] = Color(0x23262B);
        c[ImGuiCol_TitleBgCollapsed] = Color(0x181A1D);
        c[ImGuiCol_MenuBarBg] = Color(0x202226);
        c[ImGuiCol_FrameBg] = Color(0x17191C);
        c[ImGuiCol_FrameBgHovered] = Color(0x2F3743);
        c[ImGuiCol_FrameBgActive] = Color(0x29384B);
        c[ImGuiCol_ScrollbarBg] = Color(0x181A1D);
        c[ImGuiCol_ScrollbarGrab] = Color(0x484E57);
        c[ImGuiCol_ScrollbarGrabHovered] = Color(0x666E7A);
        c[ImGuiCol_ScrollbarGrabActive] = Color(Accent);
        c[ImGuiCol_CheckMark] = Color(Focus);
        c[ImGuiCol_SliderGrab] = Color(Accent);
        c[ImGuiCol_SliderGrabActive] = Color(Focus);
        c[ImGuiCol_Button] = Color(Raised);
        c[ImGuiCol_ButtonHovered] = Color(0x374555);
        c[ImGuiCol_ButtonActive] = Color(0x315A83);
        c[ImGuiCol_Header] = Color(0x244765);
        c[ImGuiCol_HeaderHovered] = Color(0x2F5A80);
        c[ImGuiCol_HeaderActive] = Color(0x316B9E);
        c[ImGuiCol_Separator] = Color(Border);
        c[ImGuiCol_SeparatorHovered] = Color(Accent);
        c[ImGuiCol_SeparatorActive] = Color(Focus);
        c[ImGuiCol_ResizeGrip] = Color(Border, 0.72f);
        c[ImGuiCol_ResizeGripHovered] = Color(Accent);
        c[ImGuiCol_ResizeGripActive] = Color(Focus);
        c[ImGuiCol_Tab] = Color(0x24262A);
        c[ImGuiCol_TabHovered] = Color(0x374555);
#if IMGUI_VERSION_NUM >= 19090
        c[ImGuiCol_TabSelected] = Color(0x263B51);
        c[ImGuiCol_TabSelectedOverline] = Color(Accent);
        c[ImGuiCol_TabDimmed] = Color(0x202225);
        c[ImGuiCol_TabDimmedSelected] = Color(0x2B3038);
        c[ImGuiCol_TabDimmedSelectedOverline] = Color(0x536275);
#else
        c[ImGuiCol_TabActive] = Color(0x263B51);
        c[ImGuiCol_TabUnfocused] = Color(0x202225);
        c[ImGuiCol_TabUnfocusedActive] = Color(0x2B3038);
#endif
#if defined(IMGUI_HAS_DOCK)
        c[ImGuiCol_DockingPreview] = Color(Accent, 0.55f);
        c[ImGuiCol_DockingEmptyBg] = Color(Canvas);
#endif
        c[ImGuiCol_PlotLines] = Color(0xBACADD);
        c[ImGuiCol_PlotLinesHovered] = Color(Focus);
        c[ImGuiCol_PlotHistogram] = Color(0x728DA4);
        c[ImGuiCol_PlotHistogramHovered] = Color(Focus);
        c[ImGuiCol_TableHeaderBg] = Color(Raised);
        c[ImGuiCol_TableBorderStrong] = Color(Border);
        c[ImGuiCol_TableBorderLight] = Color(0x353942);
        c[ImGuiCol_TableRowBg] = Color(Panel);
        c[ImGuiCol_TableRowBgAlt] = Color(0x22252A);
        c[ImGuiCol_TextSelectedBg] = Color(0x336EA6, 0.83f);
        c[ImGuiCol_DragDropTarget] = Color(Focus);
#if IMGUI_VERSION_NUM >= 19140
        c[ImGuiCol_NavCursor] = Color(Focus);
#else
        c[ImGuiCol_NavHighlight] = Color(Focus);
#endif
        c[ImGuiCol_NavWindowingHighlight] = Color(Focus, 0.82f);
        c[ImGuiCol_NavWindowingDimBg] = Color(Canvas, 0.63f);
        c[ImGuiCol_ModalWindowDimBg] = Color(0x08090A, 0.74f);
    }
}
