#pragma once

#include "Export.h"

#include <Windows.h>
#include <array>
#include <cstdint>
#include <vector>

namespace MixFrame
{
    enum class MouseButton : uint8_t
    {
        Left = 0,
        Right = 1,
        Middle = 2,
        X1 = 3,
        X2 = 4,
        Count = 5
    };

    class MIXFRAME_API Input
    {
    public:
        static constexpr size_t KeyCount = 256;

        Input();
        ~Input() = default;

        void BeginFrame();
        void ClearAll();

        // Win32 message hook
        void ProcessMessage(UINT message, WPARAM wParam, LPARAM lParam);

        // Keyboard queries (virtual-key code: VK_*)
        bool IsKeyDown(int vkCode) const;
        bool IsKeyPressed(int vkCode) const;
        bool IsKeyReleased(int vkCode) const;

        // Mouse button queries
        bool IsMouseButtonDown(MouseButton button) const;
        bool IsMouseButtonPressed(MouseButton button) const;
        bool IsMouseButtonReleased(MouseButton button) const;

        // Mouse position & delta (client coordinates)
        int32_t GetMouseX() const;
        int32_t GetMouseY() const;
        int32_t GetMouseDeltaX() const;
        int32_t GetMouseDeltaY() const;
        float GetMouseWheelDelta() const;
        const std::vector<wchar_t>& GetTypedChars() const;

    private:
        void SetKeyState(size_t index, bool down);
        void SetMouseButtonState(MouseButton button, bool down);
        void UpdateMousePosition(int32_t x, int32_t y);

    private:
        std::array<bool, KeyCount> m_CurrentKeys{};
        std::array<bool, KeyCount> m_PreviousKeys{};

        static constexpr size_t MouseButtonCount = static_cast<size_t>(MouseButton::Count);
        std::array<bool, MouseButtonCount> m_CurrentMouseButtons{};
        std::array<bool, MouseButtonCount> m_PreviousMouseButtons{};

        int32_t m_MouseX = 0;
        int32_t m_MouseY = 0;
        int32_t m_PrevMouseX = 0;
        int32_t m_PrevMouseY = 0;
        bool m_HasMousePosition = false;

        float m_WheelDelta = 0.0f;
        std::array<bool, KeyCount> m_PressedKeysThisFrame{};
        std::array<bool, KeyCount> m_ReleasedKeysThisFrame{};
        std::array<bool, MouseButtonCount> m_PressedMouseThisFrame{};
        std::array<bool, MouseButtonCount> m_ReleasedMouseThisFrame{};
        std::vector<wchar_t> m_TypedChars{};
    };
}