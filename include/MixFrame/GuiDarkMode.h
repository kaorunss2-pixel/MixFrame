#pragma once

#include "Export.h"
#include "GuiControl.h"
#include "Window.h"

#include <Windows.h>
#include <cstdint>

namespace MixFrame
{
    namespace Gui
    {
        struct DarkPalette
        {
            COLORREF windowBg = RGB(30, 32, 36);
            COLORREF controlBg = RGB(43, 46, 52);
            COLORREF controlHoverBg = RGB(56, 60, 68);
            COLORREF text = RGB(230, 232, 236);
            COLORREF mutedText = RGB(155, 160, 170);
            COLORREF border = RGB(72, 77, 86);
            COLORREF accent = RGB(75, 135, 225);
        };

        class MIXFRAME_API DarkModeManager
        {
        public:
            DarkModeManager();
            ~DarkModeManager();

            DarkModeManager(const DarkModeManager&) = delete;
            DarkModeManager& operator=(const DarkModeManager&) = delete;

            void SetEnabled(bool enabled);
            bool IsEnabled() const;

            void SetPalette(const DarkPalette& palette);
            const DarkPalette& GetPalette() const;

            // Attach to a MixFrame::Window (main window or popup)
            bool AttachWindow(Window& window);
            void DetachWindow(Window& window);

            // Apply dark theme / scrollbar / titlebar attributes to a specific HWND
            void ApplyToWindow(HWND hwnd, bool isTopLevel = true);
            void ApplyToControl(HWND controlHwnd, const wchar_t* classNameHint = nullptr);
            void ApplyToControl(Control& control);

            void RefreshAll();

        private:
            struct Impl;
            Impl* m_Impl = nullptr;
        };
    }
}