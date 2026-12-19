#pragma once

#include "Export.h"

#include <Windows.h>
#include <cstdint>

namespace MixFrame
{
    class MIXFRAME_API Time
    {
    public:
        Time();
        ~Time() = default;

        void Reset();
        void Tick();

        void SetMaxDeltaTime(float maxDeltaSeconds);
        float GetMaxDeltaTime() const;

        float GetDeltaTime() const;
        float GetUnscaledDeltaTime() const;
        double GetElapsedTime() const;
        uint64_t GetFrameCount() const;
        float GetFPS() const;

        void SetTimeScale(float scale);
        float GetTimeScale() const;

    private:
        LARGE_INTEGER m_Frequency{};
        LARGE_INTEGER m_StartCounter{};
        LARGE_INTEGER m_PreviousCounter{};

        float m_UnscaledDeltaTime = 0.0f;
        float m_DeltaTime = 0.0f;
        float m_MaxDeltaTime = 0.1f;
        float m_TimeScale = 1.0f;

        double m_ElapsedTime = 0.0;
        uint64_t m_FrameCount = 0;

        float m_FpsAccumulator = 0.0f;
        uint32_t m_FpsFrames = 0;
        float m_CurrentFps = 0.0f;
    };
}