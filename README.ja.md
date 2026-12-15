---
title: "Fuman68k — Human68k互換を目指すX68000用フリーDOS"
description: "Fuman68kは、Human68kの公開DOS ABIとの互換を目指す、X680x0 / X68000Z用の独立実装OSです。MITライセンス。開発中の版です。"
keywords: "Fuman68k, Human68k, Human68k互換, X68000, X680x0, X68000Z, シャープ, MC68000, 68000, OS, 自作OS, DOS, DOSコール, IOCS, CONFIG.SYS, デバイスドライバ, シェル, XDF, フロッピーディスクイメージ, MAME, レトロPC, elf2x68k, クロス開発, オープンソース, MIT"
lang: ja
---

# Fuman68k 0.01（開発中）

Free Disk Operating System inspired by Human68k。
Human68kの公開DOS ABIとの互換を目指す独立実装OSです。完全互換版ではありません。

<!-- SEO intro added by setup-github-pages; review and adjust -->

Human68kのシステムディスクを使わずに**X68000用の自作プログラムを起動**したい人や、
**Human68k互換のDOS**を**MC68000**向けにどう実装するかを知りたい人向けのOSです。
ソースには、カーネル、**DOSコール**、**CONFIG.SYS**によるデバイスドライバの組み込み、
単体の**シェル**、**MAME**で起動できる**XDF**フロッピーディスクイメージの作成ツールが含まれます。

<!-- /SEO intro -->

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

## 起動設定

起動時にデバイスドライバを組み込むには、起動ドライブのルートに`CONFIG.SYS`を置き、
`DEVICE=`で1行に1つずつ指定します。

```ini
; ドライバ名は例です。対応するドライバを別途用意してください。
DEVICE=MYDRV.SYS
```

ドライバ本体もディスクに置いてください。`MYDRV.SYS`は説明用の名前で、同梱していません。
必要な引数は、ドライバの説明に従ってファイル名の後ろへ記述します。
現在のDEVICE読込はHuman68kのHU形式のドライバに対応し、raw形式には対応していません。
すべてのHuman68k用ドライバやCONFIG.SYSの全指定の互換性を保証するものではありません。
ドライバを組み込まない場合は、CONFIG.SYSを置く必要はありません。

対話SHELLの起動時には、存在する場合に`A:\AUTOEXEC.SH`を実行します。
通常のスクリプトと同じ文法で、設定はその後の対話操作へ引き継ぎます。
CONFIG.SYSのドライバ初期化は、この起動スクリプトより前に行います。
`PROCESS=8 2 1`で、公開タスクDOSコールを使うバックグラウンド処理を有効にできます。
[設定方法と制限](docs/tasks.md)を参照してください。
具体例とディスクへの格納方法は[SHELLの使い方](docs/shell.md)を参照してください。

詳細は[英語README](README.md)、[ビルド方法](docs/BUILD.md)、
[SHELLの使い方](docs/shell.md)、[制約](docs/LIMITATIONS.md)を参照してください。
