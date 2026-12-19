#include "GuiExtensions.h"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <unordered_map>

#pragma comment(lib, "Comctl32.lib")
#pragma comment(lib, "Comdlg32.lib")

namespace MixFrame
{
    namespace Gui
    {
        namespace
        {
            std::atomic<uint16_t> g_NextMenuId{ 20000 };

            struct SliderEntry
            {
                HWND hwnd = nullptr;
                Slider* owner = nullptr;
            };

            std::mutex g_ExtMutex{};
            std::vector<SliderEntry> g_Sliders{};
            std::unordered_map<uint16_t, MenuBar::CommandCallback> g_MenuCallbacks{};

            uint16_t AllocateMenuId(uint16_t customId)
            {
                if (customId != 0)
                    return customId;

                uint16_t id = g_NextMenuId.fetch_add(1, std::memory_order_relaxed);
                if (id < 20000)
                {
                    g_NextMenuId.store(20001, std::memory_order_relaxed);
                    id = 20000;
                }
                return id;
            }

            Slider* FindSliderByHwnd(HWND sliderHwnd)
            {
                if (sliderHwnd == nullptr)
                    return nullptr;

                std::lock_guard<std::mutex> lock(g_ExtMutex);
                for (size_t i = 0; i < g_Sliders.size(); ++i)
                {
                    if (g_Sliders[i].hwnd == sliderHwnd)
                    {
                        return g_Sliders[i].owner;
                    }
                }
                return nullptr;
            }

            void UnregisterSlider(HWND sliderHwnd)
            {
                if (sliderHwnd == nullptr)
                    return;

                std::lock_guard<std::mutex> lock(g_ExtMutex);
                for (size_t i = 0; i < g_Sliders.size(); ++i)
                {
                    if (g_Sliders[i].hwnd == sliderHwnd)
                    {
                        g_Sliders.erase(g_Sliders.begin() + static_cast<ptrdiff_t>(i));
                        return;
                    }
                }
            }

            constexpr UINT_PTR kParentSubclassId = 0x4D465850;

            LRESULT CALLBACK ExtendedParentSubClassProc(
                HWND hwnd,
                UINT message,
                WPARAM wParam,
                LPARAM lParam,
                UINT_PTR idSubclass,
                DWORD_PTR refData
            )
            {
                (void)refData;

                if (message == WM_HSCROLL || message == WM_VSCROLL)
                {
                    Slider* target = FindSliderByHwnd(reinterpret_cast<HWND>(lParam));
                    const LRESULT res = DefSubclassProc(hwnd, message, wParam, lParam);

                    if (target != nullptr && target->IsValid())
                    {
                        target->NotifyValueChanged();
                    }
                    return res;
                }

                if (message == WM_COMMAND && reinterpret_cast<HWND>(lParam) == nullptr)
                {
                    const uint16_t cmdId = LOWORD(wParam);
                    MenuBar::CommandCallback cb{};
                    {
                        std::lock_guard<std::mutex> lock(g_ExtMutex);
                        std::unordered_map<uint16_t, MenuBar::CommandCallback>::iterator it =
                            g_MenuCallbacks.find(cmdId);
                        if (it != g_MenuCallbacks.end())
                        {
                            cb = it->second;
                        }
                    }

                    if (cb)
                    {
                        cb();
                    }
                }
                else if (message == WM_NCDESTROY)
                {
                    RemoveWindowSubclass(hwnd, ExtendedParentSubClassProc, idSubclass);
                }

                return DefSubclassProc(hwnd, message, wParam, lParam);
            }

            void EnsureParentSubClass(HWND parentHwnd)
            {
                if (parentHwnd == nullptr)
                    return;

                // Idempotent for the same (proc, id) pair; chains safely with other subclasses
                SetWindowSubclass(parentHwnd, ExtendedParentSubClassProc, kParentSubclassId, 0);
            }

            std::wstring BuildFilterString(const std::vector<FileFilter>& filters)
            {
                if (filters.empty())
                {
                    std::wstring def;
                    def.append(L"All Files (*.*)");
                    def.push_back(L'\0');
                    def.append(L"*.*");
                    def.push_back(L'\0');
                    def.push_back(L'\0');
                    return def;
                }

                std::wstring buf;
                for (size_t i = 0; i < filters.size(); ++i)
                {
                    buf.append(filters[i].description);
                    buf.push_back(L'\0');
                    buf.append(filters[i].pattern);
                    buf.push_back(L'\0');
                }
                buf.push_back(L'\0');
                return buf;
            }
        }

        // =============================================
        // RadioButton
        // =============================================

        void RadioButton::SetGroupStart(bool isGroupStart)
        {
            if (m_Handle == nullptr)
                return;

            LONG_PTR style = GetWindowLongPtrW(m_Handle, GWL_STYLE);
            if (isGroupStart)
                style |= WS_GROUP;
            else
                style &= ~WS_GROUP;

            SetWindowLongPtrW(m_Handle, GWL_STYLE, style);
        }

        void RadioButton::SetChecked(bool checked)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    BM_SETCHECK,
                    checked ? BST_CHECKED : BST_UNCHECKED,
                    0
                );
            }
        }

        bool RadioButton::IsChecked() const
        {
            if (m_Handle == nullptr)
                return false;

            return SendMessageW(m_Handle, BM_GETCHECK, 0, 0) == BST_CHECKED;
        }

        void RadioButton::SetOnSelect(SelectCallback callback)
        {
            m_OnSelect = std::move(callback);
        }

        DWORD RadioButton::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTORADIOBUTTON;
        }

        const wchar_t* RadioButton::GetWindowClassName() const
        {
            return L"BUTTON";
        }

        void RadioButton::OnCommand(uint16_t notifyCode, LPARAM lParam)
        {
            (void)lParam;
            if (notifyCode == BN_CLICKED && IsChecked() && m_OnSelect)
            {
                m_OnSelect();
            }
        }

        // =============================================
        // Slider
        // =============================================

        void Slider::OnCreated()
        {
            EnsureParentSubClass(m_ParentHandle);

            {
                std::lock_guard<std::mutex> lock(g_ExtMutex);
                bool found = false;
                for (size_t i = 0; i < g_Sliders.size(); ++i)
                {
                    if (g_Sliders[i].hwnd == m_Handle)
                    {
                        g_Sliders[i].owner = this;
                        found = true;
                        break;
                    }
                }
                if (!found)
                {
                    g_Sliders.push_back(SliderEntry{ m_Handle, this });
                }
            }

            SendMessageW(
                m_Handle,
                TBM_SETRANGE,
                TRUE,
                MAKELPARAM(m_Min, m_Max)
            );
            SendMessageW(m_Handle, TBM_SETPOS, TRUE, m_Min);
        }

        Slider::~Slider()
        {
            UnregisterSlider(m_Handle);
        }

        void Slider::Destroy()
        {
            UnregisterSlider(m_Handle);
            Control::Destroy();
        }

        void Slider::HookParentMessages(Window& parent)
        {
            Control::HookParentMessages(parent);
            EnsureParentSubClass(parent.GetHandle());
        }

        void Slider::SetRange(int minValue, int maxValue, bool redraw)
        {
            if (maxValue < minValue)
            {
                std::swap(minValue, maxValue);
            }

            m_Min = minValue;
            m_Max = maxValue;

            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    TBM_SETRANGE,
                    redraw ? TRUE : FALSE,
                    MAKELPARAM(m_Min, m_Max)
                );
            }
        }

        int Slider::GetMin() const
        {
            return m_Min;
        }

        int Slider::GetMax() const
        {
            return m_Max;
        }

        void Slider::SetValue(int value, bool redraw)
        {
            const int clamped = (std::max)(m_Min, (std::min)(m_Max, value));
            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    TBM_SETPOS,
                    redraw ? TRUE : FALSE,
                    static_cast<LPARAM>(clamped)
                );
            }
        }

        int Slider::GetValue() const
        {
            if (m_Handle == nullptr)
                return m_Min;

            return static_cast<int>(SendMessageW(m_Handle, TBM_GETPOS, 0, 0));
        }

        void Slider::SetPageSize(int pageSize)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, TBM_SETPAGESIZE, 0, static_cast<LPARAM>(pageSize));
            }
        }

        void Slider::SetTickFrequency(int frequency)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, TBM_SETTICFREQ, static_cast<WPARAM>(frequency), 0);
            }
        }

        void Slider::SetOnChange(ChangeCallback callback)
        {
            m_OnChange = std::move(callback);
        }

        void Slider::NotifyValueChanged()
        {
            if (m_OnChange)
            {
                m_OnChange(GetValue());
            }
        }

        DWORD Slider::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | TBS_AUTOTICKS | TBS_HORZ;
        }

        const wchar_t* Slider::GetWindowClassName() const
        {
            return TRACKBAR_CLASSW;
        }

        // =============================================
        // ProgressBar
        // =============================================

        void ProgressBar::OnCreated()
        {
            SendMessageW(
                m_Handle,
                PBM_SETRANGE32,
                static_cast<WPARAM>(m_Min),
                static_cast<LPARAM>(m_Max)
            );
            SendMessageW(m_Handle, PBM_SETPOS, static_cast<WPARAM>(m_Min), 0);
        }

        void ProgressBar::SetRange(int minValue, int maxValue)
        {
            if (maxValue < minValue)
            {
                std::swap(minValue, maxValue);
            }

            m_Min = minValue;
            m_Max = maxValue;

            if (m_Handle != nullptr)
            {
                SendMessageW(
                    m_Handle,
                    PBM_SETRANGE32,
                    static_cast<WPARAM>(m_Min),
                    static_cast<LPARAM>(m_Max)
                );
            }
        }

        int ProgressBar::GetMin() const
        {
            return m_Min;
        }

        int ProgressBar::GetMax() const
        {
            return m_Max;
        }

        void ProgressBar::SetValue(int value)
        {
            const int clamped = (std::max)(m_Min, (std::min)(m_Max, value));
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, PBM_SETPOS, static_cast<WPARAM>(clamped), 0);
            }
        }

        int ProgressBar::GetValue() const
        {
            if (m_Handle == nullptr)
                return m_Min;

            return static_cast<int>(SendMessageW(m_Handle, PBM_GETPOS, 0, 0));
        }

        void ProgressBar::StepIt()
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, PBM_STEPIT, 0, 0);
            }
        }

        void ProgressBar::SetStep(int step)
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, PBM_SETSTEP, static_cast<WPARAM>(step), 0);
            }
        }

        void ProgressBar::SetMarquee(bool enabled, uint32_t intervalMs)
        {
            if (m_Handle == nullptr)
                return;

            m_Marquee = enabled;
            LONG_PTR style = GetWindowLongPtrW(m_Handle, GWL_STYLE);
            if (enabled)
                style |= PBS_MARQUEE;
            else
                style &= ~PBS_MARQUEE;

            SetWindowLongPtrW(m_Handle, GWL_STYLE, style);
            SendMessageW(
                m_Handle,
                PBM_SETMARQUEE,
                enabled ? TRUE : FALSE,
                static_cast<LPARAM>(intervalMs)
            );
        }

        DWORD ProgressBar::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | PBS_SMOOTH;
        }

        const wchar_t* ProgressBar::GetWindowClassName() const
        {
            return PROGRESS_CLASSW;
        }

        // =============================================
        // TabControl
        // =============================================

        void TabControl::OnCreated()
        {
            // Tab body must stay at the bottom of the z-order so sibling controls are drawn above it
            SetWindowPos(m_Handle, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        void TabControl::Destroy()
        {
            m_Bindings.clear();
            Control::Destroy();
        }

        int TabControl::AddTab(const std::wstring& text)
        {
            return InsertTab(GetTabCount(), text);
        }

        int TabControl::InsertTab(int index, const std::wstring& text)
        {
            if (m_Handle == nullptr)
                return -1;

            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = const_cast<wchar_t*>(text.c_str());

            const LRESULT inserted = SendMessageW(
                m_Handle,
                TCM_INSERTITEMW,
                static_cast<WPARAM>(index),
                reinterpret_cast<LPARAM>(&item)
            );

            UpdatePageVisibility();
            return static_cast<int>(inserted);
        }

        bool TabControl::RemoveTab(int index)
        {
            if (m_Handle == nullptr || index < 0)
                return false;

            const BOOL ok = SendMessageW(
                m_Handle,
                TCM_DELETEITEM,
                static_cast<WPARAM>(index),
                0
            ) != FALSE;

            if (ok)
            {
                for (size_t i = 0; i < m_Bindings.size();)
                {
                    if (m_Bindings[i].tabIndex == index)
                    {
                        m_Bindings.erase(m_Bindings.begin() + static_cast<ptrdiff_t>(i));
                    }
                    else
                    {
                        if (m_Bindings[i].tabIndex > index)
                        {
                            --m_Bindings[i].tabIndex;
                        }
                        ++i;
                    }
                }
                UpdatePageVisibility();
            }

            return ok;
        }

        void TabControl::ClearTabs()
        {
            if (m_Handle != nullptr)
            {
                SendMessageW(m_Handle, TCM_DELETEALLITEMS, 0, 0);
            }
            m_Bindings.clear();
        }

        int TabControl::GetTabCount() const
        {
            if (m_Handle == nullptr)
                return 0;

            const LRESULT count = SendMessageW(m_Handle, TCM_GETITEMCOUNT, 0, 0);
            return (count > 0) ? static_cast<int>(count) : 0;
        }

        void TabControl::SetSelectedIndex(int index)
        {
            if (m_Handle == nullptr || index < 0)
                return;

            SendMessageW(m_Handle, TCM_SETCURSEL, static_cast<WPARAM>(index), 0);
            UpdatePageVisibility();
        }

        int TabControl::GetSelectedIndex() const
        {
            if (m_Handle == nullptr)
                return -1;

            return static_cast<int>(SendMessageW(m_Handle, TCM_GETCURSEL, 0, 0));
        }

        std::wstring TabControl::GetTabText(int index) const
        {
            if (m_Handle == nullptr || index < 0)
                return std::wstring();

            wchar_t buf[256]{};
            TCITEMW item{};
            item.mask = TCIF_TEXT;
            item.pszText = buf;
            item.cchTextMax = 255;

            const BOOL ok = SendMessageW(
                m_Handle,
                TCM_GETITEMW,
                static_cast<WPARAM>(index),
                reinterpret_cast<LPARAM>(&item)
            ) != FALSE;

            return ok ? std::wstring(buf) : std::wstring();
        }

        void TabControl::AttachPageControl(int tabIndex, Control* control)
        {
            if (control == nullptr || tabIndex < 0)
                return;

            for (size_t i = 0; i < m_Bindings.size(); ++i)
            {
                if (m_Bindings[i].control == control)
                {
                    m_Bindings[i].tabIndex = tabIndex;
                    UpdatePageVisibility();
                    return;
                }
            }

            m_Bindings.push_back(TabPageBinding{ tabIndex, control });
            UpdatePageVisibility();
        }

        void TabControl::UpdatePageVisibility()
        {
            const int selected = GetSelectedIndex();
            for (size_t i = 0; i < m_Bindings.size(); ++i)
            {
                Control* ctrl = m_Bindings[i].control;
                if (ctrl != nullptr && ctrl->IsValid())
                {
                    if (m_Bindings[i].tabIndex == selected)
                    {
                        ctrl->Show();
                        SetWindowPos(ctrl->GetHandle(), HWND_TOP, 0, 0, 0, 0,
                            SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    }
                    else
                        ctrl->Hide();
                }
            }

            if (m_Handle != nullptr)
            {
                SetWindowPos(m_Handle, HWND_BOTTOM, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
        }

        void TabControl::SetOnSelectionChange(SelectionChangeCallback callback)
        {
            m_OnSelectionChange = std::move(callback);
        }

        DWORD TabControl::GetDefaultStyle() const
        {
            return WS_CHILD | WS_VISIBLE | WS_TABSTOP | TCS_TABS;
        }

        const wchar_t* TabControl::GetWindowClassName() const
        {
            return WC_TABCONTROLW;
        }

        LRESULT TabControl::OnNotify(NMHDR* hdr)
        {
            if (hdr != nullptr && hdr->code == TCN_SELCHANGE)
            {
                UpdatePageVisibility();
                const int idx = GetSelectedIndex();
                if (m_OnSelectionChange)
                {
                    m_OnSelectionChange(idx, GetTabText(idx));
                }
            }
            return 0;
        }

        // =============================================
        // MenuBar
        // =============================================

        MenuBar::MenuBar() = default;

        MenuBar::~MenuBar()
        {
            Destroy();
        }

        bool MenuBar::Create()
        {
            Destroy();
            m_MenuBar = CreateMenu();
            return m_MenuBar != nullptr;
        }

        void MenuBar::Destroy()
        {
            Detach();

            for (size_t i = 0; i < m_SubMenus.size(); ++i)
            {
                if (m_SubMenus[i] != nullptr && IsMenu(m_SubMenus[i]))
                {
                    DestroyMenu(m_SubMenus[i]);
                }
            }
            m_SubMenus.clear();

            if (m_MenuBar != nullptr)
            {
                if (IsMenu(m_MenuBar))
                {
                    DestroyMenu(m_MenuBar);
                }
                m_MenuBar = nullptr;
            }
        }

        bool MenuBar::AttachTo(Window& window)
        {
            if (m_MenuBar == nullptr || !window.IsValid())
                return false;

            const HWND hwnd = window.GetHandle();
            EnsureCommandHook(window);

            if (SetMenu(hwnd, m_MenuBar) == FALSE)
                return false;

            m_AttachedWindow = hwnd;
            DrawMenuBar(hwnd);
            return true;
        }

        void MenuBar::Detach()
        {
            if (m_AttachedWindow != nullptr && IsWindow(m_AttachedWindow))
            {
                SetMenu(m_AttachedWindow, nullptr);
                DrawMenuBar(m_AttachedWindow);
            }
            m_AttachedWindow = nullptr;
        }

        void MenuBar::EnsureCommandHook(Window& window)
        {
            EnsureParentSubClass(window.GetHandle());
        }

        MenuBar::SubMenuHandle MenuBar::AddPopupMenu(const std::wstring& title)
        {
            if (m_MenuBar == nullptr)
                return SubMenuHandle{};

            HMENU popup = CreatePopupMenu();
            if (popup == nullptr)
                return SubMenuHandle{};

            AppendMenuW(
                m_MenuBar,
                MF_POPUP | MF_STRING,
                reinterpret_cast<UINT_PTR>(popup),
                title.c_str()
            );

            m_SubMenus.push_back(popup);

            if (m_AttachedWindow != nullptr && IsWindow(m_AttachedWindow))
            {
                DrawMenuBar(m_AttachedWindow);
            }

            return SubMenuHandle{ popup };
        }

        uint16_t MenuBar::AddItem(
            SubMenuHandle popup,
            const std::wstring& text,
            CommandCallback callback,
            uint16_t customId
        )
        {
            if (!popup.IsValid())
                return 0;

            const uint16_t id = AllocateMenuId(customId);
            AppendMenuW(popup.handle, MF_STRING, static_cast<UINT_PTR>(id), text.c_str());

            if (callback)
            {
                std::lock_guard<std::mutex> lock(g_ExtMutex);
                g_MenuCallbacks[id] = std::move(callback);
            }

            return id;
        }

        uint16_t MenuBar::AddCheckItem(
            SubMenuHandle popup,
            const std::wstring& text,
            bool checked,
            CommandCallback callback,
            uint16_t customId
        )
        {
            const uint16_t id = AddItem(popup, text, std::move(callback), customId);
            if (id != 0)
            {
                SetItemChecked(id, checked);
            }
            return id;
        }

        void MenuBar::AddSeparator(SubMenuHandle popup)
        {
            if (popup.IsValid())
            {
                AppendMenuW(popup.handle, MF_SEPARATOR, 0, nullptr);
            }
        }

        void MenuBar::SetItemEnabled(uint16_t itemId, bool enabled)
        {
            if (m_MenuBar == nullptr || itemId == 0)
                return;

            EnableMenuItem(
                m_MenuBar,
                static_cast<UINT>(itemId),
                MF_BYCOMMAND | (enabled ? MF_ENABLED : MF_GRAYED)
            );
        }

        void MenuBar::SetItemChecked(uint16_t itemId, bool checked)
        {
            if (m_MenuBar == nullptr || itemId == 0)
                return;

            CheckMenuItem(
                m_MenuBar,
                static_cast<UINT>(itemId),
                MF_BYCOMMAND | (checked ? MF_CHECKED : MF_UNCHECKED)
            );
        }

        HMENU MenuBar::GetHandle() const
        {
            return m_MenuBar;
        }

        bool MenuBar::IsValid() const
        {
            return m_MenuBar != nullptr && IsMenu(m_MenuBar) != FALSE;
        }

        // =============================================
        // FileDialog
        // =============================================

        bool FileDialog::ShowOpen(
            HWND owner,
            const FileDialogOptions& options,
            std::vector<std::wstring>& outPaths
        )
        {
            outPaths.clear();

            std::wstring filterStr = BuildFilterString(options.filters);
            std::wstring fileBuffer(32768, L'\0');
            if (!options.defaultFileName.empty())
            {
                const size_t copyLen = (std::min)(options.defaultFileName.size(), fileBuffer.size() - 1);
                fileBuffer.replace(0, copyLen, options.defaultFileName, 0, copyLen);
            }

            DWORD flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (options.fileMustExist)
                flags |= OFN_FILEMUSTEXIST;
            if (options.allowMultiSelect)
                flags |= OFN_ALLOWMULTISELECT | OFN_EXPLORER;

            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = owner;
            ofn.lpstrFilter = filterStr.c_str();
            ofn.nFilterIndex = 1;
            ofn.lpstrFile = &fileBuffer[0];
            ofn.nMaxFile = static_cast<DWORD>(fileBuffer.size());
            ofn.lpstrInitialDir = options.initialDirectory.empty() ? nullptr : options.initialDirectory.c_str();
            ofn.lpstrTitle = options.title.empty() ? nullptr : options.title.c_str();
            ofn.lpstrDefExt = options.defaultExtension.empty() ? nullptr : options.defaultExtension.c_str();
            ofn.Flags = flags;

            if (GetOpenFileNameW(&ofn) == FALSE)
                return false;

            if (!options.allowMultiSelect)
            {
                outPaths.push_back(std::wstring(fileBuffer.c_str()));
                return true;
            }

            const wchar_t* p = fileBuffer.c_str();
            std::wstring first(p);
            p += first.size() + 1;

            if (*p == L'\0')
            {
                outPaths.push_back(first);
                return true;
            }

            std::wstring dir = first;
            if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/')
            {
                dir.push_back(L'\\');
            }

            while (*p != L'\0')
            {
                std::wstring name(p);
                outPaths.push_back(dir + name);
                p += name.size() + 1;
            }

            return !outPaths.empty();
        }

        bool FileDialog::ShowOpenSingle(
            HWND owner,
            const FileDialogOptions& options,
            std::wstring& outPath
        )
        {
            outPath.clear();
            FileDialogOptions singleOpts = options;
            singleOpts.allowMultiSelect = false;

            std::vector<std::wstring> paths;
            if (!ShowOpen(owner, singleOpts, paths) || paths.empty())
                return false;

            outPath = paths[0];
            return true;
        }

        bool FileDialog::ShowSave(
            HWND owner,
            const FileDialogOptions& options,
            std::wstring& outPath
        )
        {
            outPath.clear();

            std::wstring filterStr = BuildFilterString(options.filters);
            std::wstring fileBuffer(32768, L'\0');
            if (!options.defaultFileName.empty())
            {
                const size_t copyLen = (std::min)(options.defaultFileName.size(), fileBuffer.size() - 1);
                fileBuffer.replace(0, copyLen, options.defaultFileName, 0, copyLen);
            }

            DWORD flags = OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
            if (options.overwritePrompt)
                flags |= OFN_OVERWRITEPROMPT;

            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = owner;
            ofn.lpstrFilter = filterStr.c_str();
            ofn.nFilterIndex = 1;
            ofn.lpstrFile = &fileBuffer[0];
            ofn.nMaxFile = static_cast<DWORD>(fileBuffer.size());
            ofn.lpstrInitialDir = options.initialDirectory.empty() ? nullptr : options.initialDirectory.c_str();
            ofn.lpstrTitle = options.title.empty() ? nullptr : options.title.c_str();
            ofn.lpstrDefExt = options.defaultExtension.empty() ? nullptr : options.defaultExtension.c_str();
            ofn.Flags = flags;

            if (GetSaveFileNameW(&ofn) == FALSE)
                return false;

            outPath = std::wstring(fileBuffer.c_str());
            return true;
        }
    }
}