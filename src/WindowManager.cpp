
#include "WindowManager.h"

#include <algorithm>

namespace MixFrame
{
    // =============================================
    // Constructor / Destructor
    // =============================================

    WindowManager::WindowManager()
    {
    }

    WindowManager::~WindowManager()
    {
        DestroyAll();
    }

    // =============================================
    // Window Registration
    // =============================================

    bool WindowManager::AddWindow(Window* window)
    {
        if (!window || !window->IsValid())
            return false;

        if (Contains(window))
            return false;

        m_Windows.push_back(window);

        return true;
    }

    bool WindowManager::RemoveWindow(Window* window)
    {
        if (!window)
            return false;

        auto it = std::find(
            m_Windows.begin(),
            m_Windows.end(),
            window
        );

        if (it == m_Windows.end())
            return false;

        m_Windows.erase(it);

        if (m_MainWindow == window)
            m_MainWindow = nullptr;

        return true;
    }

    // =============================================
    // Main Window
    // =============================================

    void WindowManager::SetMainWindow(Window* window)
    {
        if (window && Contains(window))
        {
            m_MainWindow = window;
        }
    }

    Window* WindowManager::GetMainWindow() const
    {
        return m_MainWindow;
    }

    // =============================================
    // Window Search
    // =============================================

    Window* WindowManager::FindWindow(HWND handle) const
    {
        if (!handle)
            return nullptr;

        for (Window* window : m_Windows)
        {
            if (window && window->GetHandle() == handle)
                return window;
        }

        return nullptr;
    }

    // =============================================
    // Window Control
    // =============================================

    void WindowManager::ShowAll()
    {
        for (Window* window : m_Windows)
        {
            if (window && window->IsValid())
                window->Show();
        }
    }

    void WindowManager::HideAll()
    {
        for (Window* window : m_Windows)
        {
            if (window && window->IsValid())
                window->Hide();
        }
    }

    void WindowManager::DestroyAll()
    {
        for (Window* window : m_Windows)
        {
            if (window && window->IsValid())
                window->Destroy();
        }

        m_Windows.clear();
        m_MainWindow = nullptr;
    }

    // =============================================
    // Information
    // =============================================

    size_t WindowManager::GetWindowCount() const
    {
        return m_Windows.size();
    }

    bool WindowManager::Contains(Window* window) const
    {
        return std::find(
            m_Windows.begin(),
            m_Windows.end(),
            window
        ) != m_Windows.end();
    }
}
