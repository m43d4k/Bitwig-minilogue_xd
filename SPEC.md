# Bitwig-minilogue_xd 仕様

## 1. 概要

Bitwig Studio から Korg minilogue xd 本体のプログラムを呼び出す CLAP Note FX。
Max for Live 版の `bank-program-changer` を移植元とし、MIDI Thru と Bitwig プロジェクトへの状態保存・復元に対応する。

## 2. プラグイン仕様・接続

| 項目 | 仕様 |
| --- | --- |
| 動作確認対象 | macOS 上の Bitwig Studio |
| 形式 | CLAP |
| 機能タグ | `note-effect` |
| ノートポート | 入出力各 1（MIDI ダイアレクト対応） |
| オーディオポート | 入出力各 0 |
| ビルド成果物 | `build/CLAP/Bitwig-minilogue_xd.clap` |

同一トラックに Bitwig-minilogue_xd、HW Instrument の順で配置する。
HW Instrument で minilogue xd に接続する MIDI ポートと、本体の `MIDI Ch` に合う出力チャンネルを指定する。音声を同じトラックに戻す場合は、HW Instrument の音声入力も指定する。[Bitwig Studio User Guide — HW Instrument](https://www.bitwig.com/userguide/latest/hardware/)

本体の GLOBAL EDIT で `MIDI Rx Prog Chg` と `MIDI Rx CC` を On にする。[KORG minilogue xd 取扱説明書](https://www.korg.com/jp/support/download/manual/0/811/4270/)

## 3. UI・操作

| 項目 | 値・表示 | 初期値 | 動作 |
| --- | --- | --- | --- |
| Bank | B1〜B5 | B1 | 選んだバンクの Program 1 を呼び出す |
| Program | 1〜100 | 1 | 現在のバンク内でプログラムを呼び出す |
| Global | 1〜500 | 1 | 本体の通し番号でプログラムを呼び出す |
| 前後移動 | − / + | — | 通し番号を 1 つ戻す／進める |
| SEND | ボタン | — | 現在選択中のプログラムを再送する |
| Delay | 0 / 5 / 10 ms | 0 ms | Bank Select から Program Change までの間隔を設定する |

- Bank、Program、Global の表示は同じ選択状態を反映する。表示の同期で送信操作を再発火させない。
- Program と Global は Enter またはフォーカス移動で確定する。範囲外の整数は最寄りの端に収める。整数として確定できない入力や Esc で取り消した入力は、確定済みの値に戻す。
- 前後移動はバンクをまたぐ。たとえば B1 / 100 の次は B2 / 1、B2 / 1 の前は B1 / 100 とする。Global 1 と 500 の間も循環する。

## 4. MIDI 仕様

### 4.1 送信内容と変換

プログラムを呼び出すたびに、同一バンク内の移動や SEND も含め、Bank Select LSB（CC#32）、Program Change の順に送信する。生成するメッセージは MIDI チャンネル 1 とし、実機への出力チャンネルは HW Instrument で指定する。Bank Select は移植元と同じく LSB のみを生成する。

- Global = (Bank − 1) × 100 + Program
- CC#32 の値 = Bank − 1（0〜4）
- Program Change の値 = Program − 1（0〜99）

CC#32 と Program Change の値域は minilogue xd の受信仕様に従う。[KORG minilogue xd MIDI インプリメンテーション](https://www.korg.com/jp/support/download/manual/0/811/4440/)

| Global | Bank | Program | CC#32 | Program Change |
| ---: | --- | ---: | ---: | ---: |
| 1 | B1 | 1 | 0 | 0 |
| 100 | B1 | 100 | 0 | 99 |
| 101 | B2 | 1 | 1 | 0 |
| 242 | B3 | 42 | 2 | 41 |
| 500 | B5 | 100 | 4 | 99 |

### 4.2 連続操作と Delay

同じ処理ブロックに複数のプログラム呼び出し操作が入った場合、入力順にすべての操作を選択状態へ反映し、最後の呼び出し操作だけを送信する。たとえば同じブロックで ＋ を 2 回押すと、2 つ先のプログラムを送信する。

| 条件 | 動作 |
| --- | --- |
| Delay が 0 ms | 同じサンプル位置で CC#32、Program Change の順に送信 |
| Delay が 5 / 10 ms | CC#32 を先に出し、指定間隔の経過後に Program Change を送信。処理ブロックをまたいでも指定間隔を維持 |
| Program Change の保留中に新しい呼び出し操作 | 古い Program Change を破棄し、新しい呼び出しを送信 |
| 保留中に Delay を 5 / 10 ms に変更 | 変更時点から新しい間隔で Program Change を再予約 |
| 保留中に Delay を 0 ms に変更 | 保留中の Program Change を即時送信 |
| 保留なしで Delay を変更 | 新しい Delay を保存 |
| ホストからのリセット・インスタンスの削除 | 保留中の Program Change を破棄 |

Delay の変更で CC#32 は送信しない。

### 4.3 MIDI Thru

受信したチャンネル MIDI メッセージは、CC#32 と Program Change を含め、内容、チャンネル、ブロック内のサンプル位置、受信順を維持して出力する。同じサンプル位置では、受信メッセージをプラグインが生成したメッセージより先に出力する。

## 5. 状態の保存・復元

- Global と Delay をインスタンスごとに Bitwig プロジェクトへ保存する。Bank と Program は Global から算出する。
- 保留中の Program Change は保存対象から除く。
- 新規挿入時は初期値を表示し、エディターを開いたときは現在値を表示する。どちらも表示の更新のみを行う。

有効な保存状態の復元時は、以前の保留を破棄し、Global と Delay をまとめて復元してから表示を同期する。復元した値で最初に処理できるブロックから一度だけ呼び出しを送信し、復元した Delay を適用する。復元による送信はエディターが閉じていても実行する。

復元による呼び出しは同一ブロックの UI 操作の集約対象から外す。復元後の UI 操作で新しい呼び出しを送る際は、4.2 の保留のルールを適用する。

## 6. 検証

### 6.1 自動検証

- [ ] CLAP の機能タグ、ノートポート数と MIDI ダイアレクト、オーディオポート数
- [ ] 全 500 件の Global・Bank・Program の対応、全バンク境界の前後移動、両端の循環
- [ ] CC#32 と Program Change の値・送信順、SEND による再送
- [ ] 同一ブロックでの複数操作の集約、すべての Delay 設定、ブロックをまたぐ遅延
- [ ] 保留中の送信の置き換え、Delay 変更による再予約・即時送信、リセット時の破棄
- [ ] MIDI Thru の内容・チャンネル・サンプル位置・順序、同じサンプル位置での生成メッセージとの順序
- [ ] 新規挿入・エディター開閉時は送信なし。状態復元時は以前の保留を破棄し、エディターの表示状態にかかわらず一度だけ送信

### 6.2 Bitwig Studio・実機

- [ ] Note FX として認識され、HW Instrument の前に配置できる
- [ ] 指定した外部 MIDI ポート・チャンネルに CC#32 と Program Change が順番どおり届く
- [ ] トランスポート停止中も Bank、Program、Global、前後移動、SEND でプログラムを呼び出せる
- [ ] Global 1、100、101、500 が本体の対応するプログラムを呼び出し、Delay の全 3 設定で切り替わる
- [ ] 演奏中の Note On / Off が重複なく通過する
- [ ] 新規挿入時に本体のプログラムが変わらず、プロジェクトを開き直すと保存済みのプログラムが一度だけ呼び出される

動作確認が必要になった時点で CLAP をビルドし、生成物のパスを伝える。Bitwig Studio と実機での動作確認はユーザーに委ねる。

## 7. 参照実装

- `vst-AS1`（`f76efdf`）の `SPEC.md`、`CMakeLists.txt`、`source/`、`tests/ProgramChangerTests.cpp`
- `m4l-minilogue_xd`（`769aa0f`）の `devices/bank-program-changer/` にある `SPEC.md`、`bank_pc_controller.js`、`ui.maxpat`
