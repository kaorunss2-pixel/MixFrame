#pragma once

#include "Export.h"
#include "Window.h"

#include <Windows.h>
#include <CommCtrl.h>
#include <cstdint>
#include <functional>
#include <string>

namespace MixFrame
{
    namespace Gui
    {
        // =============================================
        // String Helpers (UTF-8 <-> UTF-16)
        // =============================================

        MIXFRAME_API std::wstring ToWide(const std::string& utf8);
        MIXFRAME_API std::string ToUtf8(const std::wstring& wide);

        // =============================================
        // Control ID Allocator
        // =============================================

        MIXFRAME_API uint16_t AllocateControlId();

        // =============================================
        // Base Control
        // =============================================

        struct ControlDesc
        {
            std::wstring text;
            int32_t x = 0;
            int32_t y = 0;
            int32_t width = 120;
            int32_t height = 28;
            uint16_t id = 0;
            DWORD style = 0; // 0 = use the control default style
            bool visible = true;
            DWORD exStyle = 0;
            HFONT font = nullptr;
        };

        class MIXFRAME_API Control
        {
        public:
            Control();
            virtual ~Control();

            Control(const Control&) = delete;
            Control& operator=(const Control&) = delete;

            bool Create(Window& parent, const ControlDesc& desc);
            virtual void Destroy();

            void Show();
            void Hide();
            void SetEnabled(bool enabled);
            bool IsEnabled() const;

            void SetText(const std::wstring& text);
            void SetTextUtf8(const std::string& utf8Text);
            std::wstring GetText() const;
            std::string GetTextUtf8() const;

            void SetBounds(int32_t x, int32_t y, int32_t width, int32_t height);
            void SetPosition(int32_t x, int32_t y);
            void SetSize(int32_t width, int32_t height);

            void SetFont(HFONT font, bool redraw = true);
            HFONT GetFont() const;

            HWND GetHandle() const;
            HWND GetParentHandle() const;
            uint16_t GetId() const;
            bool IsValid() const;
            bool IsVisible() const;

            virtual void OnCommand(uint16_t notifyCode, LPARAM lParam)
            {
                (void)notifyCode;
                (void)lParam;
            }

            virtual LRESULT OnNotify(NMHDR* hdr)
            {
                (void)hdr;
                return 0;
            }

        protected:
            virtual DWORD GetDefaultStyle() const = 0;
            virtual const wchar_t* GetWindowClassName() const = 0;
            virtual void OnCreated() {}

            void HookParentMessages(Window& parent);

        protected:
            HWND m_Handle = nullptr;
            HWND m_ParentHandle = nullptr;
            HFONT m_Font = nullptr;
            uint16_t m_Id = 0;
        };

        // =============================================
        // Label (STATIC)
        // =============================================

        class MIXFRAME_API Label : public Control
        {
        public:
            enum class Align : uint8_t
            {
                Left = 0,
                Center = 1,
                Right = 2
            };

            void SetAlignment(Align align);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
        };

        // =============================================
        // GroupBox (BUTTON / BS_GROUPBOX)
        // =============================================

        class MIXFRAME_API GroupBox : public Control
        {
        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
        };

        // =============================================
        // Button (BUTTON / BS_PUSHBUTTON)
        // =============================================

        class MIXFRAME_API Button : public Control
        {
        public:
            using ClickCallback = std::function<void()>;

            void SetOnClick(ClickCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            ClickCallback m_OnClick{};
        };

        // =============================================
        // CheckBox (BUTTON / BS_AUTOCHECKBOX)
        // =============================================

        class MIXFRAME_API CheckBox : public Control
        {
        public:
            using ChangeCallback = std::function<void(bool checked)>;

            void SetChecked(bool checked);
            bool IsChecked() const;
            void SetOnChange(ChangeCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            ChangeCallback m_OnChange{};
        };

        // =============================================
        // TextBox (EDIT)
        // =============================================

        class MIXFRAME_API TextBox : public Control
        {
        public:
            using ChangeCallback = std::function<void(const std::wstring& text)>;

            void SetReadOnly(bool readOnly);
            bool IsReadOnly() const;

            void SetMultiline(bool multiline, bool verticalScroll = true);
            void SetPlaceholder(const std::wstring& placeholder);

            void SetMaxLength(size_t maxChars);
            void SelectAll();

            void SetOnChange(ChangeCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            ChangeCallback m_OnChange{};
        };

        // =============================================
        // ComboBox (COMBOBOX)
        // =============================================

        class MIXFRAME_API ComboBox : public Control
        {
        public:
            using SelectionCallback = std::function<void(int index, const std::wstring& itemText)>;

            int AddItem(const std::wstring& item);
            void ClearItems();
            int GetItemCount() const;

            void SetSelectedIndex(int index);
            int GetSelectedIndex() const;
            std::wstring GetSelectedText() const;

            void SetOnSelectionChange(SelectionCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            SelectionCallback m_OnSelectionChange{};
        };

        // =============================================
        // ListBox (LISTBOX)
        // =============================================

        class MIXFRAME_API ListBox : public Control
        {
        public:
            using SelectionCallback = std::function<void(int index, const std::wstring& itemText)>;

            int AddItem(const std::wstring& item);
            void ClearItems();
            int GetItemCount() const;

            void SetSelectedIndex(int index);
            int GetSelectedIndex() const;
            std::wstring GetItemText(int index) const;

            void SetOnSelectionChange(SelectionCallback callback);
            void SetOnDoubleClick(SelectionCallback callback);

        protected:
            DWORD GetDefaultStyle() const override;
            const wchar_t* GetWindowClassName() const override;
            void OnCommand(uint16_t notifyCode, LPARAM lParam) override;

        private:
            SelectionCallback m_OnSelectionChange{};
            SelectionCallback m_OnDoubleClick{};
        };

        // =============================================
        // UI Font Helper (System Default Message Font)
        // =============================================

        class MIXFRAME_API UiFont
        {
        public:
            UiFont();
            ~UiFont();

            UiFont(const UiFont&) = delete;
            UiFont& operator=(const UiFont&) = delete;

            bool CreateMessageFont(int pointSizeDelta = 0);
            void Destroy();
            HFONT GetHandle() const;

        private:
            HFONT m_Font = nullptr;
        };
    }
}