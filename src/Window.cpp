#include "Window.h"

namespace MixFrame
{
    namespace
    {
        constexpr const wchar_t* WINDOW_CLASS_NAME =
            L"MixFrameWindowClass";
    }

    // =============================================
    // Constructor / Destructor
    // =============================================

    Window::Window()
    {
    }

    Window::~Window()
    {
        Destroy();
    }

    // =============================================
    // Window Class Registration
    // =============================================

    bool Window::RegisterWindowClass()
    {
        static bool registered = false;

        if (registered)
            return true;

        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);

        wc.style = CS_HREDRAW | CS_VREDRAW;

        wc.lpfnWndProc = WindowProc;

        wc.cbClsExtra = 0;
        wc.cbWndExtra = 0;

        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);

        wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
        wc.lpszMenuName = nullptr;
        wc.lpszClassName = WINDOW_CLASS_NAME;

        wc.hIconSm = wc.hIcon;

        if (!RegisterClassExW(&wc))
        {
            if (GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
                return false;
        }

        registered = true;
        return true;
    }

    // =============================================
    // Create
    // =============================================

    bool Window::Create(const WindowDesc& desc)
    {
        if (m_Handle)
            return false;

        if (!RegisterWindowClass())
            return false;

        DWORD style = desc.style | WS_CLIPCHILDREN;

        if (!desc.resizable)
        {
            style &= ~WS_THICKFRAME;
            style &= ~WS_MAXIMIZEBOX;
        }

        m_Width = desc.width;
        m_Height = desc.height;

        m_Handle = CreateWindowExW(
            desc.exStyle,
            WINDOW_CLASS_NAME,
            desc.title.c_str(),
            style,
            desc.x,
            desc.y,
            desc.width,
            desc.height,
            desc.parent,
            nullptr,
            GetModuleHandleW(nullptr),
            this
        );

        if (!m_Handle)
        {
            m_Width = 0;
            m_Height = 0;
            return false;
        }

        m_IsCreated = true;

        RECT clientRc{};
        if (GetClientRect(m_Handle, &clientRc))
        {
            m_Width = clientRc.right - clientRc.left;
            m_Height = clientRc.bottom - clientRc.top;
        }

        if (desc.visible)
        {
            ShowWindow(m_Handle, SW_SHOW);
            UpdateWindow(m_Handle);
        }

        return true;
    }

    // =============================================
    // Destroy
    // =============================================

    void Window::Destroy()
    {
        if (m_Handle && IsWindow(m_Handle))
        {
            DestroyWindow(m_Handle);
        }

        m_Handle = nullptr;
        m_IsCreated = false;
    }

    // =============================================
    // Visibility
    // =============================================

    void Window::Show()
    {
        if (m_Handle)
        {
            ShowWindow(m_Handle, SW_SHOW);
        }
    }

    void Window::Hide()
    {
        if (m_Handle)
        {
            ShowWindow(m_Handle, SW_HIDE);
        }
    }

    // =============================================
    // Window Properties
    // =============================================

    void Window::SetTitle(const std::wstring& title)
    {
        if (m_Handle)
        {
            SetWindowTextW(
                m_Handle,
                title.c_str()
            );
        }
    }

    void Window::SetPosition(int32_t x, int32_t y)
    {
        if (m_Handle)
        {
            SetWindowPos(
                m_Handle,
                nullptr,
                x,
                y,
                0,
                0,
                SWP_NOSIZE |
                SWP_NOZORDER |
                SWP_NOACTIVATE
            );
        }
    }

    void Window::SetSize(int32_t width, int32_t height)
    {
        if (m_Handle)
        {
            SetWindowPos(
                m_Handle,
                nullptr,
                0,
                0,
                width,
                height,
                SWP_NOMOVE |
                SWP_NOZORDER |
                SWP_NOACTIVATE
            );
        }
    }

    // =============================================
    // Window State
    // =============================================

    void Window::Minimize()
    {
        if (m_Handle)
            ShowWindow(m_Handle, SW_MINIMIZE);
    }

    void Window::Maximize()
    {
        if (m_Handle)
            ShowWindow(m_Handle, SW_MAXIMIZE);
    }

    void Window::Restore()
    {
        if (m_Handle)
            ShowWindow(m_Handle, SW_RESTORE);
    }

    // =============================================
    // Callbacks
    // =============================================

    void Window::SetMessageCallback(MessageCallback callback)
    {
        m_MessageCallback = std::move(callback);
    }

    void Window::SetCommandCallback(CommandCallback callback)
    {
        m_CommandCallback = std::move(callback);
    }

    void Window::SetNotifyCallback(NotifyCallback callback)
    {
        m_NotifyCallback = std::move(callback);
    }

    void Window::SetQuitOnDestroy(bool quit)
    {
        m_QuitOnDestroy = quit;
    }

    // =============================================
    // Getters
    // =============================================

    bool Window::IsValid() const
    {
        return m_Handle != nullptr &&
            IsWindow(m_Handle);
    }

    bool Window::IsVisible() const
    {
        return m_Handle &&
            IsWindowVisible(m_Handle);
    }

    HWND Window::GetHandle() const
    {
        return m_Handle;
    }

    int32_t Window::GetWidth() const
    {
        return m_Width;
    }

    int32_t Window::GetHeight() const
    {
        return m_Height;
    }

    // =============================================
    // Events
    // =============================================

    void Window::OnResize(
        int32_t width,
        int32_t height
    )
    {
        // Override in derived classes.
    }

    void Window::OnClose()
    {
        Destroy();
    }

    // =============================================
    // Window Procedure
    // =============================================

    LRESULT CALLBACK Window::WindowProc(
        HWND hwnd,
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    )
    {
        Window* window = nullptr;

        if (message == WM_NCCREATE)
        {
            auto* createStruct =
                reinterpret_cast<CREATESTRUCTW*>(lParam);

            window = static_cast<Window*>(
                createStruct->lpCreateParams
                );

            if (!window)
                return FALSE;

            window->m_Handle = hwnd;

            SetWindowLongPtrW(
                hwnd,
                GWLP_USERDATA,
                reinterpret_cast<LONG_PTR>(window)
            );
        }
        else
        {
            window = reinterpret_cast<Window*>(
                GetWindowLongPtrW(
                    hwnd,
                    GWLP_USERDATA
                )
                );
        }

        if (!window)
        {
            return DefWindowProcW(
                hwnd,
                message,
                wParam,
                lParam
            );
        }

        LRESULT result = window->HandleMessage(
            message,
            wParam,
            lParam
        );

        if (message == WM_NCDESTROY)
        {
            SetWindowLongPtrW(
                hwnd,
                GWLP_USERDATA,
                0
            );

            if (window->m_Handle == hwnd)
            {
                window->m_Handle = nullptr;
                window->m_IsCreated = false;
            }
        }

        return result;
    }

    // =============================================
    // Message Handler
    // =============================================

    LRESULT Window::HandleMessage(
        UINT message,
        WPARAM wParam,
        LPARAM lParam
    )
    {
        if (m_MessageCallback)
        {
            m_MessageCallback(message, wParam, lParam);
        }

        switch (message)
        {
        case WM_COMMAND:
        {
            if (m_CommandCallback)
            {
                m_CommandCallback(wParam, lParam);
            }
            return DefWindowProcW(
                m_Handle,
                message,
                wParam,
                lParam
            );
        }

        case WM_NOTIFY:
        {
            if (m_NotifyCallback)
            {
                return m_NotifyCallback(wParam, lParam);
            }
            return DefWindowProcW(
                m_Handle,
                message,
                wParam,
                lParam
            );
        }

        case WM_SIZE:
        {
            m_Width = LOWORD(lParam);
            m_Height = HIWORD(lParam);

            OnResize(
                m_Width,
                m_Height
            );

            return 0;
        }

        case WM_CLOSE:
        {
            OnClose();
            return 0;
        }

        case WM_DESTROY:
        {
            if (m_QuitOnDestroy)
            {
                PostQuitMessage(0);
            }
            return 0;
        }

        case WM_DPICHANGED:
        {
            RECT* suggestedRect =
                reinterpret_cast<RECT*>(lParam);

            SetWindowPos(
                m_Handle,
                nullptr,
                suggestedRect->left,
                suggestedRect->top,
                suggestedRect->right - suggestedRect->left,
                suggestedRect->bottom - suggestedRect->top,
                SWP_NOZORDER | SWP_NOACTIVATE
            );

            return 0;
        }

        default:
            return DefWindowProcW(
                m_Handle,
                message,
                wParam,
                lParam
            );
        }
    }
}