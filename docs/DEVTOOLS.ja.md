# ゲストC開発環境の参考構成

[English](DEVTOOLS.md)。本書は開発版の構成例です。将来、実装・操作・手順は変わる可能性があります。

## この手順の範囲

**参考構成です。現時点では、公開されているFumanの資材だけでこのゲスト開発環境を再現できません。**
使用した改変版GCC・make・Vimの実行ファイル、完全な対応ソース、ビルド手順の公開配布先は
まだありません。以下のコマンドは、それらに対応するツール一式を別途持つ場合に限る構成例です。
上流ソースの出自は[ライセンス文書](../LICENSES/DEVTOOLS.md#sources)で確認できますが、
そのリンクは使用した改変版を取得する手順ではありません。

Fumanのビルド時に、**別途用意したゲスト用ツール**をディスクへ追加します。
標準の`make`だけではGCC.X・MAKE.X・VIM.Xは取得・導入されません。
このリポジトリには、それらの移植ソース一式や自動取得・再ビルドスクリプトもまだ含まれません。
以下は、後述する容量内に収まる代替ツール構成を持つ場合の参考テンプレートです。
上流の旧バイナリを取得しただけで、同じ移植版・動作になるとは限りません。

Ubuntuの`m68k-xelf-gcc`はFuman自体を作る**ホスト用**、ディスクのGCC.Xは
Fuman上で実行する**ゲスト用**です。別のプログラムです。
[UbuntuとSDKの準備](BUILD.ja.md)・[基本的なXDF作成](XDF-GUIDE.ja.md)を先に確認してください。

## 必要なツールと配置例

小さなCプログラム向けの参考構成は、GCC 1.30 Tool#2 patchlevel 8由来のdriver/CPP、
GCC 1.42由来のCC1、GNU make 3.79 human68k-1.4由来の移植版、
X68000用Vim3、HAS060X 2.0.3、HLKX 1.1.0、PD LIBC 1.1.32と対応LIBGNUです。
ここでいうGCC・make・Vimは、Newlib対応等の移植を施した版を想定しています。
版や実行時依存を確認せず、名前だけ同じファイルで置換しないでください。

| パス | 入れるもの |
| --- | --- |
| `A:\SHELL.X` | Fumanのシェル（作成ツールが格納） |
| `A:\BIN` | `GCC_CPP.X`・`GCC_CC1.X`・`MAKE.X` |
| `B:\BIN` | `GCC.X`・`HAS060X.X`・`HLKX.R`・`VIM.X`、必要ならCAT.X等 |
| `B:\INCLUDE` | 選定したLIBCに対応するヘッダーとアセンブラー定義 |
| `B:\LIB` | 対応する`LIBC.A`（CRTを含む）・`LIBGNU.A` |
| `B:\WORK\HELLO` | `HELLO.C`・`MAKEFILE`、生成される`HELLO.X` |
| `B:\TMP` | コンパイラーの一時領域 |
| 各ディスクの`LICENSES` | そのディスクのツール・ランタイムの原通知 |

GCC.Xだけではコンパイルできません。CPP・CC1・アセンブラー・リンカー・CRT・
ヘッダー・ライブラリまで必要です。MC68000向けの通常のCを対象とし、C++、POSIX/Linux API、
任意のX68000グラフィックライブラリを揃える手順ではありません。

## 容量と利用できる範囲

以下の完全な参考ツール一式は、**通知文書を含む現在の2枚のXDFには収まりません**。
参考構成のAは通知追加前でも空き約1KiBしかなく、作成ツールが自動追加するFuman・SDKの
基本通知だけで容量不足になります。Cannaとこのコンパイラー一式をA/Bの2枚で同時に
使う構成も成立しません。[Canna＋Vimの2枚構成](XDF-GUIDE.ja.md#editing-disks)は編集用です。

このリポジトリは、上記ツール一式を公開資材だけから再現し、必要な通知も含めて
2枚へ収める手順をまだ提供していません。次の配置・コマンドは、**必要な通知を含めて
容量内に収まる代替ツール構成を別途用意した場合の参考テンプレート**です。
そのまま実行できる配布済み開発キットの導入手順ではありません。
基本通知の自動追加を無効にして容量を回避する機能はありません。

## ホスト側の参考テンプレート

収容可能な代替ツール構成を用意した場合に、UbuntuのFumanソースディレクトリで作業します。
C開発はCannaなしの構成として検討してください。
完全なCanna辞書とこの開発ツール一式はA/Bの2枚には収まりません。
日本語編集用のCanna＋Vim構成と、C開発用構成は別に作成します。

```sh
make parts
mkdir -p build/dev-a/BIN build/dev-a/LICENSES
mkdir -p build/dev-b/BIN build/dev-b/INCLUDE build/dev-b/LIB
mkdir -p build/dev-b/WORK/HELLO build/dev-b/TMP build/dev-b/LICENSES
```

`$HOME/fuman-devkit`を、選定済みファイルを置いた場所とする例です。Fumanが配布するディレクトリではありません。

```sh
cp "$HOME/fuman-devkit/bin/GCC_CPP.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/GCC_CC1.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/MAKE.X" build/dev-a/BIN/
cp "$HOME/fuman-devkit/bin/GCC.X" build/dev-b/BIN/
cp "$HOME/fuman-devkit/bin/HAS060X.X" build/dev-b/BIN/
cp "$HOME/fuman-devkit/bin/HLKX.R" build/dev-b/BIN/
cp "$HOME/fuman-devkit/bin/VIM.X" build/dev-b/BIN/
cp -a "$HOME/fuman-devkit/include/." build/dev-b/INCLUDE/
cp "$HOME/fuman-devkit/lib/LIBC.A" build/dev-b/LIB/
cp "$HOME/fuman-devkit/lib/LIBGNU.A" build/dev-b/LIB/
cp -a examples/hello/. build/dev-b/WORK/HELLO/
cp -a "$HOME/fuman-devkit/notices/a/." build/dev-a/LICENSES/
cp -a "$HOME/fuman-devkit/notices/b/." build/dev-b/LICENSES/
```

`notices/a`・`notices/b`には、そのディスクに入れるツールとリンク済みruntimeの原通知を
8.3形式の名前で用意します。Fuman・SDKの通知も[XDF手順](XDF-GUIDE.ja.md)の例に従って残します。
対応ソース・差分・ビルド手順・必要な原アーカイブに加え、完全な通知文書一式も、
配布する場合はXDFと一緒のホスト側配布物へ含めます。ディスク内の基本通知を省く機能はありません。詳しくは[開発ツールのライセンス](../LICENSES/DEVTOOLS.md)。

現在の`--tree`は全階層でASCII 8.3名を要求します。一部のライブラリ配布物にはそれより長い名前があります。
この例には、参照するファイルが8.3内に収まる小さなC用構成を用意してください。
長い名前を機械的に短縮するとincludeやリンクの参照が壊れます。完全なライブラリ配布物を
無条件にそのまま格納できるとは扱わず、非対応名があれば構成・対応する作成方法を見直します。

Aの起動設定を作ります。この環境変数は上記の移植版・配置向けで、他のGCCでは異なる場合があります。

```sh
cat > build/dev-a/AUTOEXEC.SH <<'EOF'
path 'B:\BIN;A:\BIN'
export include='B:\INCLUDE'
export lib='B:\LIB'
export GCC_EXEC_PREFIX='A:\BIN\'
export GCC_AS='B:\BIN\HAS060X.X'
export GCC_LINK=HLKX.R
export TEMP='B:\TMP'
export TMP='B:\TMP'
export temp='B:\TMP'
export MAKE_SHELL='A:\SHELL.X'
export SHELL='A:\SHELL.X'
export VIMINIT='set kt=1 nobackup nowritebackup'
B:
cd B:\WORK\HELLO
EOF
make image WITH_CANNA=0 TREE=build/dev-a OUTPUT=build/dev-a.xdf
make image WITH_CANNA=0 TREE=build/dev-b OUTPUT=build/dev-b.xdf
```

Bにも起動ファイルは入りますが、Aをdrive 0、Bをdrive 1として使います。容量不足はエラーです。
Bには編集ファイル、生成物、一時ファイルの空きを残してください。容量不足を回避するために
必要なライセンス文書やランタイムを削るのではなく、構成を見直します。
この2枚のコンパイラー構成へCannaを追加せず、
[日本語編集用のディスク](XDF-GUIDE.ja.md#editing-disks)を別に用意してください。

## 収容可能な構成でHello Worldを作る

上記条件を満たすツール構成で作成したA/Bの両方を挿入してリセットします。`B:\WORK\HELLO`で次を実行します。

```text
gcc -v
make
HELLO.X
make
```

Hello Worldは`Hello, Fuman68k!`を表示して終了値0を返します。
2回目のmakeはソースを変更していなければ再コンパイル不要になるのが正常です。
10MHzの実機相当ではコンパイルに時間がかかります。ここでは新たな所要時間を保証しません。

同梱の[HELLO.C](../examples/hello/HELLO.C)は次の内容です。

```c
#include <stdio.h>

int main(void)
{
    puts("Hello, Fuman68k!");
    return 0;
}
```

[MAKEFILE](../examples/hello/MAKEFILE)は明示ルールだけを使います。

```make
.SUFFIXES:
MAKEFLAGS += -r
CC = gcc
CFLAGS = -O
HDRDIR = B:/INCLUDE

all: HELLO.X

HELLO.X: HELLO.C MAKEFILE $(HDRDIR)/STDIO.H
	$(CC) $(CFLAGS) -o $@ HELLO.C
```

recipe行の先頭は空白ではなく**TAB**です。掲載ファイルはTAB入りなのでコピーして使えます。
この例の暗黙ルール抑制を、暗黙ルールが必要な別プロジェクトへ無条件に移さないでください。
選定した旧makeでは`-B`を使わず、必要なら`make -W HELLO.C`で再ビルドします。

編集は`vim -n -T builtin_x68k HELLO.C`、保存終了は`:wq`です（上記のnative Vim3向け）。
その後にmakeし、生成物を再実行します。SHELLの一般的なパイプ・リダイレクト等には対応していません。
lookup errorならPATHと外部.X、STDIO.H未検出ならinclude、リンク失敗ならLIBC/CRT/LIBGNUと
アセンブラー・リンカーを確認してください。ライブラリのABIが合わないものを混ぜないでください。

サンプルのHELLO.C・MAKEFILEはFumanのMITライセンスです。
コンパイラー等の配布条件と、生成物へリンクされるライブラリの条件は別に確認します。
