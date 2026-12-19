#include "GuiControl.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include <utility>

#pragma comment(lib, "Comctl32.lib")

namespace MixFrame
{
    namespace Gui
    {
        namespace
        {
            std::atomic<uint16_t> g_NextControlId{ 1000 };

            void EnsureCommonControls()
            {
                static std::once_flag flag;
                std::call_once(flag, []()
                    {
                        INITCOMMONCONTROLSEX icc{};
                        icc.dwSize = sizeof(icc);
                        icc.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_TAB_CLASSES | ICC_PROGRESS_CLASS;
                        InitCommonControlsEx(&icc);
                    });
            }

            struct ParentHookEntry
            {
                std::unordered_map<HWND, Control*> controlsByHwnd{};
                std::unordered_map<uint16_t, Control*> controlsById{};
            };

            std::mutex g_HookMutex{};
            std::unordered_map<HWND, ParentHookEntry> g_ParentHooks{};

            void DispatchCommand(HWND parentHwnd, WPARAM wParam, LPARAM lParam)
            {
                Control* target = nullptr;

                {
                    std::lock_guard<std::mutex> lock(g_HookMutex);
                    std::unordered_map<HWND, ParentHookEntry>::iterator hookIt =
                        g_ParentHooks.find(parentHwnd);
                    if (hookIt == g_ParentHooks.end())
                        return;

                    ParentHookEntry& hook = hookIt->second;
                    const HWND sender = reinterpret_cast<HWND>(lParam);
                    const uint16_t ctrlId = LOWORD(wParam);

                    if (sender != nullptr)
                    {
                        std::unordered_map<HWND, Control*>::iterator byHwnd =
                            hook.controlsByHwnd.find(sender);
                        if (byHwnd != hook.controlsByHwnd.end())
                        {
                            target = byHwnd->second;
                        }
                    }

                    if (target == nullptr)
                    {
                        std::unordered_map<uint16_t, Control*>::iterator byId =
                            hook.controlsById.find(ctrlId);
                        if (byId != hook.controlsById.end())
                        {
                            target = byId->second;
                        }
                    }
                }

                if (target != nullptr)
                {
                    target->OnCommand(HIWORD(wParam), lParam);
                }
            }

            LRESULT DispatchNotify(HWND parentHwnd, WPARAM wParam, LPARAM lParam)
            {
                (void)wParam;
                Control* target = nullptr;
                NMHDR* hdr = reinterpret_cast<NMHDR*>(lParam);

                if (hdr == nullptr)
                    return 0;

                {
                    std::lock_guard<std::mutex> lock(g_HookMutex);
                    std::unordered_map<HWND, ParentHookEntry>::iterator hookIt =
                        g_ParentHooks.find(parentHwnd);
                    if (hookIt == g_ParentHooks.end())
                        return 0;

                    ParentHookEntry& hook = hookIt->second;

                    if (hdr->hwndFrom != nullptr)
                    {
                        std::unordered_map<HWND, Control*>::iterator byHwnd =
                            hook.controlsByHwnd.find(hdr->hwndFrom);
                        if (byHwnd != hook.controlsByHwnd.end())
                        {
                            target = byHwnd->second;
                        }
                    }

                    if (target == nullptr)
                    {
                        const uint16_t ctrlId = static_cast<uint16_t>(hdr->idFrom);
                        std::unordered_map<uint16_t, Control*>::iterator byId =
                            hook.controlsById.find(ctrlId);
                        if (byId != hook.controlsById.end())
                        {
                            target = byId->second;
                        }
                    }
                }

                if (target != nullptr)
                {
                    return target->OnNotify(hdr);
                }

                return 0;
            }

            void RegisterControlHook(Window& parent, Control* control)
            {
                if (!control || !parent.IsValid())
                    return;

                const HWND parentHwnd = parent.GetHandle();
                std::lock_guard<std::mutex> lock(g_HookMutex);

                std::pair<std::unordered_map<HWND, ParentHookEntry>::iterator, bool> insertedPair =
                    g_ParentHooks.insert(std::make_pair(parentHwnd, ParentHookEntry{}));
                ParentHookEntry& entry = insertedPair.first->second;

                if (insertedPair.second)
                {
                    parent.SetCommandCallback(
                        [parentHwnd](WPARAM wParam, LPARAM lParam)
                        {
                            DispatchCommand(parentHwnd, wParam, lParam);
                        }
                    );

                    parent.SetNotifyCallback(
                        [parentHwnd](WPARAM wParam, LPARAM lParam) -> LRESULT
                        {
                            return DispatchNotify(parentHwnd, wParam, lParam);
                        }
                    );
                }

                if (control->GetHandle() != nullptr)
                {
                    entry.controlsByHwnd[control->GetHandle()] = control;
                }
                if (control->GetId() != 0)
                {
                    entry.controlsById[control->GetId()] = control;
                }
            }

            void UnregisterControlHook(HWND parentHwnd, HWND controlHwnd, uint16_t controlId)
            {
                if (parentHwnd == nullptr)
                    return;

                std::lock_guard<std::mutex> lock(g_HookMutex);
                std::unordered_map<HWND, ParentHookEntry>::iterator hookIt =
                    g_ParentHooks.find(parentHwnd);
                if (hookIt == g_ParentHooks.end())
                    return;

                ParentHookEntry& hook = hookIt->second;
                if (controlHwnd != nullptr)
                {
                    hook.controlsByHwnd.erase(controlHwnd);
                }
                if (controlId != 0)
                {
                    hook.controlsById.erase(controlId);
                }

                if (hook.controlsByHwnd.empty() && hook.controlsById.empty())
                {
                    g_ParentHooks.erase(hookIt);
                }
            }
        }

        // =============================================
        // String Helpers
        // =============================================

        std::wstring ToWide(const std::string& utf8)
        {
            if (utf8.empty())
                return std::wstring();

            const int required = MultiByteToWideChar(
                CP_UTF8,
                0,
                utf8.data(),
                static_cast<int>(utf8.size()),
                nullptr,
                0
            );

            if (required <= 0)
                return std::wstring();

            std::wstring result(static_cast<size_t>(required), L'\0');
            MultiByteToWideChar(
                CP_UTF8,
                0,
                utf8.data(),
                static_cast<int>(utf8.size()),
                &result[0],
                required
            );
            return result;
        }

        std::string ToUtf8(const std::wstring& wide)
        {
            if (wide.empty())
                return std::string();

            const int required = WideCharToMultiByte(
                CP_UTF8,
                0,
                wide.data(),
                static_cast<int>(wide.size()),
                nullptr,
                0,
                nullptr,
                nullptr
            );

            if (required <= 0)
                return std::string();

            std::string result(static_cast<size_t>(required), '\0');
            WideCharToMultiByte(
                CP_UTF8,
                0,
                wide.data(),
                static_cast<int>(wide.size()),
                &result[0],
                required,
                nullptr,
                nullptr
            );
            return result;
        }

        uint16_t AllocateControlId()
        {
            uint16_t id = g_NextControlId.fetch_add(1, std::memory_order_relaxed);
            if (id < 1000)
            {
                g_NextControlId.store(1001, std::memory_order_relaxed);
                id = 1000;
            }
            return id;
        }

        // =============================================
        // Control
        // =============================================

        Control::Control() = default;

        Control::~Control()
        {
            Destroy();
        }

        bool Control::Create(Window& parent, const ControlDesc& desc)
        {
            if (m_Handle != nullptr || !parent.IsValid())
                return false;

            m_ParentHandle = parent.GetHandle();
            m_Id = (desc.id != 0) ? desc.id : AllocateControlId();

            EnsureCommonControls();

            DWORD style = (desc.style != 0) ? desc.style : GetDefaultStyle();
            style |= WS_CHILD | WS_CLIPSIBLINGS;
            if (desc.visible)
                style |= WS_VISIBLE;
            else
                style &= ~static_cast<DWORD>(WS_VISIBLE);

            m_Handle = CreateWindowExW(
                desc.exStyle,
                GetWindowClassName(),
                desc.text.c_str(),
                style,
                desc.x,
                desc.y,
                desc.width,
                desc.height,
                m_ParentHandle,
                reinterpret_cast<HMENU>(static_cast<uintptr_t>(m_Id)),
                GetModuleHandleW(nullptr),
                nullptr
            );

            if (m_Handle == nullptr)
            {
                m_ParentHandle = nullptr;
                m_Id = 0;
                return false;
            }

            HookParentMessages(parent);

            if (desc.font != nullptr)
            {
                SetFont(desc.font, false);
            }

            OnCreated();

            if (desc.visible)
            {
                ShowWindow(m_Handle, SW_SHOW);
                RedrawWindow(m_Handle, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_UPDATENOW | RDW_ALLCHILDREN);
            }
            return true;
        }

        void Control::Destroy()
        {
            const HWND oldParent = m_ParentHandle;
            const HWND oldHandle = m_Handle;
            const uint16_t oldId = m_Id;

            // Unregister first so no command is dispatched to a half-destroyed object
            UnregisterControlHook(oldParent, oldHandle, oldId);

            if (oldHandle != nullptr && IsWindow(oldHandle))
            {
                DestroyWindow(oldHandle);
            }

            m_Handle = nullptr;
            m_ParentHandle = nullptr;
            m_Font = nullptr;
            m_Id = 0;
        }

        void Control::HookParentMessages(Window& parent)
        {
            RegisterControlHook(parent, this);
        }

        void Control::Show()
        {
            if (m_Handle != nullptr)
            {
                ShowWindow(m_Handle, SW_SHOW);
            }
        }

        void Control::Hide()
        {
            if (m_Handle != nullptr)
            {
                ShowWindow(m_Handle, SW_HIDE);
            }
        }

        void Control::SetEnabled(bool enabled)
        {
            if (m_Handle != nullptr)
            {
                EnableWindow(m_Handle, enabled ? TRUE : FALSE);
                RedrawWindow(m_Handle, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            }
        }

        bool Control::IsEnabled() const
        {
            return m_Handle != nullptr && IsWindowEnabled(m_Handle) != FALSE;
        }

        void Control::SetText(const std::wstring& text)
        {
            if (m_Handle != nullptr)
            {
                SetWindowTextW(m_Handle, text.c_str());
                RedrawWindow(m_Handle, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            }
        }

        void Control::SetTextUtf8(const std::string& utf8Text)
        {
            SetText(ToWide(utf8Text));
        }

        std::wstring Control::GetText() const
        {
            if (m_Handle == nullptr || !IsWindow(m_Handle))
                return std::wstring();

            const int len = GetWindowTextLengthW(m_Handle);
            if (len <= 0)
                return std::wstring();

            std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
            const int copied = GetWindowTextW(m_Handle, &buf[0], len + 1);
            if (copied <= 0)
                return std::wstring();

            buf.resize(static_cast<size_t>(copied));
            return buf;
        }

        std::string Control::GetTextUtf8() const
        {
            return ToUtf8(GetText());
        }

        void Control::SetBounds(int32_t x, int32_t y, int32_t width, int32_t height)
        {
            if (m_Handle != nullptr)
            {
                MoveWindow(m_Handle, x, y, width, height, TRUE);
            }
        }

        void Control::SetPosition(int32_t x, int32_t y)
        {
            if (m_Handle != nullptr)
            {
                SetWindowPos(
                    m_Handle,
                    nullptr,
                    x,
                    y,
                    0,
                    0,
                    SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE
                );
            }
        }

        void Control::SetSize(int32_t width, int32_t height)
        {
            if (m_Handle != nullptr)
            {
                SetWindowPos(
                    m_Handle,
                    nullptr,
                    0,
                    0,
                    width,
                    height,
                    SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
                );
            }
        }

        void Control::SetFont(HFONT font, bool redraw)
        {
            m_Font = font;
            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    WM_SETFONT,
                    reinterpret_cast<WPARAM>(m_Font),
                    redraw ? TRUE : FALSE
                );
            }
        }

        HFONT Control::GetFont() const
        {
            return m_Font;
        }

        HWND Control::GetHandle() const
        {
            return m_Handle;
        }

        HWND Control::GetParentHandle() const
        {
            return m_ParentHandle;
        }

        uint16_t Control::GetId() const
        {
            return m_Id;
        }

        bool Control::IsValid() const
        {
            return m_Handle != nullptr && IsWindow(m_Handle) != FALSE;
        }

        bool Control::IsVisible() const
        {
            return m_Handle != nullptr && IsWindowVisible(m_Handle) != FALSE;
        }

        // =============================================
        // Label
        // =============================================

        void Label::SetAlignment(Align align)
        {
            if (m_Handle == nullptr)
                return;

            LONG_PTR style = GetWindowLongPtrW(m_Handle, GWL_STYLE);
            style &= ~(SS_LEFT | SS_CENTER | SS_RIGHT);

            switch (align)
            {
            case Align::Center:
                style |= SS_CENTER;
                break;
            case Align::Right:
                style |= SS_RIGHT;
                break;
            case Align::Left:
            default:
                style |= SS_LEFT;
                break;
            }

            SetWindowLongPtrW(m_Handle, GWL_STYLE, style);
            InvalidateRect(m_Handle, nullptr, TRUE);
        }

        DWORD Label::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | SS_LEFT;
        }

        const wchar_t* Label::GetWindowClassName() const
        {
            return L"STATIC";
        }

        // =============================================
        // GroupBox
        // =============================================

        DWORD GroupBox::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | BS_GROUPBOX;
        }

        const wchar_t* GroupBox::GetWindowClassName() const
        {
            return L"BUTTON";
        }

        // =============================================
        // Button
        // =============================================

        void Button::SetOnClick(ClickCallback callback)
        {
            m_OnClick = std::move(callback);
        }

        DWORD Button::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON;
        }

        const wchar_t* Button::GetWindowClassName() const
        {
            return L"BUTTON";
        }

        void Button::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            if (notifyCode == BN_CLICKED && m_OnClick)
            {
                m_OnClick();
            }
        }

        // =============================================
        // CheckBox
        // =============================================

        void CheckBox::SetChecked(bool checked)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    BM_SETCHECK,
                    checked ? BST_CHECKED : BST_UNCHECKED,
                    0
                );
                RedrawWindow(m_Handle, nullptr, nullptr, RDW_INVALIDATE | RDW_UPDATENOW);
            }
        }

        bool CheckBox::IsChecked() const
        {
            if (m_Handle == nullptr)
                return false;

            const LRESULT state = SendMessageW(m_Handle, BM_GETCHECK, 0, 0);
            return state == BST_CHECKED;
        }

        void CheckBox::SetOnChange(ChangeCallback callback)
        {
            m_OnChange = std::move(callback);
        }

        DWORD CheckBox::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX;
        }

        const wchar_t* CheckBox::GetWindowClassName() const
        {
            return L"BUTTON";
        }

        void CheckBox::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            if (notifyCode == BN_CLICKED && m_OnChange)
            {
                m_OnChange(IsChecked());
            }
        }

        // =============================================
        // TextBox
        // =============================================

        void TextBox::SetReadOnly(bool readOnly)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, EM_SETREADONLY, readOnly ? TRUE : FALSE, 0);
            }
        }

        bool TextBox::IsReadOnly() const
        {
            if (m_Handle == nullptr)
                return false;

            const LONG_PTR style = GetWindowLongPtrW(m_Handle, GWL_STYLE);
            return (style & ES_READONLY) != 0;
        }

        void TextBox::SetMultiline(bool multiline, bool verticalScroll)
        {
            if (m_Handle == nullptr)
                return;

            LONG_PTR style = GetWindowLongPtrW(m_Handle, GWL_STYLE);
            if (multiline)
            {
                style |= ES_MULTILINE | ES_WANTRETURN;
                if (verticalScroll)
                    style |= WS_VSCROLL;
            }
            else
            {
                style &= ~(ES_MULTILINE | ES_WANTRETURN | WS_VSCROLL);
            }

            SetWindowLongPtrW(m_Handle, GWL_STYLE, style);
            SetWindowPos(
                m_Handle,
                nullptr,
                0,
                0,
                0,
                0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED
            );
        }

        void TextBox::SetPlaceholder(const std::wstring& placeholder)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    EM_SETCUEBANNER,
                    FALSE,
                    reinterpret_cast<LPARAM>(placeholder.c_str())
                );
            }
        }

        void TextBox::SetMaxLength(size_t maxChars)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, EM_SETLIMITTEXT, static_cast<WPARAM>(maxChars), 0);
            }
        }

        void TextBox::SelectAll()
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, EM_SETSEL, 0, -1);
            }
        }

        void TextBox::SetOnChange(ChangeCallback callback)
        {
            m_OnChange = std::move(callback);
        }

        DWORD TextBox::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | ES_AUTOHSCROLL;
        }

        const wchar_t* TextBox::GetWindowClassName() const
        {
            return L"EDIT";
        }

        void TextBox::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            if (notifyCode == EN_CHANGE && m_OnChange)
            {
                m_OnChange(GetText());
            }
        }

        // =============================================
        // ComboBox
        // =============================================

        int ComboBox::AddItem(const std::wstring& item)
        {
            if (m_Handle == nullptr)
                return CB_ERR;

            return static_cast<int>(
                SendMessageW(m_Handle, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()))
                );
        }

        void ComboBox::ClearItems()
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, CB_RESETCONTENT, 0, 0);
            }
        }

        int ComboBox::GetItemCount() const
        {
            if (m_Handle == nullptr)
                return 0;

            const LRESULT count = SendMessageW(m_Handle, CB_GETCOUNT, 0, 0);
            return (count > 0) ? static_cast<int>(count) : 0;
        }

        void ComboBox::SetSelectedIndex(int index)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
            }
        }

        int ComboBox::GetSelectedIndex() const
        {
            if (m_Handle == nullptr)
                return -1;

            const LRESULT idx = SendMessageW(m_Handle, CB_GETCURSEL, 0, 0);
            return (idx == CB_ERR) ? -1 : static_cast<int>(idx);
        }

        std::wstring ComboBox::GetSelectedText() const
        {
            const int idx = GetSelectedIndex();
            if (m_Handle == nullptr || idx < 0)
                return std::wstring();

            const LRESULT len = SendMessageW(m_Handle, CB_GETLBTEXTLEN, static_cast<WPARAM>(idx), 0);
            if (len == CB_ERR || len <= 0)
                return std::wstring();

            std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
            const LRESULT copied = SendMessageW(
                m_Handle,
                CB_GETLBTEXT,
                static_cast<WPARAM>(idx),
                reinterpret_cast<LPARAM>(&buf[0])
            );
            if (copied == CB_ERR || copied <= 0)
                return std::wstring();

            buf.resize(static_cast<size_t>(copied));
            return buf;
        }

        void ComboBox::SetOnSelectionChange(SelectionCallback callback)
        {
            m_OnSelectionChange = std::move(callback);
        }

        DWORD ComboBox::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL;
        }

        const wchar_t* ComboBox::GetWindowClassName() const
        {
            return L"COMBOBOX";
        }

        void ComboBox::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            if (notifyCode == CBN_SELCHANGE && m_OnSelectionChange)
            {
                m_OnSelectionChange(GetSelectedIndex(), GetSelectedText());
            }
        }

        // =============================================
        // ListBox
        // =============================================

        int ListBox::AddItem(const std::wstring& item)
        {
            if (m_Handle == nullptr)
                return LB_ERR;

            return static_cast<int>(
                SendMessageW(m_Handle, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.c_str()))
                );
        }

        void ListBox::ClearItems()
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, LB_RESETCONTENT, 0, 0);
            }
        }

        int ListBox::GetItemCount() const
        {
            if (m_Handle == nullptr)
                return 0;

            const LRESULT count = SendMessageW(m_Handle, LB_GETCOUNT, 0, 0);
            return (count > 0) ? static_cast<int>(count) : 0;
        }

        void ListBox::SetSelectedIndex(int index)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, LB_SETCURSEL, static_cast<WPARAM>(index), 0);
            }
        }

        int ListBox::GetSelectedIndex() const
        {
            if (m_Handle == nullptr)
                return -1;

            const LRESULT idx = SendMessageW(m_Handle, LB_GETCURSEL, 0, 0);
            return (idx == LB_ERR) ? -1 : static_cast<int>(idx);
        }

        std::wstring ListBox::GetItemText(int index) const
        {
            if (m_Handle == nullptr || index < 0)
                return std::wstring();

            const LRESULT len = SendMessageW(m_Handle, LB_GETTEXTLEN, static_cast<WPARAM>(index), 0);
            if (len == LB_ERR || len <= 0)
                return std::wstring();

            std::wstring buf(static_cast<size_t>(len) + 1, L'\0');
            const LRESULT copied = SendMessageW(
                m_Handle,
                LB_GETTEXT,
                static_cast<WPARAM>(index),
                reinterpret_cast<LPARAM>(&buf[0])
            );
            if (copied == LB_ERR || copied <= 0)
                return std::wstring();

            buf.resize(static_cast<size_t>(copied));
            return buf;
        }

        void ListBox::SetOnSelectionChange(SelectionCallback callback)
        {
            m_OnSelectionChange = std::move(callback);
        }

        void ListBox::SetOnDoubleClick(SelectionCallback callback)
        {
            m_OnDoubleClick = std::move(callback);
        }

        DWORD ListBox::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_BORDER | LBS_NOTIFY | WS_VSCROLL;
        }

        const wchar_t* ListBox::GetWindowClassName() const
        {
            return L"LISTBOX";
        }

        void ListBox::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            const int idx = GetSelectedIndex();
            const std::wstring text = (idx >= 0) ? GetItemText(idx) : std::wstring();

            if (notifyCode == LBN_SELCHANGE && m_OnSelectionChange)
            {
                m_OnSelectionChange(idx, text);
            }
            else if (notifyCode == LBN_DBLCLK && m_OnDoubleClick)
            {
                m_OnDoubleClick(idx, text);
            }
        }

        // =============================================
        // UiFont
        // =============================================

        UiFont::UiFont() = default;

        UiFont::~UiFont()
        {
            Destroy();
        }

        bool UiFont::CreateMessageFont(int pointSizeDelta)
        {
            Destroy();

            NONCLIENTMETRICSW ncm{};
            ncm.cbSize = sizeof(ncm);

            if (!SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0))
                return false;

            LOGFONTW lf = ncm.lfMessageFont;
            if (pointSizeDelta != 0)
            {
                HDC hdc = GetDC(nullptr);
                if (hdc != nullptr)
                {
                    const int dpiY = GetDeviceCaps(hdc, LOGPIXELSY);
                    ReleaseDC(nullptr, hdc);

                    const int deltaPixels = -MulDiv(pointSizeDelta, dpiY, 72);
                    lf.lfHeight = (lf.lfHeight < 0) ? (lf.lfHeight + deltaPixels) : (lf.lfHeight - deltaPixels);
                }
            }

            m_Font = CreateFontIndirectW(&lf);
            return m_Font != nullptr;
        }

        void UiFont::Destroy()
        {
            if (m_Font != nullptr)
            {
                DeleteObject(m_Font);
                m_Font = nullptr;
            }
        }

        HFONT UiFont::GetHandle() const
        {
            return m_Font;
        }
    }
}