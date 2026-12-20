# Edge Volume

[Windows x64 ZIPをダウンロード / Download Windows x64 ZIP](downloads/EdgeVolume-v1.1.0-win-x64.zip?raw=true)

Windows の画面端でホイールを回して、既定の再生デバイスの音量を調整する小さな常駐アプリです。Windows 10 / 11（x64）向け。インストーラー、管理者権限、追加のランタイムは必要ありません。

## 使い方

1. `EdgeVolume.exe` を起動します。通知領域にアイコンが表示されます。
2. モニターの端で上下にホイールを回します。初期値は四辺・幅 5 px・1 目盛り 3 ポイントで、上回しで下げ、下回しで上げます。音量は 0～100% の範囲に収まり、ミュート状態は変更しません。
3. 通知領域のアイコンをクリック（または右クリック → **設定…**）すると、設定画面が開きます。起動中に同じ EXE をもう一度開いても設定画面が出ます。二重には起動しません。
4. 上下左右の有効な辺、反応幅（1～64 **物理ピクセル**）、1 目盛りの音量変化（1～100 ポイント）、スクロール方向を変更し、**保存** します。四辺すべてをオフにすると通常のスクロールになります。複数モニターの境界でも、それぞれのモニターの端として判定します。

設定はユーザー別に `HKCU\Software\EdgeVolume` に保存され、再起動は不要です。**キャンセル** や閉じるボタンでは変更しません。**初期値に戻す** の後も保存が必要です。

### ログオン時に起動（任意）

`Win + R` → `shell:startup` で開くフォルダーに EXE の**ショートカット**を置いてください。既定ではアプリ自身がスタートアップを変更することはありません。終了は通知領域アイコンの右クリック → **終了**。

### コマンドライン

- `EdgeVolume.exe --settings`: 設定を開く。未起動なら常駐も開始します。
- `EdgeVolume.exe --exit`: 起動中のアプリを終了します。
- `EdgeVolume.exe --self-test`: ほかのインスタンスが起動していない状態で実行してください。画面端・音量計算・フックからのイベント処理を検査します。実際の音量は変更しません。

## ビルド

Visual Studio 2022 または Build Tools（「C++ によるデスクトップ開発」、x64 MSVC と Windows SDK）を用意して、`build.cmd` を実行します。出力は `build\EdgeVolume.exe` です。

## 動作の仕組み

Windows のマウスホイールイベントのうち有効な画面端のものだけを受け取り、Core Audio API で既定の出力先のマスター音量を変えます。その他のマウス操作は通過させます。ネットワーク通信、入力ログ、クラウド連携はありません。

## English quick start

Edge Volume is a small native Windows 10/11 x64 tray utility. Run `EdgeVolume.exe` and scroll at a monitor edge to change the default playback device's master volume. No installer or administrator privileges are needed. The settings UI is in Japanese.

Click the tray icon, choose **設定…** from its context menu, or launch the executable a second time to open Settings.

| Setting | Meaning | Default |
| --- | --- | --- |
| 上・下・左・右 | Enable top, bottom, left, and right monitor edges independently | All four |
| 端から反応する幅 | Width of the active area in physical pixels (1–64) | 5 px |
| 1 目盛りの音量変化 | Volume change per wheel notch (1–100 percentage points) | 3 |
| 方向を反転する | Scroll up to lower volume | On |

**保存** saves immediately; **キャンセル** discards changes. Settings persist for the current Windows user. **初期値に戻す** restores defaults in the dialog; click Save to apply. To quit, right-click the tray icon and choose **終了**.

Build with Visual Studio C++ Build Tools and a Windows SDK: run `build.cmd`; the resulting binary is `build\EdgeVolume.exe`. Run `test.cmd` from an interactive Windows session to test UI controls, persistence, cancellation and validation in an isolated registry key. To test the live hook and audio-query path without changing volume, quit the resident instance and run `EdgeVolume.exe --self-test`.

## 設定画面 / Settings

![Edge Volume settings](docs/settings.png)
