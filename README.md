# MISSILE CIRCUS — BEYOND THE SKY

**日本語** | [English](README.en.md)

![煙の中を抜ける主役機。追尾カメラ、上映時刻0:42](Docs/Images/hero.jpg)

数百本の光と煙の軌跡が、雲海の上で編まれ、ほどけ、最後に∞の形へ変わる180秒のリアルタイム映像作品です。Unreal Engine 5.9で動きます。
どの瞬間でも止めて、その中を自由に見て回れます。

- **すべてコードから生成**: 機体、材質、雲、煙、爆発、海、音楽、効果音、画面のアイコンまで。外部のモデル、画像、音源は使っていません。
- **どの時刻へもすぐ移動**: 逆再生、0.03倍速、1フレーム送りができます。同じ時刻は、必ず同じ振付になります。
- **2つの画風**: 実写調とセル画調を、上映中に切り替えられます。

> 架空の世界を描いた映像作品です。実在の兵器、機体、誘導方式を再現するものではありません。

## 遊び方

1. [Releases](https://github.com/kumi0708/ue5-missile-circus/releases) から `MissileCircus-v1.0.1-Win64.zip` をダウンロードして展開します。
2. `MissileCircus.exe` を起動し、「上映する」を押します。

初回だけ、描画の準備に時間がかかります。確認環境では、待ち画面が2秒で出て、約20秒で映像が始まりました。2回目からは短くなります。
コード署名をしていないため、初回にWindows SmartScreenの警告が出ることがあります。ZIPのSHA256は、Releaseのページに載せています。

**必要な環境**: Windows 10/11 64bit、Direct3D 12（Shader Model 6）に対応したGPU。
**確認した環境**: Windows 11、GeForce RTX 2060 6 GB（ノート用）、Core i7-9750H、メモリ16 GB。ほかのPCでは確認していません。

### 実測の性能

配布版と同じShippingビルドを、上の確認環境で180秒計測した値です。垂直同期とフレーム制限は外しています。

| 画質 | 解像度 | 平均FPS | 1% low |
|---|---|---:|---:|
| 低 | 1920×1080 | 173.7 | 123.5 |
| 中 | 1920×1080 | 125.1 | 79.4 |
| 高（初期設定） | 1920×1080 | 93.0–96.3（3回） | 40.7–45.0 |
| 高 | 2560×1440 | 59.1 | 27.3 |
| 最高 | 1920×1080 | 47.1 | 16.0 |

![章ごとのフレーム時間](Docs/Images/performance.svg)

煙がもっとも濃い0:20–0:50で遅くなり、60 FPSを下回る場面があります。「中」なら99%のフレームが11.4ミリ秒以内に収まります。
条件と元データは [比較と計測](Docs/COMPARISON.md) にあります。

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

ゲームパッドでも操作できます（実機のパッドでは未確認です）。

## 180秒の構成

![7つの章](Docs/Images/chapters.jpg)

| 時間 | 章 | 見どころ |
|---|---|---|
| 0:00–0:20 | 雲海の静寂 | 朝の雲海と機体の質感 |
| 0:20–0:50 | 交錯 | 拍ごとに増える軌跡。最後は煙の中心へ |
| 0:50–1:20 | 煙の回廊 | 逆光の橙。66秒前後で時間が遅くなる |
| 1:20–1:50 | 舞う軌跡 | 編み目と噴水のように開く煙 |
| 1:50–2:30 | 上昇 | 高度4 kmから25 kmへ。空が藍色に変わる |
| 2:30–2:55 | 軌跡の芸術 | 光の彫刻が渦、輪、花、∞へ変わる |
| 2:55–3:00 | 静けさ | 残光の中を機体が離れていく |

## 2つの画風

![同じ時刻、同じ視点の実写調とセル画調](Docs/Images/cel.jpg)

セル画調は色を減らすフィルターではなく、専用の描き方です。

## 止めて、見て回る

![追尾、周回、軌跡、煙の中](Docs/Images/viewpoints.jpg)

| 画面 | 用途 |
|---|---|
| Film | 上映。タイムラインと再生操作だけを表示します |
| Explore | 被写体の一覧、カメラ、ブックマーク |
| Studio | レイヤーの切り替え、描画の内訳、フレーム時間のグラフ |

![タイトル画面](Docs/Images/ui_title.jpg)

![Filmモード](Docs/Images/ui_film.jpg)
![Exploreモード](Docs/Images/ui_explore.jpg)
![Studioモード](Docs/Images/ui_studio.jpg)

左上には、実際のフレーム間隔から求めたFPSとビルド情報が常に出ます。「情報」を押すと、ビルド、実行環境、構造、内容の詳細が見られます。

![設定、情報、フォトモード](Docs/Images/ui_panels.jpg)

## 技術の要点

詳しくは [技術解説](Docs/TECHNIQUES.md) にまとめています。

**時刻の関数** すべての位置と明るさを、上映時刻だけから計算します。前のフレームを必要としないので、逆再生も移動も、待ち時間なしで正確です。

**煙** 品質「高」では、全編約163万個の煙粒を1本の配列に持ち、その時刻に生きている範囲だけをGPUで選別、整列して描きます。粒は軌跡に沿ったカプセルで、互いにつながって見えます。煙は煙に影を落とします。

![最初のビルドと現在の比較](Docs/Images/review_smoke.jpg)

**雲** 高度1.1–4.2 kmの層をレイマーチします。煙とは奥行きの順に混ざります。

![雲の密度、上、下、煙との重なり](Docs/Images/clouds.jpg)

**機体** C++がロフトと翼からメッシュを作り、シェーダーが分割線、リベット、塗装を座標から描きます。

![ワイヤーフレーム、法線、基本色、完成](Docs/Images/craft_build.jpg)

**彫刻** 900本の閉曲線が、4つの式の間を変化します。

![∞の彫刻](Docs/Images/infinity.jpg)

## 自分でビルドする

Unreal Engine 5.9とVisual Studio 2022が必要です。エディターの画面を開く必要はありません。

```powershell
powershell -ExecutionPolicy Bypass -File Scripts\setup.ps1
powershell -ExecutionPolicy Bypass -File Scripts\package.ps1 -Zip
powershell -ExecutionPolicy Bypass -File Scripts\test.ps1
```

起動引数と各スクリプトは [ビルド手順](Docs/BUILD.md) を参照してください。

## 文書

- [技術解説](Docs/TECHNIQUES.md): 煙、雲、光、機体、音の作り方
- [構造](Docs/ARCHITECTURE.md): モジュールと1フレームの流れ
- [絵コンテ](Docs/STORYBOARD.md): 180秒の構成
- [品質改善の記録](Docs/QUALITY_REVIEW.md): 改善前後の画像と採点
- [実装状況](Docs/IMPLEMENTATION_STATUS.md): 完了したこと、していないこと
- [関連作品との比較](Docs/COMPARISON.md): [WebGL版](https://github.com/kumi0708/itano-circus)とUnity版

## 作り方と権利

設計、コード、文書は、[仕様書](MASTER_SPEC.md)をもとにClaude Codeで作りました。画質は、固定した時刻と視点を実GPUで撮り、画像を見て直す作業の繰り返しで詰めています。

このリポジトリに外部のアート素材や追加ライブラリは含まれません。配布版にはUnreal Engineのランタイムが含まれ、[Unreal Engine EULA](https://www.unrealengine.com/eula)が適用されます。Unreal® Engine, Copyright 1998 – 2026, Epic Games, Inc. All rights reserved.

このリポジトリのコード、文書、画像は [MITライセンス](LICENSE) で公開しています（Copyright (c) 2026 shiraiAtu）。Unreal Engineの部分は対象外です。
