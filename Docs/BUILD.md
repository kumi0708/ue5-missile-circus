# ビルド手順

## 必要なもの

| 項目 | 確認済みの版 |
|---|---|
| Unreal Engine | 5.9.0（Epic Games Launcher版） |
| Visual Studio | 2022、MSVC 14.44、Windows SDK 10.0.26100 |
| GPU | Direct3D 12 / Shader Model 6対応（確認機: GeForce RTX 2060） |
| 空き容量 | 30 GB以上 |
| メモリ | 16 GB以上。ビルド中は他の重いアプリを閉じることを推奨 |

外部素材や追加プラグインは不要です。Unreal Editorの画面を開く必要もありません。

## 最短手順

```powershell
powershell -ExecutionPolicy Bypass -File Scripts\setup.ps1
powershell -ExecutionPolicy Bypass -File Scripts\package.ps1 -Configuration Shipping
powershell -ExecutionPolicy Bypass -File Scripts\run.ps1
```

`setup.ps1` は環境確認、エディター用モジュールのビルド、全アセットの生成と検証を順に行います。何もインストールしません。
初回はエンジン側のシェーダーをコンパイルするため、数十分かかることがあります。

## スクリプト一覧

すべて `-ProjectRoot`、`-UERoot`、`-ReportDir`、`-TimeoutSec` を受け取ります。エンジンの場所はレジストリから探し、`UE_ROOT` 環境変数でも指定できます。

| スクリプト | 役割 |
|---|---|
| `doctor.ps1` | 環境を確認する。変更はしない |
| `build.ps1 -Target Editor\|Game -Configuration ...` | UnrealBuildToolでビルド。`-Jobs` で並列数を調整 |
| `generate.ps1` | メッシュ、材質、マップをコードから生成し検証する |
| `run.ps1` | アプリを起動する。`-Editor` で未パッケージの状態を起動 |
| `screenshot.ps1 -Names d_*` | `capture-plan.json` の構図を実GPUで描画してPNG保存 |
| `benchmark.ps1 -Quality high` | 30秒のウォームアップ後、180秒を計測してJSONとCSVを保存 |
| `test.ps1` | C++自動テストと、アプリ内の自己診断 |
| `package.ps1 -Zip` | 配布用アプリとZIP、SHA256を作る |

## 起動引数

| 引数 | 内容 |
|---|---|
| `-DemoChapter=1..7` / `-DemoTime=秒` | 開始位置 |
| `-DemoCamera=director\|free\|follow\|orbit\|trail\|overview` | カメラ |
| `-DemoStyle=cinematic\|cel` | 画風 |
| `-DemoQuality=low\|medium\|high\|ultra` | 品質 |
| `-DemoUI=film\|explore\|studio\|hidden` | 画面構成 |
| `-DemoPaused` / `-DemoPlay` | 停止状態 / 再生状態で開始 |
| `-DemoCapture=ファイル` / `-DemoCapturePlan=ファイル` | 撮影 |
| `-DemoBenchmark=ファイル -DemoWarmup=30 -DemoDuration=180` | 計測 |
| `-DemoSelfTest` | 自己診断 |
| `-DemoAutoExit` | 作業が終わったら終了し、結果を終了コードで返す |
