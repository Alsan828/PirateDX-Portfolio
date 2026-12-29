# PIRATE DX

帆船を操り、仲間と島へ渡る海洋アクションゲームです。嵐で船を失ったとき、島で手に入れた羅針盤が海の底で光ります。G キーを押すと船長が巨像に変身し、今度は自分の背に仲間を乗せて浮上します。

**林 永泰　|　ゲームプログラマー志望　|　Windows x64・C++・DirectX 11・HLSL**

## 実装の見どころ

### 波が船を動かす仕組み

波頭が船の片側を通ったとき、船体の中心だけを見ても傾きは求められません。船体の複数の位置で海面の高さを調べ、上下動、縦揺れ、横揺れに分けて姿勢を更新します。船の航跡によって船自身が持ち上がるのを防ぐため、通常の波と航跡の効果を分けました。

- [海面の高さと法線を求める処理](src/gameplay/environment/pirate_ocean_query.h)
- [船体の支持点から姿勢を計算する処理](src/gameplay/ships/pirate_ship_buoyancy_original_cpu.h)

### 海面の照明と描画負荷

描画負荷の高い場面では、経過時間の平均とばらつきを使って海面の照明解像度を調整します。負荷が続く場合に画面全体の内部解像度を切り替え、余裕が続いてから段階的に戻します。水中では直前の設定を保持します。

- [Frame45 の描画予算と切り替え条件](src/rendering/scene/pirate_frame45.h)

### 物語とプレイヤーの入力

序章では、舵を取る、桟橋に着く、島を探索する、船を失う、といった出来事を章と状態で管理しています。手動プレイと自動デモが同じ章を通るため、同じ場面で両者を確認できます。

- [章の状態](src/gameplay/prologue/director.h) ／ [進行の更新](src/gameplay/prologue/runtime.h)
- [上陸、探索、帰路のイベント](src/gameplay/prologue/landing.h)
- [キャラクターのポーズ](src/gameplay/prologue/studio_pose.h)

## ビルド

Visual Studio 2022 以降の「C++ によるデスクトップ開発」、MSVC v143、Windows SDK を使用します。PirateDX.sln を開き、Release / x64 を選びます。Developer Command Prompt からもビルドできます。

~~~bat
msbuild PirateDX.sln /t:Build /m:1 /p:Configuration=Release /p:Platform=x64
~~~

出力先は bin\x64\DX11Release\PirateDX.exe です。エントリーポイントは [main.cpp](src/app/main.cpp)、ゲームの実装をまとめる翻訳単位は [pirate_game.cpp](src/app/pirate_game.cpp) です。

このリポジトリは就職作品 α 版のソース閲覧・コンパイル用です。ゲームの起動には別途、対応する実行データが必要です。モデル、アニメーション、音楽、配布用のシェーダーキャッシュなどは評価用パッケージに収録しています。ソースに埋め込まれた形状データとビルドに必要なアイコンは含みます。

## 制作・ライブラリ

- ゲーム制作、プログラム、映像構成　林 永泰
- プログラミング、検証、資料と動画の制作に OpenAI Codex を活用しました。一部の画像に OpenAI の画像生成、モデルに Tripo、音楽に Suno を使用しています。
- Dear ImGui は Omar Cornut およびコントリビューターの著作物です。[MIT License](third_party/imgui/LICENSE.txt) と [組み込み内容](third_party/imgui/PIRATEDX.md) を参照してください。
