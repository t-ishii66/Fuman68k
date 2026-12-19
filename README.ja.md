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

MAME上でのFuman68k 0.01の起動画面（MC68000、10MHz、RAM 2MiB）。

本書は開発中の現行版を説明しています。将来の版では、実装・仕様・操作方法・ビルド手順が本書の記載から変更される可能性があります。

## ドキュメント一覧

各話題の手順・仕様・制限・ライセンス説明は、次の日本語文書にまとめています。
英語版はページ冒頭の言語切替リンクから参照できます。

| 文書 | 内容 |
| --- | --- |
| [ビルドと起動](docs/BUILD.ja.md) | Ubuntu・SDKの準備、XDF生成と起動 |
| [ツール入りXDF](docs/XDF-GUIDE.ja.md) | コマンド追加、ディスク構成と起動設定 |
| [SHELL](docs/shell.ja.md) | コマンド、環境変数、AUTOEXEC.SHとスクリプト |
| [バックグラウンド処理](docs/tasks.ja.md) | PROCESS設定、タスクAPIと制限 |
| [FX-WINDOW](docs/fx-window.ja.md) | 実験版16階調グレーGUI、2端末、クリップボード、Filesブラウザー |
| [SASI/SCSI転送試験](docs/storage.ja.md) | 実験版のCONFIG.SYS用読取り専用SCSIドライバ、SASI転送と試験媒体 |
| [Cannaと日本語入力](docs/canna.ja.md) | 導入、FEP、Vim、診断、配布条件 |
| [C開発環境（参考）](docs/DEVTOOLS.ja.md) | 公開資材のみでは再現不可。現ツール一式は通知込みのXDF 2枚に収容不可。配置・Hello World・ライセンス |
| [互換性と制限](docs/LIMITATIONS.ja.md) | 対応範囲と未対応事項 |
| [変更履歴](CHANGELOG.ja.md) | 版ごとの変更 |
| [外部コンポーネントとライセンス](THIRD_PARTY.ja.md) | Fuman・SDK等の条件と原文への案内 |

## ビルド

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。Dockerは不要です。
必要パッケージとSDKの導入、ソース取得、ディスク生成の全手順は
[ビルドガイド](docs/BUILD.ja.md)を参照してください。

SDKはelf2x68k **20260602**（GCC 13.4.0、binutils 2.44、Newlib 4.5.0.20241231）を使います。
ホスト側テストは任意で、追加パッケージが必要です。

標準の出力`build/fuman68k.xdf`は、Aドライブ用のXDF 1枚です。
Fuman68k、SHELL、外部コマンド`BIN/LS.X`・`BIN/CAT.X`・`BIN/VIM.X`、
Vimのヘルプと設定、ファイル操作用の`CP.X`・`MV.X`・`RM.X`・`MKDIR.X`・`RMDIR.X`、
[Human68k形式のコマンド](docs/shell.ja.md#human68k形式のコマンド)、ライセンス文書が入ります。Cannaは任意で、既定では入りません。

SDKと版を固定した公開Vimソースは外部のビルド依存です。
ビルド時にVimソースを取得・検証し、エディタを再ビルドします。
Human68kのシステムディスク、ROM、エミュレーター、親リポジトリは不要です。
エミュレーターでの実行には別途firmwareが必要です。
他のOSやCPUアーキテクチャ向けのビルド手順は、この版では提供していません。

日本語入力を追加する場合は`make WITH_CANNA=1 OUTPUT=build/canna.xdf`を使います。
起動用Aディスク`build/canna.xdf`と辞書用Bディスク`build/canna-ime.xdf`を生成します。
Cannaの使用中はBディスクも挿入してください。
必要パッケージと詳しいコマンドは[ビルドガイド](docs/BUILD.ja.md)を参照してください。

## 自作アプリの起動ディスクを作る

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

MC68000対応のHuman68k HU形式`.X`を、ASCIIの8.3ファイル名で用意してください。
独自のディスク作成ツールで、現在のFumanカーネルと実行ファイルを格納します。
アプリ自体のライセンスは別です。[ライセンスの区分](THIRD_PARTY.ja.md)を参照してください。

アプリが終了すると、SHELL.Xとは別の復旧用モニター`Fuman68k>`へ入ります。
[コマンドと実行範囲](docs/shell.ja.md#recovery-monitor)を参照してください。

## コマンドや開発ツールを使えるディスクを作る

標準ディスクで、ファイル一覧・内容表示・編集を行えます。

```sh
ls BIN
ls -lF BIN
cat LICENSES/FUMAN.TXT
vim NOTES.TXT
```

[ツール入りXDFの作成手順](docs/XDF-GUIDE.ja.md)に、最小構成の配置、
任意のCanna用A/Bディスク、コマンド追加、AUTOEXEC.SHの設定をまとめています。
ゲスト上のGCC・makeは別の開発ツールで、標準ビルドでは導入しません。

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
具体例とディスクへの格納方法は[SHELLの使い方](docs/shell.ja.md)を参照してください。
CONFIG.SYSのドライバ初期化は、この起動スクリプトより前に行います。
`PROCESS=8 2 1`で、公開タスクDOSコールを使うバックグラウンド処理を有効にできます。
[設定方法と制限](docs/tasks.ja.md)を参照してください。

## 日本語入力

任意のCanna構成では、変換コマンドをA、辞書をBに配置します。試験的な常駐FEPで
SHELLやVimに日本語を入力でき、基本の切替キーは**Ctrl+Space**です。
導入、起動時の自動常駐、操作、Vim設定、診断、制限とライセンスは
[Cannaと日本語入力](docs/canna.ja.md)にまとめています。

## 実験版FX-WINDOW

[FX-WINDOWのビルド手順](docs/fx-window.ja.md)を用意しています。
16階調グレーのピクセルGUIで、独立した2つのSHELL、テキストのコピー＆ペースト、
Filesブラウザーと、任意のCanna日本語入力を利用できます。
起動ディスクにLS・CAT・Vimが入ります。別のVimディスクを用意せず、
端末内で`vim NOTES.TXT`を実行できます。
導入・操作方法・確認済みの構成・現在の制限は手順書を参照してください。
既定のコンソールとは別の任意ビルドです。

## 対象範囲

ソースにはOS、単体SHELL、Canna接続部分、独自のディスク作成ツールとホスト側テストが含まれます。
SHELLは基本コマンドと、変数・引数・if/for・終了状態を扱う限定的なスクリプトに対応します。
[SHELLの使い方](docs/shell.ja.md)と[現在の制約](docs/LIMITATIONS.ja.md)を参照してください。

GCC、make、MicroPython、SX-WINDOW、Human68k、firmwareは**同梱していません**。
Vim3は標準のコマンド用ディスクを生成するときに公開ソースから再ビルドします。

## ライセンス

独自のOS・SHELL・ツールはMITです。原文は[LICENSE](LICENSE)を参照してください。
Vim3・Canna・辞書・SDK・別途用意するツールには、それぞれの条件が適用されます。
[外部コンポーネントとライセンス](THIRD_PARTY.ja.md)から、各話題の詳細と原文を参照できます。
SharpおよびHuman68kの権利者による公式プロジェクトではありません。
