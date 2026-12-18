# ゲストツールとC開発環境の参考構成

[English](DEVTOOLS.md)。本書は開発版の構成例です。将来、実装・操作・手順は変わる可能性があります。

この文書の目次：

- [範囲と必要な資材](#inputs)
- [容量の制約](#capacity)
- [配置とビルドの参考例](#host)
- [Hello World](#hello)
- [ライセンスと配布](#licenses)
- [原文・出自](#sources)

<a id="inputs"></a>

## この手順の範囲

標準の`make`で、SHELL.Xと外部コマンド`A:\BIN\LS.X`・`CAT.X`・`VIM.X`を
備えたAディスクを作成します。LSとCATは独自のMITプログラムです。
Vimは公開されているVim 3.0とx68.7移植ソースをハッシュ検証し、UbuntuのSDKで再ビルドします。
既成のエディター実行ファイルは使用しません。[Ubuntuの準備](BUILD.ja.md)を参照してください。

`ls BIN`、`ls -lF BIN`、`cat FILE`、`vim FILE`を使用できます。
Vimの`:help`は`A:\BIN\VIM.HLP`を読み、`:wq`で保存終了します。
コンソールとFX端末の設定は自動選択し、指定済みの`VIMINIT`は保持します。
この旧版はShift-JIS/EUCの日本語テキスト向けで、現行のUTF-8版Vimではありません。

生成する`build/optional/vim/package/`にはBINのファイルとLICENSESの原通知が入ります。
`build/optional/vim/source.tar.gz`には完全な準備済みソース、移植原差分、接続コード、
`REBUILD.py`を収録し、`BUILD.json`には入力ハッシュ・変更・SDK・ビルドコマンドを記録します。
エディター入りイメージを配布する場合は、これらのホスト側資材も添えてください。
ソースアーカイブを展開し、対応するSDKをPATHに入れて`python3 REBUILD.py`を実行すると、
ネットワーク取得なしで再ビルドできます。別途取得したハッシュ一致のアーカイブは
`VIM_ARCHIVE`・`VIM_PORT_ARCHIVE`で指定できます。

**以下のGCC・make構成は引き続き参考テンプレートです。** 改変版コンパイラー・makeと
完全な対応移植ソース・ビルド手順を揃えた公開再現キットは、まだありません。
標準の`make`はGCC.X・MAKE.Xを取得・導入しません。Ubuntuの`m68k-xelf-gcc`は
ホスト用であり、Fuman上で実行するGCC.Xとは別です。上流へのリンクは出自を示すもので、
改変済みゲストツールの取得手順ではありません。[基本的なXDF作成](XDF-GUIDE.ja.md)も参照してください。

## 必要なツールと配置例

小さなCプログラム向けの参考構成は、GCC 1.30 Tool#2 patchlevel 8由来のドライバー/CPP、
GCC 1.42由来のCC1、GNU make 3.79 human68k-1.4由来の移植版、
X68000用Vim3、HAS060X 2.0.3、HLKX 1.1.0、PD LIBC 1.1.32と対応LIBGNUです。
GCC・makeには対応する移植変更が必要です。Vimは前述の標準公開ソースビルドで用意します。
版や実行時依存を確認せず、名前だけ同じファイルで置換しないでください。

| パス | 入れるもの |
| --- | --- |
| `A:\SHELL.X` | Fumanのシェル（作成ツールが格納） |
| `A:\BIN` | 標準の`LS.X`・`CAT.X`・`VIM.X`と、参考構成の`GCC_CPP.X`・`GCC_CC1.X`・`MAKE.X` |
| `B:\BIN` | `GCC.X`・`HAS060X.X`・`HLKX.R` |
| `B:\INCLUDE` | 選定したLIBCに対応するヘッダーとアセンブラー定義 |
| `B:\LIB` | 対応する`LIBC.A`（CRTを含む）・`LIBGNU.A` |
| `B:\WORK\HELLO` | `HELLO.C`・`MAKEFILE`、生成される`HELLO.X` |
| `B:\TMP` | コンパイラーの一時領域 |
| 各ディスクの`LICENSES` | そのディスクのツール・ランタイムの原通知 |

GCC.Xだけではコンパイルできません。CPP・CC1・アセンブラー・リンカー・CRT・
ヘッダー・ライブラリまで必要です。MC68000向けの通常のCを対象とし、C++、POSIX/Linux API、
任意のX68000グラフィックライブラリを揃える手順ではありません。

<a id="capacity"></a>

## 容量と利用できる範囲

以下の完全な参考ツール一式は、**通知文書を含む現在の2枚のXDFには収まりません**。
参考構成のAは通知追加前でも空き約1KiBしかなく、作成ツールが自動追加するFuman・SDKの
基本通知だけで容量不足になります。Cannaとこのコンパイラー一式をA/Bの2枚で同時に
使う構成も成立しません。[Canna＋Vimの2枚構成](canna.ja.md#editing-disks)は編集用です。

このリポジトリは、上記ツール一式を公開資材だけから再現し、必要な通知も含めて
2枚へ収める手順をまだ提供していません。次の配置・コマンドは、**必要な通知を含めて
容量内に収まる代替ツール構成を別途用意した場合の参考テンプレート**です。
そのまま実行できる配布済み開発キットの導入手順ではありません。
基本通知の自動追加を無効にして容量を回避する機能はありません。

<a id="host"></a>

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
cp -a "$HOME/fuman-devkit/include/." build/dev-b/INCLUDE/
cp "$HOME/fuman-devkit/lib/LIBC.A" build/dev-b/LIB/
cp "$HOME/fuman-devkit/lib/LIBGNU.A" build/dev-b/LIB/
cp -a examples/hello/. build/dev-b/WORK/HELLO/
cp -a "$HOME/fuman-devkit/notices/a/." build/dev-a/LICENSES/
cp -a "$HOME/fuman-devkit/notices/b/." build/dev-b/LICENSES/
```

`notices/a`・`notices/b`には、そのディスクに入れるツールとリンク済みランタイムの原通知を
8.3形式の名前で用意します。Fuman・SDKの通知も[XDF手順](XDF-GUIDE.ja.md)の例に従って残します。
対応ソース・差分・ビルド手順・必要な原アーカイブに加え、完全な通知文書一式も、
配布する場合はXDFと一緒のホスト側配布物へ含めます。ディスク内の基本通知を省く機能はありません。詳しくは[開発ツールのライセンス](#licenses)。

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
[日本語編集用のディスク](canna.ja.md#editing-disks)を別に用意してください。

<a id="hello"></a>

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

レシピ行の先頭は空白ではなく**TAB**です。掲載ファイルはTAB入りなのでコピーして使えます。
この例の暗黙ルール抑制を、暗黙ルールが必要な別プロジェクトへ無条件に移さないでください。
選定した旧makeでは`-B`を使わず、必要なら`make -W HELLO.C`で再ビルドします。

編集は`vim HELLO.C`、保存終了は`:wq`です（上記のnative Vim3向け）。
その後にmakeし、生成物を再実行します。SHELLの一般的なパイプ・リダイレクト等には対応していません。
lookup errorならPATHと外部.X、STDIO.H未検出ならinclude、リンク失敗ならLIBC/CRT/LIBGNUと
アセンブラー・リンカーを確認してください。ライブラリのABIが合わないものを混ぜないでください。

サンプルのHELLO.C・MAKEFILEはFumanのMITライセンスです。
コンパイラー等の配布条件と、生成物へリンクされるライブラリの条件は別に確認します。

<a id="licenses"></a>

## ライセンスと再配布

開発ツール入りXDFは、Fumanのビルド時に別途用意したプログラムを組み合わせる構成です。
ツールをFumanのMITへ変更するものではありません。ここで説明する版以外は、その版の原文を確認してください。
ビルド時に自分で取得する形でも、生成したXDFを他者へ配布するなら各ツールの配布条件が適用されます。

| 構成要素 | 対象とする版・条件 | XDF／配布物に残すもの |
| --- | --- | --- |
| Fuman・SHELL・LS・CAT・Vim接続コード・Hello World例 | MIT | LICENSE、著作権・許諾文 |
| GCC ドライバー/CPP | GCC 1.30 Tool#2／gcc1p p8由来の移植版。GPL-2.0-or-laterの組合せ | COPYING、各ソースの表示、対応する完全な移植ソース・差分・ビルド手順 |
| GCC CC1 | GCC 1.42由来。GNU GPL（原ソースの版指定とCOPYINGを保持） | 対応ソース・生成ソースの再生成手順・移植差分・COPYING |
| GNU make | 3.79 human68k-1.4由来。GPL、付属glob等には個別のLGPL条項もある | COPYING・COPYING.LIB等、変更した部分を含む対応ソース・ビルド手順 |
| Vim3 | Vim 3.0／x68.7由来。原uganda.txtのpublic-domain表記と各ソース・移植文書 | uganda.txt、作者・移植者の文書、リンクruntimeの通知。現行Vimの条件へ置き換えない |
| HAS060X | 2.0.3。HAS060の配布規定を引き継ぐ独自条件 | 原版・改造版の説明と必要な原アーカイブ。MIT/GPLと決めつけない |
| HLKX | 1.1.0。原HLKの配布規定を引き継ぐ独自条件 | 原文・アーカイブ中の必要ファイルを保持。営利目的の配布不可、配布経費は可という条件に注意 |
| PD LIBC／CRT／ヘッダー | Project LIBC 1.1.32。原文のPDS宣言 | 採用版のREADME・各ファイルの表示。追加ファイルの別条件も確認 |
| p8 LIBGNU | GPL-2.0-or-laterと、その版に付属するランタイムリンク例外 | COPYING、libgccの原READMEと例外文・対応ソース。現行GCCの例外文で置き換えない |
| 補助ヘッダーを追加する場合 | 例：kg68k/cheadersは0BSD | その版の原通知と追加ファイルの条件 |
| ツールへリンクしたSDKランタイム | elf2x68k BSD系、Newlib各条項、GCC runtime GPL＋適用例外 | 実際にリンクした版の通知。Ubuntu用SDKと旧ゲストLIBGNUを混同しない |
| Cannaを追加する場合 | Canna Project／NEC、Pubdic+等 | [Cannaの原通知と条件](canna.ja.md#licenses) |

GNUツールの実行ファイルを配布するときは、ライセンス名だけを書くのでは足りません。
採用ライセンスの方法に従い、対応するソース・変更・ビルド用資材も提供します。
この構成ではXDFと一緒にソース一式を添える方式を基本とし、別版の上流ソースへのリンクだけを
「対応ソース」の代わりにはしません。完全な通知・対応ソース・必要な原アーカイブを
XDFと一緒にホスト側の配布アーカイブへまとめます。作成ツールは各ディスクへ
Fuman・選定SDKの基本通知を自動追加します。この機能を無効化して容量を回避する方法はありません。
追加ツール自身が要求する通知の配置も守ってください。

以下の完全な参考ツール一式は、現在の2枚構成では基本通知を追加する空きがありません。
[容量と利用できる範囲](#capacity)を確認し、
配布可能・収容可能なツール構成を別途用意するまで、実行可能な開発キットとは扱わないでください。

ホスト側配布物の例（自分が実際に用意した内容を収録します）:

```text
release/
  dev-a.xdf
  dev-b.xdf
  LICENSES/           # 各構成要素の原文
  SOURCES/           # 実行ファイルに対応するソース・差分・生成手順
  BUILD/             # ビルドスクリプト・版・必要SDKの説明
  ORIGINAL/          # 配布規定上必要な完全な原アーカイブ
  COMPONENTS.TXT     # 版・出自URL・ファイルhash・変更点との対応
```

この表は開発版の参考構成です。全体を無条件の「MIT開発キット」や、商用再配布可能な一式とは扱いません。
特にHLKを含む場合は独自の非営利配布条件が残ります。別のリンカーへ置き換える場合も互換試験が必要です。

HELLO.Cや自作プログラムのソースのライセンスと、使用したコンパイラーのライセンスは別です。
生成されたHELLO.Xについては、リンクされたCRT・LIBC・LIBGNU等の実際の条項と例外を確認してください。
新しいGCC Runtime Library Exceptionを、異なる古いランタイムへ自動適用することはできません。
Vim3の原public-domain表記は、別途リンクされたSDKランタイムまで対象にするものではありません。
PD LIBCのPDS宣言も、任意の追加ファイルへ無条件に適用できません。
この要約は各版の原文に代わるものではありません。

<a id="sources"></a>

## 原文・出自

- [gcc1pのソースとライセンス](https://github.com/kg68k/gcc1p)、[p8版](https://github.com/kg68k/gcc1p/releases/tag/p8)
- [GNU makeの原ソース](https://ftp.gnu.org/gnu/make/) — ゲスト移植版の変更には、それに対応するソースも必要です。
- [Vim 3.0の原ソース](https://ftp.nluug.nl/pub/vim/unix/vim-3.0.tar.gz)と[x68.7移植ソース配布](https://www.vector.co.jp/download/file/x68/writing/fh052129.html) — ビルド時に作者・移植者の原通知を保持し、両アーカイブのハッシュを記録します。
- [HAS060Xの配布条件](https://github.com/kg68k/has060xx#license)
- [HLKXの配布条件](https://github.com/kg68k/hlkx#license)
- [Project LIBCの原ソースとPDS宣言](https://github.com/kg68k/libc-src#license)
- [補助ヘッダーのライセンス](https://github.com/kg68k/cheaders#license)
- [FumanとSDKの構成要素の境界](../THIRD_PARTY.ja.md)
