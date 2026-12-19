#include "Application.h"
#include "GuiDarkMode.h"
#include "GuiImmediate.h"

#include <cstdio>
#include <string>
#include <vector>

using namespace MixFrame;
using namespace MixFrame::Gui;
using namespace MixFrame::Gui::Im;

class ImmediateDemoApp : public Application
{
protected:
    void OnInitialize() override
    {
        Window* mainWin = GetMainWindow();
        if (!mainWin || !mainWin->IsValid())
            return;

        m_DarkMode.SetEnabled(true);
        m_DarkMode.AttachWindow(*mainWin);

        m_Im.Attach(*mainWin);
        m_Im.SetTheme(ImTheme::Dark());
    }

    void OnUpdate(float deltaTime) override
    {
        if (m_IsPlaying)
        {
            m_PlayTime += deltaTime * m_Speed;
            if (m_PlayTime >= m_Duration)
            {
                m_PlayTime = 0.0f;
            }
        }
    }

    void OnRender() override
    {
        if (!m_Im.Begin())
            return;

        m_Im.Header(L"MixFrame 即時モード UI (Immediate-Mode)");
        m_Im.TextMuted(L"子HWND不使用・ダブルバッファ描画により、チェックボックスやボタンの再描画遅延がゼロです。");
        m_Im.Spacing(6);

        if (m_Im.Checkbox(L"dark_mode", L"ダークモード", m_DarkEnabled))
        {
            m_DarkMode.SetEnabled(m_DarkEnabled);
            m_Im.SetTheme(m_DarkEnabled ? ImTheme::Dark() : ImTheme::Light());
        }
        m_Im.SameLine();
        m_Im.Checkbox(L"show_advanced", L"詳細設定を表示", m_ShowAdvanced);
        m_Im.Checkbox(L"loop_play", L"ループ再生", m_Loop);

        m_Im.Separator();

        // Playback controls
        if (m_Im.CollapsingHeader(L"sec_play", L"再生コントロール", true))
        {
            m_Im.Indent(8);
            if (m_Im.Button(L"btn_play", m_IsPlaying ? L"停止 (Stop)" : L"再生 (Play)", 120, 30))
            {
                m_IsPlaying = !m_IsPlaying;
                m_Status = m_IsPlaying ? L"再生中..." : L"停止";
            }
            m_Im.SameLine();
            if (m_Im.Button(L"btn_reset", L"先頭へ", 90, 30))
            {
                m_PlayTime = 0.0f;
                m_Status = L"先頭へ移動";
            }

            m_Im.SliderFloat(L"sld_time", L"再生位置 (秒)", m_PlayTime, 0.0f, m_Duration, L"%.2f");
            m_Im.SliderFloat(L"sld_speed", L"再生速度", m_Speed, 0.1f, 3.0f, L"%.2fx");

            wchar_t progBuf[64]{};
            swprintf_s(progBuf, L"%.0f%%  (%.2f / %.2f sec)", (m_PlayTime / m_Duration) * 100.0f, m_PlayTime, m_Duration);
            m_Im.ProgressBar(progBuf, m_PlayTime / m_Duration, 20);
            m_Im.Unindent(8);
        }

        m_Im.Spacing(6);

        // Style & widgets
        if (m_ShowAdvanced && m_Im.CollapsingHeader(L"sec_style", L"オブジェクト設定", true))
        {
            m_Im.Indent(8);
            m_Im.InputText(L"txt_title", L"タイトル", m_Title);

            const std::vector<std::wstring> easings = {
                L"Linear", L"EaseInOutCubic", L"EaseOutQuad", L"EaseOutBack", L"EaseOutBounce"
            };
            m_Im.ComboBox(L"cmb_easing", L"イージング", m_EasingIndex, easings);

            m_Im.TextMuted(L"合成モード:");
            m_Im.RadioButton(L"rb_norm", L"通常", m_BlendMode, 0);
            m_Im.SameLine();
            m_Im.RadioButton(L"rb_add", L"加算", m_BlendMode, 1);
            m_Im.SameLine();
            m_Im.RadioButton(L"rb_mul", L"乗算", m_BlendMode, 2);

            m_Im.ColorEdit3(L"col_main", L"カラー", m_R, m_G, m_B);
            m_Im.Unindent(8);
        }

        m_Im.Separator();
        m_Im.TextMuted(L"状態: " + m_Status + L"  |  FPS: " + std::to_wstring(static_cast<int>(GetTime().GetFPS())));

        m_Im.End();
    }

    void OnShutdown() override
    {
        m_Im.Detach();
    }

private:
    DarkModeManager m_DarkMode;
    ImContext m_Im;

    bool m_DarkEnabled = true;
    bool m_ShowAdvanced = true;
    bool m_Loop = true;
    bool m_IsPlaying = false;

    float m_PlayTime = 0.0f;
    float m_Duration = 10.0f;
    float m_Speed = 1.0f;

    int m_EasingIndex = 1;
    int m_BlendMode = 0;
    uint8_t m_R = 66, m_G = 150, m_B = 250;

    std::wstring m_Title = L"MixFrame Immediate UI";
    std::wstring m_Status = L"準備完了";
};

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    ImmediateDemoApp app;
    ApplicationDesc desc;
    desc.mainWindow.title = L"MixFrame - 即時モードUI デモ";
    desc.mainWindow.width = 560;
    desc.mainWindow.height = 680;
    desc.mainWindow.visible = true;
    desc.mainWindow.resizable = true;
    desc.runMode = RunMode::RealTime;
    desc.targetFps = 60;

    if (!app.Initialize(desc))
        return -1;

    const int result = app.Run();
    app.Shutdown();
    return result;
}