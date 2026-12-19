#include "Application.h"

#include <mmsystem.h>

#pragma comment(lib, "winmm.lib")

namespace MixFrame
{
    Application::Application()
    {
    }

    Application::~Application()
    {
        Shutdown();
    }

    void Application::AttachInputToWindow(Window* window)
    {
        if (!window)
            return;

        window->SetMessageCallback(
            [this](UINT msg, WPARAM wParam, LPARAM lParam)
            {
                m_Input.ProcessMessage(msg, wParam, lParam);
            }
        );
    }

    bool Application::Initialize(const ApplicationDesc& desc)
    {
        if (m_IsInitialized)
            return false;

        m_RunMode = desc.runMode;
        m_TargetFps = desc.targetFps;
        m_ExitCode = 0;
        m_ExitRequested = false;

        m_Time.SetMaxDeltaTime(desc.maxDeltaTime);
        m_Time.Reset();
        m_Input.ClearAll();

        if (desc.createMainWindow)
        {
            if (!m_MainWindow.Create(desc.mainWindow))
                return false;

            if (!m_WindowManager.AddWindow(&m_MainWindow))
            {
                m_MainWindow.Destroy();
                return false;
            }

            m_WindowManager.SetMainWindow(&m_MainWindow);
            AttachInputToWindow(&m_MainWindow);
            m_MainWindow.SetQuitOnDestroy(true);
        }

        m_IsInitialized = true;

        OnInitialize();

        return true;
    }

    void Application::StepFrame()
    {
        m_Time.Tick();
        const float dt = m_Time.GetDeltaTime();

        OnUpdate(dt);
        OnUpdate();
        OnRender();

        m_Input.BeginFrame();
    }

    int Application::Run()
    {
        if (!m_IsInitialized || m_IsRunning)
            return -1;

        m_IsRunning = true;
        m_Time.Reset();

        timeBeginPeriod(1);
        struct TimerPeriodGuard
        {
            ~TimerPeriodGuard() { timeEndPeriod(1); }
        } timerGuard;

        LARGE_INTEGER freq{};
        QueryPerformanceFrequency(&freq);

        MSG message{};

        if (m_RunMode == RunMode::RealTime)
        {
            while (!m_ExitRequested)
            {
                LARGE_INTEGER frameStart{};
                QueryPerformanceCounter(&frameStart);

                while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
                {
                    if (message.message == WM_QUIT)
                    {
                        m_ExitCode = static_cast<int>(message.wParam);
                        m_ExitRequested = true;
                        break;
                    }

                    TranslateMessage(&message);
                    DispatchMessageW(&message);
                }

                if (m_ExitRequested)
                    break;

                if (m_WindowManager.GetMainWindow() != nullptr &&
                    !m_WindowManager.GetMainWindow()->IsValid())
                {
                    m_ExitRequested = true;
                    break;
                }

                StepFrame();

                // Frame limiter: prevents 100% CPU usage
                if (m_TargetFps > 0 && freq.QuadPart > 0)
                {
                    const double target = 1.0 / static_cast<double>(m_TargetFps);
                    for (;;)
                    {
                        LARGE_INTEGER now{};
                        QueryPerformanceCounter(&now);
                        const double elapsed =
                            static_cast<double>(now.QuadPart - frameStart.QuadPart) /
                            static_cast<double>(freq.QuadPart);
                        const double remain = target - elapsed;
                        if (remain <= 0.0)
                            break;

                        if (remain > 0.002)
                            Sleep(static_cast<DWORD>((remain - 0.001) * 1000.0));
                        else
                            SwitchToThread();
                    }
                }
            }
        }
        else
        {
            while (!m_ExitRequested)
            {
                const BOOL result = GetMessageW(&message, nullptr, 0, 0);

                if (result == -1)
                {
                    m_IsRunning = false;
                    return -1;
                }

                if (result == 0)
                {
                    m_ExitCode = static_cast<int>(message.wParam);
                    break;
                }

                TranslateMessage(&message);
                DispatchMessageW(&message);

                StepFrame();
            }
        }

        m_IsRunning = false;
        return m_ExitCode;
    }

    void Application::RequestExit(int exitCode)
    {
        m_ExitCode = exitCode;
        m_ExitRequested = true;

        // Wake up GetMessage in EventDriven mode (also safe from other threads)
        Window* mainWin = m_WindowManager.GetMainWindow();
        if (mainWin != nullptr && mainWin->IsValid())
        {
            PostMessageW(mainWin->GetHandle(), WM_NULL, 0, 0);
        }
    }

    void Application::Shutdown()
    {
        if (!m_IsInitialized)
            return;

        OnShutdown();

        m_WindowManager.DestroyAll();

        // Drop the WM_QUIT posted by destroying the main window
        MSG quitMsg{};
        while (PeekMessageW(&quitMsg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE))
        {
        }

        m_Input.ClearAll();

        m_IsRunning = false;
        m_IsInitialized = false;
    }

    WindowManager& Application::GetWindowManager()
    {
        return m_WindowManager;
    }

    Window* Application::GetMainWindow() const
    {
        return m_WindowManager.GetMainWindow();
    }

    Input& Application::GetInput()
    {
        return m_Input;
    }

    const Input& Application::GetInput() const
    {
        return m_Input;
    }

    Time& Application::GetTime()
    {
        return m_Time;
    }

    const Time& Application::GetTime() const
    {
        return m_Time;
    }

    bool Application::IsInitialized() const
    {
        return m_IsInitialized;
    }

    bool Application::IsRunning() const
    {
        return m_IsRunning;
    }

    void Application::OnInitialize()
    {
    }

    void Application::OnUpdate(float deltaTime)
    {
        (void)deltaTime;
    }

    void Application::OnUpdate()
    {
    }

    void Application::OnRender()
    {
    }

    void Application::OnShutdown()
    {
    }
}