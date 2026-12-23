# 技術解説

[English](TECHNIQUES.en.md)

形、模様、光、音は、すべてコードから作っています。外部のモデル、テクスチャ、HDRI、音源は使っていません。
画像はすべて、このアプリが実際に描いた画面です。軌跡は画面上の図形として設計したもので、誘導や照準の計算は含みません。

## 1. 時刻の関数として作る

**課題** 逆再生、0.03倍速、任意の時刻への移動で、必ず同じ絵を出したい。粒子を毎フレーム少しずつ進める方式では、移動のたびに過去を計算し直すことになります。

**設計** すべての位置と明るさを、上映時刻の関数にします。前のフレームの結果は使いません。

**実装**
- [`FDemoClock`](../Source/MissileCircus/Core/DemoClock.cpp) が唯一の時計です。66秒と95秒付近のスローモーションは、上映時刻から「世界の時刻」への単調な変換 `World(T)` で作ります。
- [`FMCShow`](../Source/MissileCircus/Choreography/MCShow.cpp) が、機体、軌跡、爆発をシード固定で組み立てます。軌跡1本は「発射位置、進む曲線、合流の仕方、飾りの動き」を持つ構造体です。
- カメラも同じ時刻から求めます。利用者のカメラは別に持つので、映像を止めたまま自由に動けます。

**確認** 同じシードで2回作った配列がバイト単位で一致すること、別の時刻へ移動して戻ると状態が一致することを、[自動テスト](../Source/MissileCircus/Tests/MCTests.cpp)で確かめています。

**制約** 雲とTSRは前のフレームを再利用してノイズを減らします。カットと移動の直後は履歴を捨てるため、最初の数フレームだけ粗くなります。

![軌跡の曲線と完成画](Images/curves.jpg)
左は俯瞰カメラで見た軌跡の骨組み、右は同じ時刻の演出カメラの完成画です。

## 2. 煙

**課題** 数千本の軌跡が、それぞれ数秒間、つながった煙として残る。止めて近寄っても煙に見える。

**設計** 品質「高」では、全編で約163万個の煙粒を起動時に1本の配列へ並べ、その時刻に生きている範囲だけをGPUで評価します。

```cpp
struct FMCPuff { FVector3f P; float Birth; FFloat16 Vx, Vy, Vz, Life, Size, Grow; uint32 Misc; };  // 32バイト
```

**実装**（[`MCSmoke.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCSmoke.usf)、[`MCRender.cpp`](../Plugins/MissileCircusRender/Source/MissileCircusRender/Private/MCRender.cpp)）
1. **選別** `CullCS` が移動、広がり、乱流、寿命を計算します。遠くの粒は間引き、残った粒を長く太くするので、急に消えません。
2. **整列** 対数の深度で分けたカウンティングソートで、奥から手前へ並べます。
3. **影** 太陽から見た不透明度を8層に積算します。煙が煙に影を落とします。
4. **陰影** 粒は球ではなく、軌跡の向きに伸びたカプセルです。世界に固定した3Dノイズで輪郭と厚みを崩し、直接光、逆光の縁、空の光、近くの爆発の光を足します。
5. **合成** 雲を奥行き方向に区切ったボリューム（フロクセル）から、煙より手前の雲だけを求めて重ねます。

**改善の例** 最初は球を並べていたため、近くで見ると数珠のようでした。粒を飛ぶ向きのカプセルにし、ノイズを粒ではなく世界に固定して、連続した噴煙にしました。

![改善前後](Images/review_smoke.jpg)
左が最初のビルド、右が現在です。時刻は同じです。

![煙の内訳](Images/smoke_debug.jpg)
完成画、煙の年齢、煙の分類、機体の深度。Studioモードで切り替えられます。

**制約** 同じ深度の段に入った粒の順序は決まりません。煙は深度を書かないため、被写界深度は近くの機体を写すときだけ使います。

## 3. 雲海

**課題** 上、中、下、どこから見ても空間として成り立つ雲。

**実装**（[`MCClouds.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCClouds.usf)、[`MCCommon.ush`](../Plugins/MissileCircusRender/Shaders/Private/MCCommon.ush)）
- 高度1.1–4.2 kmの層をレイマーチします。形はPerlin–Worleyの3Dノイズ、細部は高周波Worley、配置は2Dの天候マップです。ノイズは起動時にGPUで作ります。
- 上空から見ても繰り返しが目立たないよう、周期と角度の違うノイズを重ねています。
- 多重散乱は、3段階の減衰で近似します。
- 低い解像度で計算し、前のフレームを再投影して細部を戻します。

**不具合の例** 雲の下から見上げると、厚い雲の向こうの大型機が白く透けていました。機体の画素だけが粗いフロクセルの明るさを使っていたためです。雲が濃い所では、同じ深度で止まるレイマーチの結果に切り替えて解決しました（`CloudBefore`）。

**改善の例** 初期の雲は、輪郭がぼやけて内側も平らでした。約380 m間隔の起伏を足し、縁の密度を急にし、真上の雲が空の光をさえぎる計算を加えて、起伏の谷を暗くしました。

![雲の改善前と改善後](Images/review_clouds.jpg)

![雲](Images/clouds.jpg)
密度ノイズの断面、雲の上、雲の下、煙との重なり。

**制約** 雲を使う解像度は画面より低く、細い縁には数フレームの遅れがあります。

## 4. 光跡、爆発、∞

[`MCGlow.usf`](../Plugins/MissileCircusRender/Shaders/Private/MCGlow.usf)

- 光は加算合成の線分です。1ピクセルより細くなる距離では、太さを保って明るさを下げます。遠くの線がちらつきません。
- 爆発は、閃光、火球、黒煙、火花、衝撃波による屈折、煙と機体への照明を、同じ時刻から計算します。機体に届く明るさには太陽と同程度の上限があり、近くの爆発でも機体が白く飛びません。
- 6章の彫刻は、品質「高」で900本の閉曲線です。渦、編んだ輪、花、∞の4つの式を、曲線ごとに時間をずらして混ぜます。

![彫刻の変化](Images/infinity_morph.jpg)

## 5. 機体

[`MCMesh.cpp`](../Source/MissileCircus/Geometry/MCMesh.cpp)、[`MCCraft.cpp`](../Source/MissileCircus/Geometry/MCCraft.cpp)、[`MCHull.ush`](../Plugins/MissileCircusRender/Shaders/Private/MCHull.ush)

ロフト、翼、回転体、管を組み合わせてメッシュを作ります。法線は折れ角から、遮蔽はBVHへの光線判定から求めます。LODは3段階で、主役機の胴体は88,464 / 29,632 / 5,464三角形です。
外板の分割線、リベット、汚れ、塗装、機体番号は、シェーダーが座標から計算します。画像テクスチャはありません。

![生成の段階](Images/craft_build.jpg)
![6方向](Images/craft_views.jpg)
![僚機と大型機](Images/crafts.jpg)

**制約** 操縦席の内装は中景向けの造形です。数十センチまで寄ると単純さが分かります。

## 6. 実写調とセル画調

軌跡、カメラ、音は共通です。セル画調は後から色数を減らすフィルターではなく、専用の描画経路です。煙を深度を持つカプセルとして描き、段階的な色に分けます。輪郭線は、深度と法線の不連続から求めます。空と海は、章ごとの配色表で塗ります。

![画風の比較](Images/cel.jpg)

## 7. 描画の流れ

| 順 | 担当 | 内容 |
|---|---|---|
| 1 | UE | ディファードで機体を描く。影はVirtual Shadow Maps、空はSkyAtmosphere、環境光はリアルタイムのSkyLight |
| 2 | 独自RDGパス | 雲、煙の選別と整列、煙の影、煙、海と空の合成、光跡 |
| 3 | UE | 被写界深度、TSR、ブルーム、トーンマップ |
| 4 | Slate | 画面表示 |

独自パスは、`ISceneViewExtension` の被写界深度直前の位置で動きます。TSRより前なので、低い内部解像度の煙もTSRが補います。

- **Lumenを使わない理由** 主役は空と煙で、機体が光を受ける相手はほぼ空だけです。間接光は大気から作るSkyLightで足り、Lumenの時間を煙と雲に回しました。
- **Niagaraを使わない理由** シミュレーションが前のフレームに依存し、正確な逆再生と時刻の移動ができないためです。
- **`VolumetricCloud` を使わない理由** 煙と雲を奥行きの順に混ぜるため、雲の途中までの光と透過率を自分で持つ必要がありました。

## 8. 音

[`MCSynth.cpp`](../Source/MissileCircus/Audio/MCSynth.cpp) が、96 BPM、72小節、180秒の曲と効果音を起動時に合成します。使うのは波形、フィルター、ノイズ、包絡線、残響だけです。
[`MCMusic.cpp`](../Source/MissileCircus/Audio/MCMusic.cpp) は、再生位置をDemoClockから毎回計算します。小さなずれは再生速度をわずかに変えて吸収し、50 msを超えると短いフェードを挟んで合わせ直します。

## 9. 画面と計測

- 画面はSlateだけで描いています。アイコンもコードで描いた図形です。
- 左上のFPSは、直近0.5秒の実際のフレーム間隔から求めます。上映時刻や再生速度とは無関係です。計測前は `-- FPS` と表示します。
- ビルド情報は [`build.ps1`](../Scripts/build.ps1) と [`package.ps1`](../Scripts/package.ps1) が書き出し、アプリに埋め込みます。GPU名などの実行環境は起動時に調べます。

![Studio](Images/ui_studio.jpg)
![設定、情報、フォトモード](Images/ui_panels.jpg)
![解像度の違い](Images/ui_sizes.jpg)
1280×720と3840×2160で、同じ割合に収まります。

## 10. 自動化

エディターを手で操作する工程はありません。[`MissileCircusEditor`](../Source/MissileCircusEditor) のCommandletが、材質、メッシュ、マップを毎回同じ内容で作ります。
[`capture-plan.json`](../Scripts/capture-plan.json) に時刻と視点を書いておけば、実GPUで同じ画面を何度でも撮れます。画質の改善は、この固定した画面の比較で進めました。
手順は [BUILD.md](BUILD.md)、改善の経過は [QUALITY_REVIEW.md](QUALITY_REVIEW.md) を参照してください。

## 参考文献

- Schneider, *Real-Time Volumetric Cloudscapes*, GPU Pro 7（ノイズの組み合わせ）
- Wrenninge et al., *Oz: The Great and Volumetric*, SIGGRAPH 2013（多重散乱の近似）
