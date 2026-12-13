# UROA — anemoia vocal effects

ボーカル用エフェクター(VST3 / Standalone)。サンプルは使わず、すべて計算で作っています。

声の通り道: INPUT → 1 KERO → 2 SHAPE → 3 STACK → 4 WORN → 5 HAZE → OUTPUT

## 画面
| 場所 | つまみ | 働き |
|---|---|---|
| 1 KERO | SNAP | 音程に吸い付く速さ(右ほど機械っぽい) |
| | AMOUNT | 吸い付ける強さ |
| | KEY | CHROMA(半音すべて)/ 曲の長調・短調 |
| 2 SHAPE | PITCH | 声の高さ(半音きざみ、±1オクターブ) |
| | FORMANT | 左で太く、右で幼く |
| | AIR | 息っぽさ |
| | MIX | 元の高さの声と、変えた声の割合 |
| 3 STACK | DOUBLE / WIDE | 声の重ね / 左右の広がり |
| | LOW / HIGH | 1オクターブ下 / 上の声 |
| 4 WORN | TAPE / RADIO | 名前の下の箱で切り替え |
| | WOBBLE ROT MUFFLE HISS | 揺れ / 傷み / こもり / 雑音(声があるときだけ) |
| 5 HAZE | TIME REPEAT SPACE MIX | こだまの間隔 / 回数 / 部屋の広さ / 混ぜる量 |
| 下 | FADE | 全体の古び具合 |
| | INPUT CH | MONO 1 / MONO 2 / L+R(声は1本にまとめて処理します) |
| | MODE | LIVE(遅れ 約18ms。約90Hzより低い声は苦手)/ MIX(約33ms。約65Hzまで) |

## 操作
- つまみ: 上下にドラッグ(Shift で細かく)。ホイールでも動く。ダブルクリックでプリセットの値に戻る
- 丸いボタン: その効果の ON / OFF
- 上の名前: クリックで一覧、< > で前後。KEY・INPUT CH・MODE はプリセットを変えても変わりません
- LEARN: 割り当てたいつまみ・ボタンをクリックしてから、MIDI 機器を動かす(右クリックで解除)
  - 保存先: %APPDATA%\BedroomLab\Uroa\midi-map.xml

## GitHub でのビルド(Windows)
1. GitHub で新しいリポジトリを作る
2. `Add file → Upload files` で CMakeLists.txt、README.md、Source、tests をドラッグして `Commit changes`
3. `Add file → Create new file` を押し、名前に `.github/workflows/build.yml` と打って、zip の中の同じファイルの中身を貼り、`Commit changes`
4. `Actions` タブで緑のチェックが付くのを待ち、その実行ページの下の `Uroa-Windows` をダウンロード
5. `Uroa.vst3` フォルダーを `C:\Program Files\Common Files\VST3` にコピー(`Uroa.exe` は単体で起動)

## 単体(Uroa.exe)で歌うとき
上に `Audio input is muted` と出たら `Settings...` を開き、`Mute audio input` のチェックを外す。
必ずヘッドホンで(スピーカーだとキーンと鳴ります)。単体版は ASIO を使わないので遅れが大きめです。
歌いながら使うなら、ASIO を使える DAW に差すほうがおすすめです。

プラグインコード: Blab / Uroa
