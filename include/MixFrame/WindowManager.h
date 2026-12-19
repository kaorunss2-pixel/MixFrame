
#pragma once

#include "Export.h"
#include "Window.h"

#include <vector>
#include <cstddef>

namespace MixFrame
{
    class MIXFRAME_API WindowManager
    {
    public:

        WindowManager();
        ~WindowManager();

        WindowManager(const WindowManager&) = delete;
        WindowManager& operator=(const WindowManager&) = delete;

        // Window Registration
        bool AddWindow(Window* window);
        bool RemoveWindow(Window* window);

        // Main Window
        void SetMainWindow(Window* window);
        Window* GetMainWindow() const;

        // Window Search
        Window* FindWindow(HWND handle) const;

        // Window Control
        void ShowAll();
        void HideAll();
        void DestroyAll();

        // Information
        size_t GetWindowCount() const;
        bool Contains(Window* window) const;

    private:

        std::vector<Window*> m_Windows;

        Window* m_MainWindow = nullptr;
    };
}
