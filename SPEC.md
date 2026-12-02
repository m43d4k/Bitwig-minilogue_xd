# Bitwig-minilogue_xd 仕様

## 1. 概要

Bitwig Studio から Korg minilogue xd 本体のプログラムを呼び出す CLAP Note FX。
Max for Live 版の `bank-program-changer` を移植元とする。

- Bank Select / Program Change によるプログラムの呼び出し
- MIDI Thru
- Bitwig プロジェクトへの状態保存・復元と、復元時のプログラムの呼び出し

## 2. プラグイン仕様・接続

| 項目 | 仕様 |
| --- | --- |
| 動作確認対象 | macOS 上の Bitwig Studio |
| 形式 | CLAP |
| 機能タグ | `note-effect` |
| ノートポート | 入出力各 1（MIDI ダイアレクト対応） |
| オーディオポート | 入出力各 0 |
| ビルド成果物 | `build/CLAP/Bitwig-minilogue_xd.clap` |

Bitwig-minilogue_xd は HW Instrument の前に配置する。外部 MIDI ポートと出力チャンネルの管理は HW Instrument に委ねる。

## 3. UI・操作

| 項目 | 値・表示 | 初期値 | 動作 |
| --- | --- | --- | --- |
| Bank | B1〜B5 | B1 | 選んだバンクの Program 1 を呼び出す |
| Program | 1〜100 | 1 | 現在のバンク内でプログラムを呼び出す |
| Global | 1〜500 | 1 | 本体の通し番号でプログラムを呼び出す |
| 前後移動 | − / + | — | 通し番号を 1 つ戻す／進める |
| SEND | ボタン | — | 現在選択中のプログラムを再送する |
| Delay | 0 / 5 / 10 ms | 0 ms | Bank Select から Program Change までの間隔を設定する |

Bank、Program、Global は同じ選択状態を表示し、表示の同期だけでは MIDI 出力は発生しない。

### 選択状態

Global は本体のプログラム通し番号とし、B1〜B5 をバンク番号 1〜5 として次の式で表す。

- Global = (バンク番号 − 1) × 100 + Program

### 数値入力

Program と Global は Enter またはフォーカス移動で確定する。範囲外の整数は最寄りの端に収める。整数として確定できない入力や Esc で取り消した入力は、確定済みの値に戻す。

### 前後移動

バンクの順序は `B1 → B2 → B3 → B4 → B5` とする。

- Program 100 から進むと次のバンクの Program 1 に移動する。
- Program 1 から戻ると前のバンクの Program 100 に移動する。
- 全体の両端（Global 500 と 1）は循環する。

## 4. MIDI 仕様

### 4.1 プログラムの呼び出し

プログラムを呼び出すときは、同一バンク内の移動や SEND も含め、以下の順に送信する。

1. Bank Select LSB（CC#32）。移植元と同じく LSB のみを生成する。
2. Program Change

生成する両メッセージの MIDI チャンネルは 1 とする。実機への出力チャンネルは HW Instrument で指定する。

B1〜B5 をバンク番号 1〜5 として、MIDI 値を次のように算出する。

- CC#32 の値 = バンク番号 − 1（0〜4）
- Program Change の値 = Program − 1（0〜99）

CC#32 と Program Change の値域は minilogue xd の MIDI インプリメンテーションに従う。

| Global | Bank | Program | CC#32 | Program Change |
| ---: | --- | ---: | ---: | ---: |
| 1 | B1 | 1 | 0 | 0 |
| 100 | B1 | 100 | 0 | 99 |
| 101 | B2 | 1 | 1 | 0 |
| 242 | B3 | 42 | 2 | 41 |
| 500 | B5 | 100 | 4 | 99 |

同じ処理ブロックに UI から複数の呼び出し操作が入った場合、入力順にすべての操作を選択状態へ反映し、最後の呼び出しだけを送信する。同じブロックで `+` を 2 回押した場合は、2 つ先のプログラムを呼び出す。

### 4.2 Delay と保留中の送信

Delay は CC#32 から Program Change までの送信間隔とする。処理ブロックをまたいでも指定間隔を維持する。

| 条件 | 動作 |
| --- | --- |
| Delay が 0 ms | 同じサンプル位置で CC#32、Program Change の順に送信 |
| Delay が 5 / 10 ms | CC#32 を先に送り、指定間隔の経過後に Program Change を送信 |
| Program Change の保留中に新しい呼び出し操作 | 古い Program Change を破棄し、新しい呼び出しを送信 |
| 保留中に Delay を 5 / 10 ms に変更 | 変更時点から新しい間隔で Program Change を再予約 |
| 保留中に Delay を 0 ms に変更 | 保留中の Program Change を即時送信 |
| 保留なしで Delay を変更 | 新しい Delay を保存。MIDI 出力なし |
| ホストからのリセット・インスタンスの削除 | 保留中の Program Change を破棄 |

Delay の変更で CC#32 は送信しない。

### 4.3 MIDI Thru

受信したチャンネル MIDI メッセージは、CC#32 と Program Change を含め、内容、チャンネル、ブロック内のサンプル位置、受信順を維持して出力する。同じサンプル位置では、受信メッセージをプラグインが生成したメッセージより先に出力する。

## 5. 状態管理

### 5.1 保存対象

- Global と Delay をインスタンスごとに Bitwig プロジェクトへ保存する。Bank と Program は Global から算出する。
- 保留中の Program Change は一時状態とし、保存対象から除く。

### 5.2 送信条件

| イベント | MIDI 出力 |
| --- | --- |
| 保存状態のない新規挿入 | なし（初期値を表示） |
| プログラムの呼び出し操作 | 同一処理ブロック内の最後の呼び出しを送信 |
| 有効な保存状態の復元 | 復元したプログラムの呼び出しを一度送信 |
| エディターの開閉 | なし（開いたときに現在値を表示） |

### 5.3 復元処理

1. Global と Delay をまとめて復元する。
2. 最初に処理できるブロックで、以前の保留を破棄して復元した選択の CC#32 を送信する。
3. 復元した Delay の経過後に Program Change を送信する。保留中に新しい操作が入った場合は 4.2 のルールを適用する。

エディターには復元した値を表示する。呼び出しはエディターの開閉にかかわらず行い、同じ処理ブロックの UI 操作とは別に処理する。

## 6. 回帰テスト

機能変更後も以下の動作が維持されていることを確認する。

### 6.1 自動検証

- [ ] CLAP の機能タグ、ノートポート数と MIDI ダイアレクト、オーディオポート数
- [ ] 全 500 件の Global・Bank・Program の対応、全バンク境界の前後移動、両端の循環
- [ ] Program と Global の整数入力、範囲外の値の補正
- [ ] CC#32 と Program Change の値・送信順、SEND による再送
- [ ] 同一ブロックでの複数操作の集約、すべての Delay 設定、ブロックをまたぐ遅延
- [ ] 保留中の送信の置き換え、Delay 変更による再予約・即時送信、リセット時の破棄
- [ ] MIDI Thru の内容・チャンネル・サンプル位置・順序、同じサンプル位置での生成メッセージとの順序
- [ ] 新規挿入時の無送信、Global と Delay の保存・復元
- [ ] 復元時の保留の破棄、エディターを閉じた状態での送信回数と順序、同一ブロックの UI 操作との送信順

### 6.2 Bitwig Studio

- [ ] Note FX として認識され、HW Instrument の前に配置できる
- [ ] 指定した外部 MIDI ポート・チャンネルに CC#32 と Program Change が順番どおり届く
- [ ] トランスポート停止中も Bank、Program、Global、前後移動、SEND でプログラムを呼び出せる
- [ ] Bank、Program、Global の表示が同期する
- [ ] 数値入力は Enter またはフォーカス移動で確定し、無効な入力や Esc で取り消した入力は確定済みの値に戻る
- [ ] 演奏中の Note On / Off が重複なく通過する
- [ ] 新規挿入時とエディター開閉時はプログラムを呼び出さず、プロジェクトを開き直すとエディターの表示状態にかかわらず保存済みのプログラムを一度だけ呼び出す

### 6.3 minilogue xd 実機

- [ ] Global 1、100、101、500 で本体の対応するプログラムが呼び出される
- [ ] Delay の全 3 設定で本体のプログラムが切り替わる

## 7. 参照資料

### 移植元

- `m4l-minilogue_xd`（`769aa0f`）の `devices/bank-program-changer/` にある `SPEC.md`、`bank_pc_controller.js`、`ui.maxpat`

### 参照実装

- `vst-AS1`（`f76efdf`）の `SPEC.md`、`CMakeLists.txt`、`source/`、`tests/ProgramChangerTests.cpp`

### 公式資料

- [Bitwig Studio User Guide — HW Instrument](https://www.bitwig.com/userguide/latest/hardware/)
- [KORG minilogue xd 取扱説明書](https://www.korg.com/jp/support/download/manual/0/811/4270/)
- [KORG minilogue xd MIDI インプリメンテーション](https://www.korg.com/jp/support/download/manual/0/811/4440/)
