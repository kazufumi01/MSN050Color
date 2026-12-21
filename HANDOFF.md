# HANDOFF — 作業の現在地（MSN050 Color）

## 現在地（手動/AI更新欄）
- 2026-12-21 追記：版は CMakeLists.txt（+0.0.1 済）。VU を 300 ms 型に（表示のみ）。 ユーザー承認で commit・push・Release。DAW 実機と Windows 実機は未確認。
- 2026-12-20 追記（Claude）：v0.1.4（+0.0.1 済）。スタンドアローンでマイク入力が効かない問題の対策：CMake に MICROPHONE_PERMISSION_ENABLED/TEXT を追加、build.sh でスタンドアローンを ad-hoc 署名（未署名だと TCC が InvalidCode と判定し許可が出ない。MSN010 で解決を実機確認済み）。Mac ネイティブビルド・auval 合格・導入済み。この製品のスタンドアローンの実機入力は未確認。未コミット・push しない。
- 2026-12-18 追記（Claude）：画面を Flat Instrument 化（jpk-lab-core 0.1.18：HelpBubble＝ボタン・スイッチ名にもホバーヘルプ、TIME/TYPE 等のセグメント、LOCKED 表示）。SOURCE に DEMO/TRACK・AUTO（DAW 再生で TRACK へ。processor 側も対応）。バージョン 0.1.3（+0.0.1 済）。Mac ネイティブでビルド・test ALL OK・導入済み（auval 合格（2026-12-18, AU VALIDATION SUCCEEDED））。Ableton 実機（AUTO の再生検知）・Windows・Universal は未確認。コミット・push 未実施。旧エディタは ~/Developer/backups/flat_20261218/MSN050Color/（processor は変更後のコピー）。パラメーターID・プラグインコードは不変。
- 最終更新：2026-12-18（Claude）
- バージョン：0.1.1（0.1.0 から スペクトル縦軸を −20 dB まで広げた分で +0.0.1 済み）／jpk-lab-core 0.1.14（SatCore.h 追加。ローカル未コミット、origin は 0.1.12 のまま。0.1.13 は別スレッドのコミット済み・未 push）
- 状態：設計7項目と名称（Color）はユーザー承認済み（12/17）。Mac（Intel）で `./build.sh --native` 成功・AU/VST3 を ~/Library/Audio/Plug-Ins へ導入済み・auval 合格（Ms50 Jpkl、0.1.1）。`test/run.sh` ALL OK（全4ミッション×5スタイルで開始は不合格・答えは合格、デモ音量 ピーク −6.00／平均 −17.95 dBFS）。画面は test/shots.sh で確認（2800×1480 PNG）。
- 校正で直したこと：Tube の DC 除去が低域の位相を変え、Added distortion が Drive に関係なく −15 dB 前後で一定になっていた → 「追加分の5 Hz 移動平均を引く」方式に変更（SatCore.h）。9-4 の目標は −26 → −16 dB（全ステムでは −18 より下がらないため）。
- 次にやること：DAW 実機で耳の確認（数値の妥当性・折り返しノイズ）→ 波形表示（設計にあるが未実装）→ packaging（MSN040 から複製済み・未検証）→ コミット・push は確認後
- 注意：コミット・push・リリースは毎回確認。オーバーサンプリングなし（折り返しは未評価）。Windows・DAW 実機・Universal ビルドは未確認。
- 同じ core を触る別スレッドがある。core の push 前に VERSION と git log を再確認する。

## 作業ログ（自動スナップショット・直近3件保持）
<!-- AUTO-SNAPSHOT-START -->
<!-- AUTO-SNAPSHOT-END -->
