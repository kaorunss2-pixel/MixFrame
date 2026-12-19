#include "Input.h"

#include <windowsx.h>

namespace MixFrame
{
    Input::Input()
    {
        ClearAll();
    }

    void Input::BeginFrame()
    {
        m_PreviousKeys = m_CurrentKeys;
        m_PreviousMouseButtons = m_CurrentMouseButtons;

        m_PrevMouseX = m_MouseX;
        m_PrevMouseY = m_MouseY;
        m_WheelDelta = 0.0f;
        m_PressedKeysThisFrame.fill(false);
        m_ReleasedKeysThisFrame.fill(false);
        m_PressedMouseThisFrame.fill(false);
        m_ReleasedMouseThisFrame.fill(false);
        m_TypedChars.clear();
    }

    void Input::ClearAll()
    {
        m_CurrentKeys.fill(false);
        m_PreviousKeys.fill(false);

        m_CurrentMouseButtons.fill(false);
        m_PreviousMouseButtons.fill(false);

        m_MouseX = 0;
        m_MouseY = 0;
        m_PrevMouseX = 0;
        m_PrevMouseY = 0;
        m_HasMousePosition = false;
        m_WheelDelta = 0.0f;
        m_PressedKeysThisFrame.fill(false);
        m_ReleasedKeysThisFrame.fill(false);
        m_PressedMouseThisFrame.fill(false);
        m_ReleasedMouseThisFrame.fill(false);
        m_TypedChars.clear();
    }

    void Input::SetKeyState(size_t index, bool down)
    {
        if (index < KeyCount)
        {
            if (down && !m_CurrentKeys[index]) m_PressedKeysThisFrame[index] = true;
            if (!down && m_CurrentKeys[index]) m_ReleasedKeysThisFrame[index] = true;
            m_CurrentKeys[index] = down;
        }
    }

    void Input::SetMouseButtonState(MouseButton button, bool down)
    {
        const size_t index = static_cast<size_t>(button);
        if (index < MouseButtonCount)
        {
            if (down && !m_CurrentMouseButtons[index]) m_PressedMouseThisFrame[index] = true;
            if (!down && m_CurrentMouseButtons[index]) m_ReleasedMouseThisFrame[index] = true;
            m_CurrentMouseButtons[index] = down;
        }
    }

    void Input::UpdateMousePosition(int32_t x, int32_t y)
    {
        m_MouseX = x;
        m_MouseY = y;

        if (!m_HasMousePosition)
        {
            m_PrevMouseX = x;
            m_PrevMouseY = y;
            m_HasMousePosition = true;
        }
    }

    void Input::ProcessMessage(UINT message, WPARAM wParam, LPARAM lParam)
    {
        switch (message)
        {
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
        {
            if (wParam < KeyCount)
            {
                SetKeyState(static_cast<size_t>(wParam), true);
            }
            break;
        }

        case WM_KEYUP:
        case WM_SYSKEYUP:
        {
            if (wParam < KeyCount)
            {
                SetKeyState(static_cast<size_t>(wParam), false);
            }
            break;
        }

        case WM_KILLFOCUS:
        {
            m_CurrentKeys.fill(false);
            m_PreviousKeys.fill(false);
            m_CurrentMouseButtons.fill(false);
            m_PreviousMouseButtons.fill(false);
            m_PressedKeysThisFrame.fill(false);
            m_ReleasedKeysThisFrame.fill(false);
            m_PressedMouseThisFrame.fill(false);
            m_ReleasedMouseThisFrame.fill(false);
            break;
        }

        case WM_CHAR:
        {
            const wchar_t ch = static_cast<wchar_t>(wParam);
            if (ch >= 0x20 && ch != 0x7F)
            {
                m_TypedChars.push_back(ch);
            }
            break;
        }

        case WM_MOUSEMOVE:
        {
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            break;
        }

        case WM_LBUTTONDOWN:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Left, true);
            break;

        case WM_LBUTTONUP:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Left, false);
            break;

        case WM_RBUTTONDOWN:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Right, true);
            break;

        case WM_RBUTTONUP:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Right, false);
            break;

        case WM_MBUTTONDOWN:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Middle, true);
            break;

        case WM_MBUTTONUP:
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            SetMouseButtonState(MouseButton::Middle, false);
            break;

        case WM_XBUTTONDOWN:
        {
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            const uint16_t button = GET_XBUTTON_WPARAM(wParam);
            if (button == XBUTTON1)
                SetMouseButtonState(MouseButton::X1, true);
            else if (button == XBUTTON2)
                SetMouseButtonState(MouseButton::X2, true);
            break;
        }

        case WM_XBUTTONUP:
        {
            UpdateMousePosition(GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            const uint16_t button = GET_XBUTTON_WPARAM(wParam);
            if (button == XBUTTON1)
                SetMouseButtonState(MouseButton::X1, false);
            else if (button == XBUTTON2)
                SetMouseButtonState(MouseButton::X2, false);
            break;
        }

        case WM_MOUSEWHEEL:
        {
            const float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) /
                static_cast<float>(WHEEL_DELTA);
            m_WheelDelta += delta;
            break;
        }

        default:
            break;
        }
    }

    bool Input::IsKeyDown(int vkCode) const
    {
        if (vkCode < 0 || static_cast<size_t>(vkCode) >= KeyCount)
            return false;

        return m_CurrentKeys[static_cast<size_t>(vkCode)];
    }

    bool Input::IsKeyPressed(int vkCode) const
    {
        if (vkCode < 0 || static_cast<size_t>(vkCode) >= KeyCount)
            return false;

        const size_t idx = static_cast<size_t>(vkCode);
        return m_PressedKeysThisFrame[idx] || (m_CurrentKeys[idx] && !m_PreviousKeys[idx]);
    }

    bool Input::IsKeyReleased(int vkCode) const
    {
        if (vkCode < 0 || static_cast<size_t>(vkCode) >= KeyCount)
            return false;

        const size_t idx = static_cast<size_t>(vkCode);
        return m_ReleasedKeysThisFrame[idx] || (!m_CurrentKeys[idx] && m_PreviousKeys[idx]);
    }

    bool Input::IsMouseButtonDown(MouseButton button) const
    {
        const size_t idx = static_cast<size_t>(button);
        if (idx >= MouseButtonCount)
            return false;

        return m_CurrentMouseButtons[idx];
    }

    bool Input::IsMouseButtonPressed(MouseButton button) const
    {
        const size_t idx = static_cast<size_t>(button);
        if (idx >= MouseButtonCount)
            return false;

        return m_PressedMouseThisFrame[idx] || (m_CurrentMouseButtons[idx] && !m_PreviousMouseButtons[idx]);
    }

    bool Input::IsMouseButtonReleased(MouseButton button) const
    {
        const size_t idx = static_cast<size_t>(button);
        if (idx >= MouseButtonCount)
            return false;

        return m_ReleasedMouseThisFrame[idx] || (!m_CurrentMouseButtons[idx] && m_PreviousMouseButtons[idx]);
    }

    int32_t Input::GetMouseX() const
    {
        return m_MouseX;
    }

    int32_t Input::GetMouseY() const
    {
        return m_MouseY;
    }

    int32_t Input::GetMouseDeltaX() const
    {
        return m_MouseX - m_PrevMouseX;
    }

    int32_t Input::GetMouseDeltaY() const
    {
        return m_MouseY - m_PrevMouseY;
    }

    float Input::GetMouseWheelDelta() const
    {
        return m_WheelDelta;
    }

    const std::vector<wchar_t>& Input::GetTypedChars() const
    {
        return m_TypedChars;
    }
}