# 外部コンポーネントとライセンス

[English](THIRD_PARTY.md)

このリポジトリ独自のOS、単体SHELL、LS/CAT・ファイル操作コマンド、Vim接続コード、FX-WINDOW、ディスク作成ツールと試験コードはMITです。
MITによって、別の著作者のライセンスが置き換わるわけではありません。

カーネルは`-nostdlib`と独自のリンカ仕様を使います。通常のSHELL・LS/CAT・再ビルドするVimと、任意ビルドのFX-WINDOWは外部の
elf2x68k SDKの起動コード、DOS/IOCSラッパー、Newlib、コンパイラ補助コードを
使用します。原文は`LICENSES/`に保持しています。

| コンポーネント | 使用する版 | 原文 |
| --- | --- | --- |
| elf2x68k CRT・ラッパー | 20260602 | [BSD系の条件](LICENSES/elf2x68k-src-LICENSE.txt) |
| Newlib | 4.5.0.20241231 | [各コンポーネントの条件](LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt) |
| リンクするGCCランタイム・補助コード | 13.4.0 | [GPLv3](LICENSES/GCC-13.4.0-COPYING3.txt)、[Runtime Library Exception 3.1](LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt) |

## 話題ごとの外部コンポーネント

Cannaのエンジン、辞書、接続部分の変更、原通知、配布条件は
[Cannaガイド](docs/canna.ja.md#licenses)にまとめています。
標準の公開ソースから再ビルドするVim 3.0/x68.7と、別途用意するGCC・makeの参考構成は
[開発ツールガイド](docs/DEVTOOLS.ja.md#licenses)を参照してください。
これらをFumanのMITへ変更するものではありません。

Vimのビルドでは公開ソースアーカイブをハッシュ検証して取得し、原`uganda.txt`の
public-domain表記、作者・移植者の文書、SDK通知を生成パッケージへ保持します。
完全な準備済みソース、移植原差分、オフライン再ビルド手順も隣に生成します。
[開発ツール](docs/DEVTOOLS.ja.md#inputs)を参照してください。Vim原版の条件は、
別途リンクしたSDKランタイムまで対象にするものではありません。

## SDKと生成イメージ

[SDKのソースとリリース](https://github.com/yunkya2/elf2x68k/tree/20260602)は外部で提供されます。
このリポジトリにコンパイラやSDKの原アーカイブは同梱していません。

ディスク作成ツールは、Cannaなしや独自アプリ用を含む全イメージに、FumanのMIT通知と
選定したSDKランタイムの通知を自動追加します。ツリーに同名・同内容の通知がある場合は
1つだけ保持し、予約した通知名の内容が異なる場合は拒否します。
追加のアプリやライブラリが別の通知・ソース資材を必要とする場合は、実際の条件に従って
別途用意してください。生成物は適用される全通知と一緒に配布します。
GCCのランタイム例外には独自の条件があり、無関係な旧コンパイラやアプリの許諾ではありません。

ゲストGCC・make・MicroPythonのアプリパッケージ、HAS/HLK、PDライブラリ集、
SX-WINDOW、Human68k、COMMAND/ED、ROM/SRAM、エミュレータ設定はこの版に同梱しません。
別途使う場合も、それぞれの条件が維持されます。
Fumanと一緒に別の実行ファイルとして収録しただけで、ゲームがMITへ変更されることはありません。
ゲームのライセンスは、その著作者が決めます。
