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

本書は開発中の現行版を説明しています。将来の版では、実装・仕様・操作方法・ビルド手順が本書の記載から変更される可能性があります。

## ビルド

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。Dockerは不要です。
必要パッケージとSDKの導入、ソース取得、ディスク生成の全手順は
[ビルドガイド](docs/BUILD.ja.md)（[English](docs/BUILD.md)）を参照してください。

SDKはelf2x68k **20260602**（GCC 13.4.0、binutils 2.44、Newlib 4.5.0.20241231）を使います。
ホスト側テストは任意で、追加パッケージが必要です。

生成される`build/fuman68k.xdf`には、Fuman68k、SHELL 0.7.0、`BIN/CANNA.X`、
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

## コマンドや開発ツールを使えるディスクを作る

[ツール入りXDFの作成手順](docs/XDF-GUIDE.ja.md)では、LS.X・CAT.X・VIM.Xなどを
BINへ追加する方法、Cannaあり／なし、AUTOEXEC.SHの設定、開発環境をA/Bの2枚へ分ける方法を説明します。
外部ツールは別途用意します。標準の`make`では自動導入されません。
CANNA.Xがディスクに入っていても、FEPは自動常駐しません。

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

標準ディスクには`A:\BIN\CANNA.X`と標準辞書が入っています。
従来の単体変換コマンドも利用できます。

```text
A:\BIN\CANNA.X
A:\BIN\CANNA.X -o JAPAN.TXT
```

`nihongo`などをローマ字で入力し、候補番号で選択します。`:q`で終了します。
出力先は新しいファイルに限り、確定した文章をShift-JISで保存します。

**試験的なDOSコンソールFEP**を常駐させ、SHELLやアプリケーションの入力にも使えます。
`A:\CONFIG.SYS`を次の内容にして再起動します。

```text
PROCESS=8 2 1
```

SHELLから次を実行するか、同じ1行を`A:\AUTOEXEC.SH`へ追加します。

```text
A:\BIN\CANNA.X --install
```

組込み後はSHELLへ戻ります。`A:\BIN\CANNA.X --status`で常駐状態を確認できます。
日本語ON/OFFは、暫定的な基本操作として**Ctrl+Space**を使います。
`Ctrl+\`（JISキーボードでは`Ctrl+¥`）も代替として使えます。
HELPキーでも切り替えられます。MPX68KではSystem → Key Remapping → F11 → Helpに設定し、
F11（必要ならFn+F11）を押します。FEP常駐中はHELPを切替用に予約します。
ローマ字を入力し、Spaceで変換・次候補、Enterで確定します。
確定のEnterは改行を送りません。もう一度Enterを押すと行を送信します。
Escは候補から読みに戻り、次のEscで読みを取り消します。
未確定文字が空ならFEPをOFFにしてEscをアプリケーションへ渡します。

現在のX68000用Vim3では、**日本語を入力する前に**`:set kt=1`を実行し、
Shift-JISの処理を初期化してください。8.3形式のディスクでは
`:set nobackup nowritebackup`で非対応のバックアップ名を使わないようにできます。
`AUTOEXEC.SH`へ次の行を追加すれば、これらの設定を起動時に指定できます。

```sh
export VIMINIT='set kt=1 nobackup nowritebackup'
```

VimではInsertモードへ入ってからFEPをONにし、Normalモードへ戻る前にOFFにします。
未確定文字が空の状態でEscを押しても、OFFにしてNormalモードへ戻れます。
DOS入力の利用者が別の前景プロセスへ切り替わると、未確定文字をリセットし、OFFに戻します。
SHELLへ戻って`A:\BIN\CANNA.X --remove`を実行すると常駐を解除できます。
未確定・未配送の入力は破棄します。解除後は再起動せずに再導入できます。

MC68000の2MiB・12MiB環境で、SHELLと現在のnative Vim3による短い日本語の入力・保存を試験しています。
大きな文書の編集や他の常駐プログラムとの併用には、追加の空きメモリが必要です。
Vimの互換対象は現在のnative Vim3ビルド（277,386bytes）に限り、任意のVim版を保証しません。
IOCS直接入力、Human68k標準FEP制御、FX-WINDOW連携、学習には対応していません。
標準辞書は約715KiBです。XDFの残容量はビルド内容によって変わり、作成時に表示します。
詳細は[Cannaガイド](docs/canna.md)を参照してください。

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

CannaはCanna Project／NECの許諾条項、Pubdic+辞書は独自の許諾条項に従います。
FumanのMITへの変更は行いません。配布時に保持する表示と原文は
[Canna・辞書のライセンス](LICENSES/CANNA.md)を参照してください。

GCC.X・MAKE.X・Vimを使う構成とHello WorldのCソース・Makefileは
[開発ツール入りXDFの手順](docs/DEVTOOLS.ja.md)、各componentの条件は
[開発ツールのライセンス](LICENSES/DEVTOOLS.md)を参照してください。ツールは別途用意します。
