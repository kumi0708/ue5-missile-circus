# 構造

実際のクラスと、データの流れを表した概念図です。

```mermaid
flowchart LR
  Clock[DemoClock<br>上映時刻] --> Show[FMCShow<br>振付]
  Clock --> Music[UMCMusic<br>音]
  Clock --> Director[FMCDirector / FMCRig<br>カメラ]
  Show --> Bake[一度だけ生成する<br>煙粒・光跡の配列]
  Show --> Stage[AMCStage<br>機体と光源]
  Director --> Stage
  Bake --> GPU[FMCRenderer<br>独自RDGパス]
  Stage --> GPU
  Stage --> UE[UEディファード<br>影・材質・大気]
  UE --> GPU
  GPU --> Post[被写界深度 → TSR → トーンマップ]
  Post --> UI[Slate UI]
```

## 中心となる考え方

**状態を貯めない。** ある時刻の画面は、その時刻だけから計算できます。粒子を毎フレーム少しずつ進める方式では、逆再生やシークのたびに
過去を計算し直す必要があります。この作品では軌跡も煙も閉形式の関数なので、どの時刻へも1フレームで移動でき、同じ時刻は必ず同じ配置になります。

## モジュール

| 場所 | 役割 |
|---|---|
| `Source/MissileCircus/Core` | 時計、設定、舞台、入力とセッション全体 |
| `Source/MissileCircus/Choreography` | 機体・軌跡・爆発の振付。シード固定 |
| `Source/MissileCircus/Geometry` | ロフト、翼、回転体などからメッシュを作る。UVとAOも計算 |
| `Source/MissileCircus/Camera` | 演出カメラと、利用者が動かすカメラ |
| `Source/MissileCircus/Atmosphere` | 太陽、露出、色、雲量の時間変化 |
| `Source/MissileCircus/Audio` | 曲と効果音の合成、時刻に追従する再生 |
| `Source/MissileCircus/UI` | Slateだけで描く画面 |
| `Source/MissileCircus/Diagnostics` | FPS計測、撮影、ビルド情報 |
| `Source/MissileCircusEditor` | アセット生成と検証のCommandlet |
| `Plugins/MissileCircusRender` | 雲・煙・光・海の独自レンダラーとシェーダー |

## 1フレームの流れ

1. ゲームスレッドが時計を進め、機体、光源、カメラを置き、`FMCFrame` を描画スレッドへ渡します。
2. UEが機体と大気を描きます。
3. 被写界深度の直前で独自パスが動きます。煙の影 → 雲のレイマーチ → 雲のフロクセル → 煙粒の選別・整列・描画 → 海と空の合成 → 光跡。
4. UEのDOF、TSR、ブルーム、トーンマップが続きます。

## Niagaraを使わない理由

Niagaraのシミュレーションは前のフレームの結果に依存します。この作品では逆再生と任意時刻への移動を正確に行うため、
全編の煙粒を発生時刻順の1本の配列として持ち、その時刻に生きている範囲だけをCompute Shaderで評価しています。
