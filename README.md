# MISSILE CIRCUS — BEYOND THE SKY

[English](README.en.md)

![煙の回廊を抜ける機体](Docs/Images/hero.png)

数百本の光と煙の軌跡が、雲海の上で編まれ、ほどけ、最後に∞の形へ昇華する180秒のリアルタイム映像作品です。
上映中のどの瞬間でも止めて、自由に見て回れます。

- **すべてコードから生成**: 機体、材質、雲、煙、爆発、海、音楽、効果音、画面のアイコンまで。外部のモデル、画像、音源は使っていません。
- **どの時刻へも即座に移動**: 逆再生、0.03倍速、1フレーム送りに対応。同じ時刻は必ず同じ絵になります。
- **2つの画風**: 実写調とセル画調を、いつでも切り替えられます。

> 架空の世界を描いた映像作品です。実在の兵器、機体、誘導方式を再現するものではありません。

## 遊び方

1. [Releases](https://github.com/kumi0708/ue5-missile-circus/releases) から `MissileCircus-v1.0.0-Win64.zip` をダウンロードして展開します。
2. `MissileCircus.exe` を起動し、「上映する」を押します。

コード署名をしていないため、初回にWindows SmartScreenの警告が出ることがあります。ZIPのSHA256はReleaseページに載せています。

**動作環境**: Windows 10/11 64bit、Direct3D 12（Shader Model 6）対応GPU、メモリ8 GB以上。
<!-- PERF -->

### 主な操作

| 操作 | 内容 |
|---|---|
| Space | 再生 / 一時停止 |
| ← / → | 1フレーム移動（Shiftで1秒、Ctrlで5秒） |
| PageUp / PageDown | 前 / 次の章 |
| , / . | 再生速度 |
| ドラッグ、W A S D Q E | 自由カメラに切り替えて見回す、移動する |
| 1–6 | 演出、自由、追尾、周回、軌跡、俯瞰カメラ |
| R | 演出カメラに戻る |
| C / F / P | 画風、フォトモード、撮影 |
| H | 画面の表示 / 非表示（左上のFPSは残ります） |
| F1 | 設定と操作一覧 |

ゲームパッドにも対応しています。

## 画面

| | |
|---|---|
| ![交錯](Docs/Images/swarm.png) 2章 交錯 | ![舞う軌跡](Docs/Images/counterpoint.png) 4章 舞う軌跡 |
| ![上昇](Docs/Images/ascension.png) 5章 上昇 | ![軌跡の芸術](Docs/Images/infinity.png) 6章 軌跡の芸術 |
| ![セル画調](Docs/Images/cel.png) セル画調 | ![Studio](Docs/Images/ui_studio.png) Studioモード |

## 自分でビルドする

Unreal Engine 5.9とVisual Studio 2022が必要です。詳しくは [ビルド手順](Docs/BUILD.md) を参照してください。

```powershell
powershell -ExecutionPolicy Bypass -File Scripts\setup.ps1
powershell -ExecutionPolicy Bypass -File Scripts\package.ps1
```

## 文書

- [技術解説](Docs/TECHNIQUES.md): 煙、雲、光、機体、音の作り方
- [構造](Docs/ARCHITECTURE.md): モジュールと1フレームの流れ
- [絵コンテ](Docs/STORYBOARD.md): 180秒の構成
- [品質改善の記録](Docs/QUALITY_REVIEW.md): 改善前後の画像と採点
- [実装状況](Docs/IMPLEMENTATION_STATUS.md): 完了したこと、していないこと
- [関連作品との比較](Docs/COMPARISON.md)

ライセンスは未設定です。再利用を希望する場合はIssueで連絡してください。
