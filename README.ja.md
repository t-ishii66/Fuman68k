# Fuman68k 0.01（開発中）

Free Disk Operating System inspired by Human68k。
Human68kの公開DOS ABIとの互換を目指す独立実装OSです。完全互換版ではありません。

**Fuman68kは開発中です。ご利用は自己責任でお願いします。**
不具合により、動作停止、データ消失、ディスクイメージの破損が起きる可能性があります。
データをバックアップし、ディスクイメージのコピーを使ってください。
本ソフトウェアは無保証で提供します。詳細は[LICENSE](LICENSE)を参照してください。

![Fuman68k 0.01 startup screen](docs/images/boot.png)

MAME上でのFuman68k 0.01の起動画面（MC68000、10MHz、RAM 12MiB）。

自作OS・SHELL・ツールは[MIT](LICENSE)。SHELLへリンクするSDK runtimeは
[元の条件](THIRD_PARTY.md)を維持します。

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。Dockerは不要です。
この版では、他のOSやCPUアーキテクチャ向けのビルド手順は提供していません。
パッケージ導入・SDK取得・ビルドの全手順は[日本語ビルドガイド](docs/BUILD.ja.md)にあります。
Python3.10以降とelf2x68k SDK20260602をPATHへ用意して`make`すると、
`build/fuman68k.xdf`を生成します。ホスト側テストは任意で、追加パッケージが必要です。
導入・実行方法はビルドガイドを参照してください。
他のsampleやHuman68k媒体・ROMをビルド入力には使いません。実行用firmwareは別途必要です。

同梱するのはOS・SHELL 0.7・ビルドツール・テストです。GCC/Vim等のアプリ、
SX-WINDOW、Human68k、ROMは含みません。

対話SHELLの起動時には、存在する場合に`A:\AUTOEXEC.SH`を実行します。
通常のスクリプトと同じ文法で、設定はその後の対話操作へ引き継ぎます。
詳細は[SHELLの使い方](docs/shell.md)を参照してください。

詳細は[英語README](README.md)、[ビルド方法](docs/BUILD.md)、
[SHELLの使い方](docs/shell.md)、[制約](docs/LIMITATIONS.md)を参照してください。
