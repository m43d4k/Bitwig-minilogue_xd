# Bitwig-minilogue_xd

Bitwig Studio から Korg minilogue xd 本体のプログラムを呼び出すための CLAP Note FX。
Max for Live 版 `m4l-minilogue_xd` のバンク／プログラム切り替え機能を移植したもの。

選択したプログラム番号は Bitwig プロジェクトに保存される。

## インストール

`Bitwig-minilogue_xd.clap` を `~/Library/Audio/Plug-Ins/CLAP/` に配置する。

## 使い方

Bitwig-minilogue_xd を HW Instrument の前に配置する。

### プログラムの選択

- **Bank** で B1〜B5 を選ぶと、そのバンクの Program 1 を呼び出す。
- **Program** に、現在のバンク内の番号（1〜100）を入力する。
- **Global** に、本体の通し番号（1〜500）を入力する。
- **`-` / `+`** で、バンクの境界をまたいで前後のプログラムに移動する。
- **SEND** で、選択中のプログラムを再送する。

Program と Global の入力は、Enter キーを押すか、入力欄からフォーカスを外すと確定する。

### Delay

Bank Select と Program Change の送信間隔を 0、5、10 ms から選ぶ。初期値は 0 ms。設定値は Bitwig プロジェクトに保存される。

## ビルド

### 必要環境

- macOS
- CMake 3.24 以上
- Ninja
- Git
- C++20 対応の Xcode ツールチェーン

### ビルド手順

リポジトリのルートで以下を実行する。

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --target Bitwig-minilogue_xd_CLAP
```

JUCE と clap-juce-extensions は初回の CMake 構成時に自動取得される。

### ビルド成果物

`build/CLAP/Bitwig-minilogue_xd.clap`

## テスト

CMake 構成後に、プログラム選択のテストと CLAP バンドルのテストを実行する。

```sh
cmake --build build --target ProgramChangerTests ClapPluginTests
ctest --test-dir build --output-on-failure
```

## 仕様書

MIDI の送信規則や状態復元の詳細は [SPEC.md](SPEC.md) を参照。

## 制作者

[m43d4k](https://github.com/m43d4k)
