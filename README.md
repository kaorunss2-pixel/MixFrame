# MixFrame SDK (Immediate-Mode UI + Bug Fixes)

Win32 / C++ 向けの軽量 GUI フレームワーク **MixFrame** のバグ修正版＋即時モード UI（`MixFrame::Gui::Im`）同梱パッケージです。

## フォルダ構成

```text
MixFrame_SDK_v2/
├─ include/MixFrame/   # ヘッダファイル (.h)
├─ src/                # ソースファイル (.cpp)
├─ samples/Nowtl.cpp   # 即時モード UI デモ
├─ CMakeLists.txt      # CMake ビルド定義（Visual Studio 対応）
├─ CHANGES.md          # 修正履歴・追加機能一覧
└─ README.md           # このファイル
```

## 導入方法 1: Visual Studio プロジェクトに直接追加

1. `include/MixFrame/*.h` と `src/*.cpp` をプロジェクトフォルダへコピーします。
2. ソリューションエクスプローラーでプロジェクトを右クリック → **追加 → 既存の項目** から、`src/` の全 `.cpp`（**特に `GuiImmediate.cpp`**）を追加します。
3. リンクされる Win32 ライブラリは `#pragma comment(lib, ...)` で自動指定されます（`comctl32.lib`, `dwmapi.lib`, `uxtheme.lib`, `gdi32.lib`, `winmm.lib`）。
4. ビルド（`Ctrl+Shift+B`）します。日本語を含む `.cpp` はすべて UTF-8（BOM 付き）＋ CRLF で保存済みのため、`C4819` / `C2001` は発生しません。

## 導入方法 2: CMake でソリューション生成

```powershell
cmake -B build
cmake --build build --config Release
```

`build/MixFrameDemo.exe`（Release 時は `build/Release/MixFrameDemo.exe`）が生成されます。

## 即時モード UI の最小サンプル

```cpp
#include "Application.h"
#include "GuiImmediate.h"

using namespace MixFrame;
using namespace MixFrame::Gui::Im;

class MyApp : public Application
{
protected:
    void OnInitialize() override
    {
        m_Im.Attach(*GetMainWindow());
        m_Im.SetTheme(ImTheme::Dark());
    }

    void OnRender() override
    {
        if (!m_Im.Begin()) return;
        m_Im.Header(L"Hello Immediate-Mode UI");
        m_Im.Checkbox(L"opt", L"有効にする", m_Enabled);
        if (m_Im.Button(L"btn", L"クリック")) { /* click */ }
        m_Im.End();
    }

    void OnShutdown() override { m_Im.Detach(); }

private:
    ImContext m_Im;
    bool m_Enabled = true;
};
```
