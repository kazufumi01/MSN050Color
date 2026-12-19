# SPEC — MSN050 Color（Saturator）

設計の正本：Claude ドキュメント「MSN050 色付け（サチュレーター）設計文書（案）」https://claude.ai/artifact/Jtay3oYMMNXHPnoUfsCasG（12/17 に7項目承認・名称は案A）
ここには実装に必要な現在の仕様だけを書く（経緯は DECISIONS.md）。

## 識別
- PRODUCT_NAME / PLUGIN_NAME：`MSN050 Color`　UI タイトル：`Mix Study Note 050 Color`（副題 Saturator、日本語説明「倍音を足して音に色を付けるサチュレーター」）
- PLUGIN_CODE `Ms50`、MANUFACTURER `Jpkl`、BUNDLE_ID `com.jpk.msn050`、フォルダ `MSN050Color`
- 対応：Study Note 初級9「色付け」のサチュレーション部分。範囲外：ハイシェルフ（MSN030）、遅いコンプ（MSN040）、中級4「サチュ」の内容（エイリアシング・多数の回路・オーバーサンプリング選択）

## DSP
- jpk-lab-core 0.1.14 の `jpk::sat::Core`（SatCore.h）。Tape＝tanh（奇数次）、Tube＝レベル追従バイアス付き非対称（偶数次）。小信号ゲイン1に正規化（Drive は「歪み方」だけを変える）。1次 ADAA。オーバーサンプリングなし、レイテンシ 0。
- Drive 0.01 dB 未満は素通し（ビット一致）。Mix 0 も素通し。10 Hz DC ブロック（Tube の DC 対策）。
- Trim は製品側で適用（20 ms 平滑、0 dB は乗算しない）。

## パラメータ（ID は追加のみ）
| ID | 範囲 | 既定 |
|---|---|---|
| drive | 0…36 dB | 0 |
| type | Tape / Tube | Tape |
| mix | 0…100 % | 100 |
| trim | −12…+12 dB | 0 |
| bypass | bool | off |
| matchLvl | bool | on |

## モード
- My Mix：DAW 入力にそのままかかる。ガイドランプ（足された倍音・音量差・低域の変化。閾値は仮）。「押して処理前を聴く」は音量をそろえて試聴。
- Lessons：4ミッション（`Source/Missions.h`）。9-1 Tape でベースを太く／9-2 Tube で偶数次の温かさ／9-3 Mix で輪郭を残す／9-4 かけすぎから戻す（Bypass 必須）。ミッションが固定するツールは音声側で固定。
- デモ音量：ミッション×スタイルごとに jpk-lab-core の DemoLevel.h の規則（平均 −18 dBFS 以下・ピーク −6 dBFS 以下）で自動設定。

## 読み取り・採点（結果の数値で判定。許容は上級×1、中級×1.6、初級×2.5）
- Added distortion：出力から「入力の最良線形コピー」を引いた残りの大きさ（その線形成分に対する dB）。直近約6秒。
- Level diff：K特性、デモ1ループぶんの窓、処理後−処理前。
- Even − Odd：テストトーン（440 Hz、−12 dBFS）に今の Type・Drive をかけたときの偶数次（2・4・6）−奇数次（3・5・7）。Drive 0.5 dB 未満は「—」。
- Dry match：処理後と入力の波形の相関（1.000＝同じ）。
- Low-band change：200 Hz 以下の音量変化（読み取りのみ。v0.1.0 では採点に使わない）。

## 画面（1400×740、シリーズ共通配置、LabLookAndFeel・LabTexture 案A）
- 左：学習カード／中央：スペクトル（処理前＝灰、処理後＝色）＋右に伝達カーブと倍音棒（偶数＝金、奇数＝色）＋ツール（Type・Drive・Mix・Trim）／右：VU（IN/OUT）・読み取り（英語項目＋ホバー解説）・判定。
- 数値の上下ドラッグで増減（Shift で細かく）。

## 未実装・未確認
波形表示（設計文書に記載。v0.1.0 では未実装）、オーバーサンプリング、Windows、DAW 実機、耳での数値の妥当性、packaging（雛形は MSN040 から複製済み・未検証）。
