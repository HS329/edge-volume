# Edge Volume

[Download Windows x64 ZIP](downloads/EdgeVolume-v1.3.0-win-x64.zip?raw=true) · [日本語](#日本語)

Scroll the mouse wheel at any selected edge of a monitor to change the Windows master volume. Edge Volume is a small native Windows 10/11 x64 tray app. No installer, administrator privileges, external runtime, or network connection is required. The interface starts in English, regardless of your Windows language. To use Japanese, open Settings, select **日本語** in **Language / 言語**, then click **保存**. No restart is needed.

![Edge Volume settings window in English, showing the language selector, monitor edges, wheel controls and Windows startup checkbox](docs/settings.png)

## Get started

1. Extract the ZIP, keep `EdgeVolume.exe` in a permanent folder, then double-click it. Look for its icon in the notification area (possibly under the up arrow).
2. Move the pointer to a screen edge and scroll. By default, scrolling up lowers volume by **3 percentage points** and scrolling down raises it by 3. Ordinary scrolling away from a selected edge is unchanged.
3. Click the tray icon, right-click it and choose **Settings…**, or run the EXE again to open Settings. A second launch opens the existing instance, not another copy.
4. Make your choices and click **Save**. Changes apply immediately. **Cancel** or closing the window discards unsaved changes.

| Setting in the app | What it controls | Default |
| --- | --- | --- |
| Language / 言語 | Switch between English and 日本語. The dialog previews your selection. Save applies it to the entire app; Cancel leaves the current language unchanged. | English |
| Top / Bottom / Left / Right | Top / bottom / left / right edge of each monitor, including shared monitor borders. Turn all four off for ordinary scrolling everywhere. | All four |
| Edge width | Distance from a selected edge in **physical pixels**, independent of display scaling (1–64). | 5 px |
| Volume per notch | Volume change per complete wheel notch (1–100 percentage points). | 3 |
| Reverse direction | When checked, scrolling up lowers volume; uncheck for up = louder. | On |
| Start when I sign in to Windows | Start at Windows sign-in for the current account. | Off on a fresh copy; an existing shortcut to this EXE is recognized. |

**Startup:** Check the box and save to create a shortcut in your own Startup folder. Uncheck and save to remove this EXE's startup shortcut without quitting the running app. An existing shortcut to this exact EXE with no command-line arguments is reused even if renamed. Other apps' shortcuts are never removed. If Windows has separately disabled the entry under **Settings → Apps → Startup**, re-enable it there. If moving the EXE, turn startup off before moving and back on afterward.

**Volume and tray:** Changes affect the current default playback device, stay within 0–100%, and never unmute it automatically. The tray's context menu also lets you pause/resume (**Pause / Resume**), reconnect the wheel hook (**Reconnect wheel**), and quit (**Exit**). **Reset defaults** resets the wheel and edge controls in the dialog; it leaves the language and startup choices alone and requires **Save** to apply.

**Privacy and storage:** The app handles vertical wheel events at the selected edges and uses Windows Core Audio to change volume. It has no networking, telemetry, or input logging. Language and wheel preferences are stored per user under `HKCU\Software\EdgeVolume`; auto-start is managed via the current user's Startup folder (no service or scheduled task).

### Build, test and command line

Use Visual Studio 2022 or Build Tools with **Desktop development with C++**, x64 MSVC and a Windows SDK. Run `build.cmd` to create `build\EdgeVolume.exe`. From an interactive Windows session, run `test.cmd` for the settings dialog, persistence and startup shortcut tests. They use a temporary registry key and folder, not your actual settings or startup items.

- `EdgeVolume.exe --settings` opens Settings, starting the tray app if necessary.
- `EdgeVolume.exe --exit` exits the running instance.
- `EdgeVolume.exe --self-test` tests edge detection, volume calculations and the live hook route **without changing system volume**. Quit the running instance first.

## 日本語

[Windows x64 版をダウンロード](downloads/EdgeVolume-v1.3.0-win-x64.zip?raw=true)

モニターの端でマウスホイールを回して、Windows の音量を調整できる小さな常駐アプリです。Windows 10 / 11（x64）向け。インストーラー、管理者権限、追加のランタイム、ネット接続は不要です。

初回の表示言語は English です（旧版から更新した場合も同様）。設定画面の **Language / 言語** で **日本語** を選び、**保存** を押すと、設定画面・トレイメニューなどが日本語になります。再起動は不要です。

![日本語表示の設定画面](docs/settings-ja.png)

### 使い方

1. ZIP を展開し、`EdgeVolume.exe` を今後も使うフォルダーに置いて起動します。アイコンは通知領域に表示されます（隠れている場合は「∧」の中）。
2. 画面端でホイールを回します。初期設定は四辺の端から **5 px**、上に 1 目盛りで音量が **3 ポイント減少**、下で 3 ポイント増加。端以外では普段どおりスクロールできます。
3. 通知領域アイコンをクリック、または右クリック → **Settings… / 設定…** で設定を開きます。同じ EXE をもう一度起動しても設定が開き、二重起動しません。
4. 変更は **保存** ですぐに反映されます。**キャンセル** または閉じるボタンでは変更しません。

| 設定 | 内容 | 初期値 |
| --- | --- | --- |
| Language / 言語 | English / 日本語を選択。設定画面で試し、保存すると全体に反映されます。キャンセルすると元の言語のままです。 | English |
| 上 / 下 / 左 / 右 | 反応する辺を個別に選択。モニター同士の境界も判定します。すべて外すと通常のスクロールに戻ります。 | 四辺すべてオン |
| 端から反応する幅 | 画面端から 1～64 **物理ピクセル**。Windows の表示倍率には依存しません。 | 5 px |
| 1 目盛りの音量変化 | ホイール 1 目盛りにつき 1～100 ポイントずつ増減します。 | 3 |
| 方向を反転する | オンなら上回しで音量を下げ、オフなら上回しで上げます。 | オン |
| Windows サインイン時に自動起動する | 現在のユーザーがサインインしたとき、自動で常駐を開始します。 | 新規ではオフ、登録済みならその状態を表示 |

**自動起動：** チェックして保存すると、現在のユーザーのスタートアップフォルダーにショートカットを作成します。外して保存すると、この EXE の自動起動登録を解除します。起動中のアプリは終了しません。登録済みのリンクは、同じ EXE を引数なしで起動するものなら別名でも認識し、重複登録しません。ほかのアプリのリンクは削除しません。Windows 側で無効にしている場合は、Windows の「設定 → アプリ → スタートアップ」で有効にしてください。EXE を移動する場合は、移動前に自動起動をオフにし、移動後にオンにしてください。

**音量と常駐メニュー：** 既定の再生デバイスのマスター音量を 0～100% の範囲で変更し、ミュートは自動解除しません。通知領域の右クリックメニューでは **一時停止 / 再開**、**ホイールを再接続**、**終了** ができます。**初期値に戻す** は画面端とホイールの項目だけを戻し、言語と自動起動の選択は変更しません。反映には **保存** が必要です。

**プライバシー・保存先：** 有効な端での縦ホイール入力を処理し、Windows の Core Audio で音量を変えます。ネットワーク通信・利用状況の送信・入力の記録は行いません。言語とホイール設定はユーザー別に `HKCU\Software\EdgeVolume` に保存します。自動起動には現在のユーザーのスタートアップフォルダーだけを使用し、サービスやタスクの登録はしません。

### ビルド・テスト・コマンドライン

Visual Studio 2022 または Build Tools（「C++ によるデスクトップ開発」、x64 MSVC、Windows SDK）を用意し、`build.cmd` を実行してください。出力先は `build\EdgeVolume.exe` です。`test.cmd` は、設定画面・保存・スタートアップ登録を一時レジストリキーと一時フォルダーで確認し、実際の設定やスタートアップ項目には触れません。

- `EdgeVolume.exe --settings`：設定画面を開き、未起動なら常駐も開始します。
- `EdgeVolume.exe --exit`：起動中のアプリを終了します。
- `EdgeVolume.exe --self-test`：常駐アプリを終了してから実行します。画面端の検出・音量の計算・実際のフックを使ったイベント処理を検査しますが、実際の音量は変更しません。

