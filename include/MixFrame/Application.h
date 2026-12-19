#pragma once

#include "Export.h"
#include "Input.h"
#include "MixTime.h"
#include "Window.h"
#include "WindowManager.h"

#include <Windows.h>
#include <cstdint>

namespace MixFrame
{
    enum class RunMode : uint8_t
    {
        RealTime = 0,
        EventDriven = 1
    };

    struct ApplicationDesc
    {
        WindowDesc mainWindow;

        bool createMainWindow = true;
        RunMode runMode = RunMode::RealTime;
        float maxDeltaTime = 0.1f;
        uint32_t targetFps = 60; // RealTime mode frame limiter (0 = unlimited)
    };

    class MIXFRAME_API Application
    {
    public:
        Application();
        virtual ~Application();

        Application(const Application&) = delete;
        Application& operator=(const Application&) = delete;

        // Application Lifecycle
        bool Initialize(const ApplicationDesc& desc);
        int Run();
        void RequestExit(int exitCode = 0);
        void Shutdown();

        // Subsystems
        WindowManager& GetWindowManager();
        Window* GetMainWindow() const;
        Input& GetInput();
        const Input& GetInput() const;
        Time& GetTime();
        const Time& GetTime() const;

        // Application State
        bool IsInitialized() const;
        bool IsRunning() const;

    protected:
        virtual void OnInitialize();
        virtual void OnUpdate(float deltaTime);
        virtual void OnUpdate();
        virtual void OnRender();
        virtual void OnShutdown();

    private:
        void StepFrame();
        void AttachInputToWindow(Window* window);

    private:
        Window m_MainWindow;
        WindowManager m_WindowManager;
        Input m_Input;
        Time m_Time;

        RunMode m_RunMode = RunMode::RealTime;
        uint32_t m_TargetFps = 60;
        int m_ExitCode = 0;
        bool m_ExitRequested = false;

        bool m_IsInitialized = false;
        bool m_IsRunning = false;
    };
}