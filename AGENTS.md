# AGENTS.md

## Python

- 補助作業に Python を使う場合は、`uv` で管理するリポジトリルートの `.venv` の Python を使用する。`.venv` がある場合は再利用し、ない場合は `mise.toml` で指定された Python バージョンで `uv venv` を実行して作成する。
- Python ライブラリは `uv` で `.venv` にインストールする。ライブラリをグローバル環境にインストールしない。

## ビルドと動作確認

- PC use（GUI を操作するツール）は使用しない。
- Bitwig Studio や Korg minilogue xd 実機での動作確認が必要な場合は、CLAP プラグインをビルドする。ビルドが成功したら、生成物のパスを伝え、動作確認はユーザーに委ねる。
