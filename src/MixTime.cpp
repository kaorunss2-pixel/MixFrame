#include "MixTime.h"

#include <algorithm>

namespace MixFrame
{
    Time::Time()
    {
        QueryPerformanceFrequency(&m_Frequency);
        Reset();
    }

    void Time::Reset()
    {
        QueryPerformanceCounter(&m_StartCounter);
        m_PreviousCounter = m_StartCounter;

        m_UnscaledDeltaTime = 0.0f;
        m_DeltaTime = 0.0f;
        m_ElapsedTime = 0.0;
        m_FrameCount = 0;

        m_FpsAccumulator = 0.0f;
        m_FpsFrames = 0;
        m_CurrentFps = 0.0f;
    }

    void Time::Tick()
    {
        LARGE_INTEGER currentCounter{};
        QueryPerformanceCounter(&currentCounter);

        if (m_Frequency.QuadPart > 0)
        {
            const double rawSeconds =
                static_cast<double>(currentCounter.QuadPart - m_PreviousCounter.QuadPart) /
                static_cast<double>(m_Frequency.QuadPart);

            m_UnscaledDeltaTime = static_cast<float>(
                (std::max)(0.0, rawSeconds)
                );
        }
        else
        {
            m_UnscaledDeltaTime = 0.0f;
        }

        m_PreviousCounter = currentCounter;

        const float clampedDelta = (std::min)(m_UnscaledDeltaTime, m_MaxDeltaTime);
        m_DeltaTime = clampedDelta * m_TimeScale;

        m_ElapsedTime += static_cast<double>(m_DeltaTime);
        ++m_FrameCount;

        m_FpsAccumulator += m_UnscaledDeltaTime;
        ++m_FpsFrames;

        if (m_FpsAccumulator >= 0.5f)
        {
            m_CurrentFps = static_cast<float>(m_FpsFrames) / m_FpsAccumulator;
            m_FpsAccumulator = 0.0f;
            m_FpsFrames = 0;
        }
    }

    void Time::SetMaxDeltaTime(float maxDeltaSeconds)
    {
        m_MaxDeltaTime = (std::max)(0.001f, maxDeltaSeconds);
    }

    float Time::GetMaxDeltaTime() const
    {
        return m_MaxDeltaTime;
    }

    float Time::GetDeltaTime() const
    {
        return m_DeltaTime;
    }

    float Time::GetUnscaledDeltaTime() const
    {
        return m_UnscaledDeltaTime;
    }

    double Time::GetElapsedTime() const
    {
        return m_ElapsedTime;
    }

    uint64_t Time::GetFrameCount() const
    {
        return m_FrameCount;
    }

    float Time::GetFPS() const
    {
        return m_CurrentFps;
    }

    void Time::SetTimeScale(float scale)
    {
        m_TimeScale = (std::max)(0.0f, scale);
    }

    float Time::GetTimeScale() const
    {
        return m_TimeScale;
    }
}