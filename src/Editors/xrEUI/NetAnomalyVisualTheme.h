#pragma once

#include <imgui.h>

#if IMGUI_VERSION_NUM < 18900
#error "NetAnomaly Studio VisualTheme requires Dear ImGui 1.89 or newer."
#endif

namespace NetAnomaly::Studio
{
    namespace VisualTheme
    {
        constexpr unsigned Canvas = 0x3D3D3D;
        constexpr unsigned Panel = 0x414141;
        constexpr unsigned Raised = 0x505050;
        constexpr unsigned Border = 0x282828;
        constexpr unsigned Text = 0xF0F1F3;
        constexpr unsigned TextMuted = 0xB5B5B5;
        constexpr unsigned Accent = 0xF7C26C;
        constexpr unsigned Focus = 0xFFDA94;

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

        style.WindowPadding = ImVec2(7, 6);
        style.FramePadding = ImVec2(5, 2);
        style.CellPadding = ImVec2(5, 2);
        style.ItemSpacing = ImVec2(4, 3);
        style.ItemInnerSpacing = ImVec2(5, 2);
        style.IndentSpacing = 13.0f;
        style.ScrollbarSize = 10.0f;
        style.GrabMinSize = 9.0f;
        style.WindowMinSize = ImVec2(90, 45);
        style.WindowRounding = 0.0f;
        style.ChildRounding = 0.0f;
        style.PopupRounding = 2.0f;
        style.FrameRounding = 1.0f;
        style.TabRounding = 0.0f;
        style.ScrollbarRounding = 2.0f;
        style.GrabRounding = 1.0f;
        style.WindowBorderSize = 1.0f;
        style.ChildBorderSize = 0.0f;
        style.PopupBorderSize = 1.0f;
        style.FrameBorderSize = 0.0f;
        style.TabBorderSize = 0.0f;
        style.WindowTitleAlign = ImVec2(0, 0.5f);
        style.DisabledAlpha = 0.65f;
        style.DockingSeparatorSize = 3.f;
        style.ScaleAllSizes(density);

        auto& c = style.Colors;
        c[ImGuiCol_Text] = Color(Text);
        c[ImGuiCol_TextDisabled] = Color(TextMuted);
        c[ImGuiCol_WindowBg] = Color(Panel);
        c[ImGuiCol_ChildBg] = Color(Canvas);
        c[ImGuiCol_PopupBg] = Color(0x2E2E2E);
        c[ImGuiCol_Border] = Color(Border);
        c[ImGuiCol_BorderShadow] = Color(Canvas, 0);
        c[ImGuiCol_TitleBg] = Color(0x262626);
        c[ImGuiCol_TitleBgActive] = Color(0x343434);
        c[ImGuiCol_TitleBgCollapsed] = Color(0x262626);
        c[ImGuiCol_MenuBarBg] = Color(0x282828);
        c[ImGuiCol_FrameBg] = Color(0x2B2B2B);
        c[ImGuiCol_FrameBgHovered] = Color(0x494743);
        c[ImGuiCol_FrameBgActive] = Color(0x67533B);
        c[ImGuiCol_ScrollbarBg] = Color(0x262626);
        c[ImGuiCol_ScrollbarGrab] = Color(0x606060);
        c[ImGuiCol_ScrollbarGrabHovered] = Color(0x818181);
        c[ImGuiCol_ScrollbarGrabActive] = Color(Accent);
        c[ImGuiCol_CheckMark] = Color(Focus);
        c[ImGuiCol_SliderGrab] = Color(Accent);
        c[ImGuiCol_SliderGrabActive] = Color(Focus);
        c[ImGuiCol_Button] = Color(Raised);
        c[ImGuiCol_ButtonHovered] = Color(0x56524A);
        c[ImGuiCol_ButtonActive] = Color(0x815C2C);
        c[ImGuiCol_Header] = Color(0x2E2E2E);
        c[ImGuiCol_HeaderHovered] = Color(0x554832);
        c[ImGuiCol_HeaderActive] = Color(0x805C31);
        c[ImGuiCol_Separator] = Color(Border);
        c[ImGuiCol_SeparatorHovered] = Color(Accent);
        c[ImGuiCol_SeparatorActive] = Color(Focus);
        c[ImGuiCol_ResizeGrip] = Color(Border, 0.72f);
        c[ImGuiCol_ResizeGripHovered] = Color(Accent);
        c[ImGuiCol_ResizeGripActive] = Color(Focus);
        c[ImGuiCol_Tab] = Color(0x2E2E2E);
        c[ImGuiCol_TabHovered] = Color(0x56524A);
#if IMGUI_VERSION_NUM >= 19090
        c[ImGuiCol_TabSelected] = Color(0x514737);
        c[ImGuiCol_TabSelectedOverline] = Color(Accent);
        c[ImGuiCol_TabDimmed] = Color(0x2D2D2D);
        c[ImGuiCol_TabDimmedSelected] = Color(0x424242);
        c[ImGuiCol_TabDimmedSelectedOverline] = Color(0x887452);
#else
        c[ImGuiCol_TabActive] = Color(0x514737);
        c[ImGuiCol_TabUnfocused] = Color(0x2D2D2D);
        c[ImGuiCol_TabUnfocusedActive] = Color(0x424242);
#endif
#if defined(IMGUI_HAS_DOCK)
        c[ImGuiCol_DockingPreview] = Color(Accent, 0.55f);
        c[ImGuiCol_DockingEmptyBg] = Color(Canvas);
#endif
        c[ImGuiCol_PlotLines] = Color(0xBACADD);
        c[ImGuiCol_PlotLinesHovered] = Color(Focus);
        c[ImGuiCol_PlotHistogram] = Color(0x728DA4);
        c[ImGuiCol_PlotHistogramHovered] = Color(Focus);
        c[ImGuiCol_TableHeaderBg] = Color(0x333333);
        c[ImGuiCol_TableBorderStrong] = Color(Border);
        c[ImGuiCol_TableBorderLight] = Color(0x393939);
        c[ImGuiCol_TableRowBg] = Color(Panel);
        c[ImGuiCol_TableRowBgAlt] = Color(0x393939);
        c[ImGuiCol_TextSelectedBg] = Color(0x8D6531, 0.83f);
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
