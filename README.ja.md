---
title: "Fuman68k — Human68k互換を目指すX68000用フリーDOS"
description: "Fuman68kは、Human68kの公開DOS ABIとの互換を目指す、X680x0 / X68000Z用の独立実装OSです。MITライセンス。開発中の版です。"
keywords: "Fuman68k, Human68k, Human68k互換, X68000, X680x0, X68000Z, シャープ, MC68000, 68000, OS, 自作OS, DOS, DOSコール, IOCS, CONFIG.SYS, デバイスドライバ, シェル, XDF, フロッピーディスクイメージ, MAME, レトロPC, elf2x68k, クロス開発, オープンソース, MIT"
lang: ja
---

# Fuman68k 0.01（開発中）

[English](README.md)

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

## ドキュメント一覧

まず起動するには**ビルドガイド**、コマンドを追加するには**ツール入りXDF**、
Fuman上でC言語をコンパイルするには**開発ツールとHello World**を参照してください。
GCC・make・Vimなどの外部ツールは別途用意します。ゲスト開発環境は、改変版ツールの公開再現手段が
まだない参考構成です。必要な資材とライセンス表示を各手順で説明します。
「—」は独立した日本語版がない文書です。

| 文書でわかること | English | 日本語 |
| --- | --- | --- |
| **ビルドと起動** — Ubuntu環境、SDK、ソース取得、XDF生成と起動 | [Build guide](docs/BUILD.md) | [ビルドガイド](docs/BUILD.ja.md) |
| **コマンド入りディスク** — LS.X・VIM.Xの追加、Cannaあり／なし、A/Bディスク構成 | [XDF recipes](docs/XDF-GUIDE.md) | [ツール入りXDF](docs/XDF-GUIDE.ja.md) |
| **C言語の開発環境** — GCC.X・MAKE.X、ヘッダ・ライブラリ、Hello WorldとMakefile | [Development tools](docs/DEVTOOLS.md) | [開発ツールとHello World](docs/DEVTOOLS.ja.md) |
| **SHELLの操作** — コマンド、環境変数、スクリプト、AUTOEXEC.SH | [Shell reference](docs/shell.md) | — |
| **バックグラウンド処理** — CONFIG.SYSのPROCESS指定、タスクAPIと制限 | [Task reference](docs/tasks.md) | — |
| **日本語入力** — Canna、Ctrl+Space、常駐FEP、Vim設定、Shift-JIS | [Canna guide](docs/canna.md) | [Cannaガイド](docs/canna.ja.md) |
| **互換性と制限** — 現在対応している範囲と未対応事項 | [Known limitations](docs/LIMITATIONS.md) | — |
| **版ごとの変更** — 公開版の変更内容 | [Changelog](CHANGELOG.md) | — |
| **ライセンスの区分** — 独自コードと外部依存、再配布時の扱い | [Third-party components](THIRD_PARTY.md) | — |
| **ライセンス文書一覧** — SDK・runtimeの表示とライセンス原文 | [Notice index](LICENSES/index.md) | — |
| **Canna・辞書の条件** — 配布時に保持する許諾条項と表示 | [Canna terms](LICENSES/CANNA.md) | [日本語併記](LICENSES/CANNA.md) |
| **開発ツールの条件** — GCC・make・Vimと関連ツールのライセンス | [Tool terms](LICENSES/DEVTOOLS.md) | [日本語併記](LICENSES/DEVTOOLS.md) |
| **Fumanのライセンス** — 独自のOS・SHELL・ツールに適用するMIT条項 | [MIT license](LICENSE) | — |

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

アプリが終了すると、SHELL.Xではなく復旧用モニター`Fuman68k>`へ入ります。
モニターの`RUN`や実行ファイル名の入力は、起動アプリを再実行します。
通常のSHELLで子プロセスを実行する操作とは異なります。アプリ終了後も対話コマンドを使う場合は、
通常のSHELL入りディスクを使ってください。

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
引き継いだ環境変数は`set`または`set NAME`で確認できます。
具体例とディスクへの格納方法は[SHELLの使い方](docs/shell.md)を参照してください。
CONFIG.SYSのドライバ初期化は、この起動スクリプトより前に行います。
`PROCESS=8 2 1`で、公開タスクDOSコールを使うバックグラウンド処理を有効にできます。
[設定方法と制限](docs/tasks.md)を参照してください。

## 日本語入力

標準ディスクにはCannaの変換コマンドと辞書が入ります。
試験的な常駐FEPを有効にすると、SHELLや対応するVimで日本語入力を使えます。
日本語ON/OFFの暫定的な基本操作は**Ctrl+Space**、確定文字の文字コードはShift-JISです。
ディスクへの格納だけでは自動常駐せず、CONFIG.SYSのPROCESS指定と
`A:\BIN\CANNA.X --install`（AUTOEXEC.SHでの自動実行も可）が必要です。

標準のCannaを起動時から常駐させるディスクは、Ubuntu側で次のように作れます。

```sh
make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf
```

CONFIG.SYSとAUTOEXEC.SHを自分で設定する場合はUbuntu側で作り、[起動設定入りXDFの手順](docs/XDF-GUIDE.ja.md#startup)で
新しいイメージへ格納してください。標準ディスクにはエディターやSHELLのリダイレクトがなく、
Fuman内だけでこれらのファイルを作る手段はありません。編集済みディスクを保持するため、別の出力名を使います。

導入・操作・Vimの設定・単体変換・制限は[Cannaの日本語ガイド](docs/canna.ja.md)、
Cannaあり／なしのXDF作成は[ツール入りXDFの手順](docs/XDF-GUIDE.ja.md)を参照してください。
ライセンスは[Canna・辞書の条件](LICENSES/CANNA.md)にまとめています。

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
