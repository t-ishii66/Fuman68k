---
title: "Fuman68k — Human68k互換を目指すX68000用フリーDOS"
description: "Fuman68kは、Human68kの公開DOS ABIとの互換を目指す、X680x0 / X68000Z用の独立実装OSです。MITライセンス。開発中の版です。"
keywords: "Fuman68k, Human68k, Human68k互換, X68000, X680x0, X68000Z, シャープ, MC68000, 68000, OS, 自作OS, DOS, DOSコール, IOCS, CONFIG.SYS, デバイスドライバ, シェル, XDF, フロッピーディスクイメージ, MAME, レトロPC, elf2x68k, クロス開発, オープンソース, MIT"
lang: ja
---

# Fuman68k 0.01（開発中）

**Free Disk Operating System inspired by Human68k**。X680x0 / X68000Z向けの、
Human68k公開DOS ABIとの互換を目指す独立実装OSです。
開発初期の版であり、完全互換版ではありません。

Human68kのシステムディスクを使わずに**X68000用の自作プログラムを起動**したい人や、
**Human68k互換のDOS**を**MC68000**向けにどう実装するかを知りたい人向けのOSです。
ソースにはカーネル、**DOSコール**、**CONFIG.SYS**によるデバイスドライバの組込み、
単体の**シェル**、**MAME**で起動できる**XDF**フロッピーディスクイメージ作成ツールが含まれます。

**Fuman68kは開発中です。ご利用は自己責任でお願いします。**
不具合により、動作停止、データ消失、ディスクイメージの破損が起きる可能性があります。
データをバックアップし、ディスクイメージのコピーを使ってください。
本ソフトウェアは無保証で提供します。詳細は[LICENSE](LICENSE)を参照してください。

![Fuman68k 0.01起動画面](docs/images/boot.png)

MAME上でのFuman68k 0.01の起動画面（MC68000、10MHz、RAM 12MiB）。

## ビルド

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。Dockerは不要です。
必要パッケージとSDKの導入、ソース取得、ディスク生成の全手順は
[ビルドガイド](docs/BUILD.ja.md)（[English](docs/BUILD.md)）を参照してください。

SDKはelf2x68k **20260602**（GCC 13.4.0、binutils 2.44、Newlib 4.5.0.20241231）を使います。
ホスト側テストは任意で、追加パッケージが必要です。

生成される`build/fuman68k.xdf`には、Fuman68k、SHELL 0.7.0、`BIN/CANNA.X`、`BIN/KCONV.X`、
標準の日本語変換辞書とライセンス文書が入ります。
これらは1,261,568バイトのXDF 1枚に収まります。
ビルドにHuman68kのシステムディスク、ROM、エミュレーター、親リポジトリは不要です。
実行用のfirmwareは別途取得してください。詳細は[ビルドガイド](docs/BUILD.ja.md)を参照してください。

SDKと固定版Cannaソースは外部のビルド依存です。
標準ビルドはCannaを公式リリースから取得し、チェックサムを検証します。
この版では、他のOSやCPUアーキテクチャ向けのビルド手順は提供していません。

## 自作アプリの起動ディスクを作る

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

MC68000対応のHuman68k HU形式`.X`を、ASCIIの8.3ファイル名で用意してください。
独自のディスク作成ツールで、現在のFumanカーネルと実行ファイルを格納します。
アプリ自体のライセンスは別です。[ライセンスの区分](THIRD_PARTY.md)を参照してください。

## 起動設定

起動時にデバイスドライバを組み込むには、起動ドライブのルートに`CONFIG.SYS`を置き、
`DEVICE=`で1行に1つずつ指定します。

```ini
; ドライバ名は例です。対応するドライバを別途用意してください。
DEVICE=MYDRV.SYS
```

ドライバ本体もディスクに置いてください。`MYDRV.SYS`は説明用の名前で、同梱していません。
必要な引数は、ドライバの説明に従ってファイル名の後ろへ記述します。
現在のDEVICE読込みはHuman68kのHU形式に対応し、raw形式には対応していません。
すべてのHuman68k用ドライバやCONFIG.SYSの全指定の互換性を保証するものではありません。
ドライバを組み込まない場合は、CONFIG.SYSを置く必要はありません。

対話SHELLの起動時には、存在する場合に`A:\AUTOEXEC.SH`を実行します。
SHELLスクリプトの文法を使い、PATH、環境変数、作業ディレクトリの変更はプロンプトへ引き継ぎます。
具体例とディスクへの格納方法は[SHELLの使い方](docs/shell.md)を参照してください。
CONFIG.SYSのドライバ初期化は、この起動スクリプトより前に行います。
`PROCESS=8 2 1`で、公開タスクDOSコールを使うバックグラウンド処理を有効にできます。
[設定方法と制限](docs/tasks.md)を参照してください。

## 日本語入力

標準ディスクには`A:\BIN\CANNA.X`が入っています。SHELLから次のように起動します。

```text
A:\BIN\CANNA.X
```

`nihongo`などをローマ字で入力し、候補番号を選んでEnterを押します。
文章を文節ごとに変換することもできます。`n`/`p`で候補ページを移動し、`q`でその行を取り消します。
ローマ字入力待ちで`:q`を入力すると終了します。
確定した文章をShift-JISで保存する場合は、まだ存在しないファイル名を指定します。

```text
A:\BIN\CANNA.X -o JAPAN.TXT
```

起動時に日本語入力画面を自動で開くには、`A:\AUTOEXEC.SH`へ次の1行を追加します。

```text
A:\BIN\CANNA.X
```

CANNA.Xの実行中は起動スクリプトが待機します。ローマ字入力待ちで`:q`を入力すると
CANNA.Xを終了し、残りの起動コマンドを実行してSHELLのプロンプトへ進みます。
これは単体の日本語入力コマンドを自動起動する設定です。

Cannaの標準辞書データは約715KiBです。
コマンド、OS、SHELL、辞書、必要なライセンス文書を同じ標準XDFに格納できます。
CONFIG.SYSへのドライバ登録は不要です。
現段階では単体で日本語を入力・保存する機能で、VimやSHELLなどへの直接入力には対応していません。
学習機能は現在無効です。詳細は[Cannaガイド](docs/canna.md)を参照してください。

## ファイルの文字コード変換

`A:\BIN\KCONV.X`で、Shift-JIS・EUC-JP・UTF-8の内容を相互変換できます。

```text
A:\BIN\KCONV.X -f sjis -t utf8 B:\EDIT.TXT B:\UTF8.TXT
A:\BIN\KCONV.X -f utf8 -t sjis B:\UTF8.TXT B:\EDIT2.TXT
```

各文字コードには`sjis`、`euc`、`utf8`を明示します。出力先は新しいファイルに限り、
不正な入力や変換先で表せない文字はエラーにします。入力、改行、半角カナは保持し、
先頭のUTF-8 BOMは除去します。作業用のテキストは別のディスクへ置いてください。
[対応範囲・ライセンス・詳細](docs/kconv.md)も参照してください。

## 対象範囲

ソースにはOS、単体SHELL、Canna接続部分、独自のディスク作成ツールとホスト側テストが含まれます。
SHELLは基本コマンドと、変数・引数・if/for・終了状態を扱う限定的なスクリプトに対応します。
[SHELLの使い方](docs/shell.md)と[現在の制約](docs/LIMITATIONS.md)を参照してください。

GCC、make、Vim、MicroPython、SX-WINDOW、Human68k、firmwareは**同梱していません**。

## ライセンス

独自のFuman68k OS、SHELL、ツールは**MIT**です。[LICENSE](LICENSE)を参照してください。
Canna、Pubdic+辞書、外部SDKのruntimeは元のライセンスを維持します。
[THIRD_PARTY.md](THIRD_PARTY.md)と[ライセンス文書一覧](LICENSES/index.md)を参照してください。
本プロジェクトはシャープやHuman68kの権利者との提携・推奨を示すものではありません。
