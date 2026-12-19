#pragma once

#include "Export.h"
#include "GuiControl.h"
#include "Window.h"

#include <Windows.h>
#include <CommCtrl.h>
#include <commdlg.h>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace MixFrame
{
    namespace Gui
    {
        // =============================================
        // RadioButton (BUTTON / BS_AUTORADIOBUTTON)
        // =============================================

        class MIXFRAME_API RadioButton : public Control
        {
        public:
            using SelectCallback = std::function<void()>;

            void SetGroupStart(bool isGroupStart);
            void SetChecked(bool checked);
            bool IsChecked() const;
            void SetOnSelect(SelectCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            SelectCallback m_OnSelect{};
        };

        // =============================================
        // Slider / TrackBar (msctls_trackbar32)
        // =============================================

        class MIXFRAME_API Slider : public Control
        {
        public:
            using ChangeCallback = std::function<void(int value)>;

            ~Slider() override;
            void Destroy() override;

            void SetRange(int minValue, int maxValue, bool redraw = true);
            int GetMin() const;
            int GetMax() const;

            void SetValue(int value, bool redraw = true);
            int GetValue() const;

            void SetPageSize(int pageSize);
            void SetTickFrequency(int frequency);

            void SetOnChange(ChangeCallback callback);
            void NotifyValueChanged();

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCreated() override;
            void HookParentMessages(Window& parent);

        private:
            int m_Min = 0;
            int m_Max = 100;
            ChangeCallback m_OnChange{};
        };

        // =============================================
        // ProgressBar (msctls_progress32)
        // =============================================

        class MIXFRAME_API ProgressBar : public Control
        {
        public:
            void SetRange(int minValue, int maxValue);
            int GetMin() const;
            int GetMax() const;

            void SetValue(int value);
            int GetValue() const;
            void StepIt();
            void SetStep(int step);

            void SetMarquee(bool enabled, uint32_t intervalMs = 30);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCreated() override;

        private:
            int m_Min = 0;
            int m_Max = 100;
            bool m_Marquee = false;
        };

        // =============================================
        // TabControl (SysTabControl32)
        // =============================================

        class MIXFRAME_API TabControl : public Control
        {
        public:
            using SelectionChangeCallback = std::function<void(int index, const std::wstring& tabText)>;

            void Destroy() override;

            int AddTab(const std::wstring& text);
            int InsertTab(int index, const std::wstring& text);
            bool RemoveTab(int index);
            void ClearTabs();

            int GetTabCount() const;
            void SetSelectedIndex(int index);
            int GetSelectedIndex() const;
            std::wstring GetTabText(int index) const;

            void AttachPageControl(int tabIndex, Control* control);
            void UpdatePageVisibility();

            void SetOnSelectionChange(SelectionChangeCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            LRESULT OnNotify(NMHDR* hdr) override;
            void OnCreated() override;

        private:
            struct TabPageBinding
            {
                int tabIndex = -1;
                Control* control = nullptr;
            };

            std::vector<TabPageBinding> m_Bindings{};
            SelectionChangeCallback m_OnSelectionChange{};
        };

        // =============================================
        // MenuBar (Win32 HMENU)
        // =============================================

        class MIXFRAME_API MenuBar
        {
        public:
            using CommandCallback = std::function<void()>;

            struct SubMenuHandle
            {
                HMENU handle = nullptr;
                bool IsValid() const { return handle != nullptr; }
            };

            MenuBar();
            ~MenuBar();

            MenuBar(const MenuBar&) = delete;
            MenuBar& operator=(const MenuBar&) = delete;

            bool Create();
            void Destroy();

            bool AttachTo(Window& window);
            void Detach();

            SubMenuHandle AddPopupMenu(const std::wstring& title);
            uint16_t AddItem(SubMenuHandle popup, const std::wstring& text, CommandCallback callback, uint16_t customId = 0);
            uint16_t AddCheckItem(SubMenuHandle popup, const std::wstring& text, bool checked, CommandCallback callback, uint16_t customId = 0);
            void AddSeparator(SubMenuHandle popup);

            void SetItemEnabled(uint16_t itemId, bool enabled);
            void SetItemChecked(uint16_t itemId, bool checked);

            HMENU GetHandle() const;
            bool IsValid() const;

        private:
            void EnsureCommandHook(Window& window);

        private:
            HMENU m_MenuBar = nullptr;
            HWND m_AttachedWindow = nullptr;
            std::vector<HMENU> m_SubMenus{};
        };

        // =============================================
        // FileDialog (Open / Save)
        // =============================================

        struct FileFilter
        {
            std::wstring description;
            std::wstring pattern;
        };

        struct FileDialogOptions
        {
            std::wstring title;
            std::wstring initialDirectory;
            std::wstring defaultFileName;
            std::wstring defaultExtension;
            std::vector<FileFilter> filters{};
            bool allowMultiSelect = false;
            bool overwritePrompt = true;
            bool fileMustExist = true;
        };

        class MIXFRAME_API FileDialog
        {
        public:
            static bool ShowOpen(
                HWND owner,
                const FileDialogOptions& options,
                std::vector<std::wstring>& outPaths
            );

            static bool ShowOpenSingle(
                HWND owner,
                const FileDialogOptions& options,
                std::wstring& outPath
            );

            static bool ShowSave(
                HWND owner,
                const FileDialogOptions& options,
                std::wstring& outPath
            );
        };
    }
}