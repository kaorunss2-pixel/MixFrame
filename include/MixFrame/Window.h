#pragma once

#include "Export.h"

#include <Windows.h>
#include <cstdint>
#include <functional>
#include <string>

namespace MixFrame
{
    using MessageCallback = std::function<void(UINT, WPARAM, LPARAM)>;
    using CommandCallback = std::function<void(WPARAM, LPARAM)>;
    using NotifyCallback = std::function<LRESULT(WPARAM, LPARAM)>;

    struct WindowDesc
    {
        std::wstring title = L"MixFrame Window";

        int32_t x = CW_USEDEFAULT;
        int32_t y = CW_USEDEFAULT;

        int32_t width = 1280;
        int32_t height = 720;

        DWORD style = WS_OVERLAPPEDWINDOW;
        DWORD exStyle = 0;

        HWND parent = nullptr;

        bool visible = true;
        bool resizable = true;
    };

    class MIXFRAME_API Window
    {
    public:

        Window();
        virtual ~Window();

        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        bool Create(const WindowDesc& desc);
        void Destroy();

        void Show();
        void Hide();

        void SetTitle(const std::wstring& title);

        void SetPosition(int32_t x, int32_t y);
        void SetSize(int32_t width, int32_t height);

        void Minimize();
        void Maximize();
        void Restore();

        void SetMessageCallback(MessageCallback callback);
        void SetCommandCallback(CommandCallback callback);
        void SetNotifyCallback(NotifyCallback callback);

        // When true, destroying this window posts WM_QUIT (used for the main window)
        void SetQuitOnDestroy(bool quit);

        bool IsValid() const;
        bool IsVisible() const;

        HWND GetHandle() const;

        int32_t GetWidth() const;
        int32_t GetHeight() const;

        virtual void OnResize(
            int32_t width,
            int32_t height
        );

        virtual void OnClose();

    private:

        static LRESULT CALLBACK WindowProc(
            HWND hwnd,
            UINT message,
            WPARAM wParam,
            LPARAM lParam
        );

        LRESULT HandleMessage(
            UINT message,
            WPARAM wParam,
            LPARAM lParam
        );

        static bool RegisterWindowClass();

    private:

        HWND m_Handle = nullptr;

        int32_t m_Width = 0;
        int32_t m_Height = 0;

        bool m_IsCreated = false;
        bool m_QuitOnDestroy = false;

        MessageCallback m_MessageCallback{};
        CommandCallback m_CommandCallback{};
        NotifyCallback m_NotifyCallback{};
    };
}