# コマンドを使えるXDFを作る

[English](XDF-GUIDE.md)。[UbuntuとSDKの準備](BUILD.ja.md)を済ませ、Fumanのソースディレクトリで
以下のホスト側コマンドを実行します。ゲスト側コマンドはFuman上で実行します。

本書は開発中の現行版を説明しています。将来の版では、実装・仕様・操作方法・ビルド手順が本書の記載から変更される可能性があります。

## 構成を選ぶ

| 作成方法 | SHELL.X | CANNA.X・辞書 | 外部LS.X・VIM.X・開発ツール |
| --- | --- | --- | --- |
| `make` | 入る | 入る。ただしFEPは自動常駐しない | 入らない |
| `make WITH_CANNA=0 OUTPUT=build/minimal.xdf` | 入る | 入らない | 入らない |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | 代わりにDEMO.Xを起動 | 既定では入らない | 自分で追加したもののみ |
| 以下の`--tree`による作成 | 入る | Cannaパッケージをツリーへコピーした場合のみ | 自分で用意したファイルのみ |

`ls`・`pwd`・`cd`・`echo`・`path`・`help`はシェル内蔵です。
現在ディレクトリの`ls -l`・`ls -F`・`ls -lF`もLS.Xなしで使えます。
その他のlsオプションやパス指定は外部LS.Xへ渡し、そのプログラムの互換性に依存します。
Vim・cat・gcc・makeは外部プログラムです。Ubuntu用クロスSDKを入れただけでは、
Fuman上で動く開発ツールは導入されません。

## 1. ディスクへ入れるツリーを用意する

構成ごとに新しい作業用ディレクトリを使ってください。前の構成のファイルを使い回すと、
「Cannaなし」のつもりでもCannaや他のツールが残ることがあります。

```sh
make parts
mkdir -p build/cli-root/BIN build/cli-root/LICENSES build/cli-root/WORK build/cli-root/TMP
cp LICENSE build/cli-root/LICENSES/FUMAN.TXT
cp LICENSES/elf2x68k-src-LICENSE.txt build/cli-root/LICENSES/SDK-BSD.TXT
cp LICENSES/COPYING.NEWLIB-4.5.0.20241231.txt build/cli-root/LICENSES/NEWLIB.TXT
cp LICENSES/GCC-13.4.0-COPYING3.txt build/cli-root/LICENSES/GCC-GPL.TXT
cp LICENSES/GCC-13.4.0-COPYING.RUNTIME.txt build/cli-root/LICENSES/GCC-RT.TXT
```

`make parts`は部品だけをビルドし、XDFを作成・上書きしません。Fuman・SDKの基本通知は
作成ツールも自動追加します。上のコピー先名を使うとCannaの通知と同じ内容を重複格納しません。

このツリーがディスクのルートになります。`BIN/VIM.X`は`A:\BIN\VIM.X`に入ります。
文書を含むすべてのファイル・ディレクトリ名をASCIIの8.3形式にしてください。
SHELL.X・FUMAN.SYS・FUMANJNL.SYSは作成ツールが入れるので、ツリーへ重複して置きません。

互換性のあるHuman68k／MC68000用実行ファイルは別途用意します。
手元のツールが次の場所にある場合の例です。

```sh
cp "$HOME/fuman-tools/LS.X" build/cli-root/BIN/LS.X
cp "$HOME/fuman-tools/CAT.X" build/cli-root/BIN/CAT.X
cp "$HOME/fuman-tools/VIM.X" build/cli-root/BIN/VIM.X
```

これは**自分で用意する入力ファイルの場所の例**で、自動取得やFumanへの同梱を示すものではありません。
必要なデータ・ライセンス文書も、そのパッケージの導入・再配布条件に従って入れてください。
FumanのMITライセンスは第三者ツールへ適用されません。[ライセンスの区分](../THIRD_PARTY.md)を参照してください。
この手順は第三者ツールを一括ダウンロード・導入するスクリプトではありません。

## 2. Cannaを入れるか選ぶ

**Cannaなし**なら、この工程を飛ばし、常駐コマンドも追加しません。
**Cannaあり**なら、パッケージを作成してツリー全体をコピーします。

```sh
make canna-package
cp -a build/optional/canna/package/. build/cli-root/
```

BIN/CANNA.X・SHARE/IME・LICENSESを一緒に入れます。CANNA.Xだけでは動きません。
辞書データは約715KiBです。ディスクへの格納とFEPの常駐は別の設定です。
`--install`を実行しなければ、単体変換コマンドは使えてもSHELLやVimの入力には介入しません。

試験対象のnative Vim3は実行ファイルだけで277,386バイトあり、現在の標準Canna一式と
同じXDFには収まりません。この組合せでは、すべてをcli.xdfへ詰めず、後述のA/B構成を使ってください。

<a id="startup"></a>

## 3. 起動時の動作を設定する

Aドライブ1枚で使う例です。

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
export VIMINIT='set kt=1 nobackup nowritebackup'
EOF
```

VIMINITは試験対象のX68000用native Vim3向けです。その版を使わない場合は省略します。
**日本語コンソール入力を自動常駐させる場合**だけ、さらに次を実行します。

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
```

**Cannaを入れるが常駐しない場合**は、この2コマンドを省略します。
`A:\BIN\CANNA.X`で単体変換を使えます。後から手動で常駐させる場合は、
先にCONFIG.SYSのPROCESS指定を有効にして再起動し、`A:\BIN\CANNA.X --install`を実行します。
Cannaはコマンド／常駐サービスなので、`DEVICE=CANNA.X`とは書きません。

日本語ON/OFFの暫定的な基本操作は**Ctrl+Space**です。
`nihongo`を入力し、Spaceで変換、Enterで確定します。Vimでは先にInsertモードへ入り、
Normalモードへ戻る前に日本語入力をOFFにします。Ctrl+円／バックスラッシュとHELPも代替として残っています。
エミュレーターがControl+Spaceをゲストへ渡す必要があり、古いMPXではControlを渡せない場合があります。
詳細は[Cannaの操作と制限](canna.ja.md)。FEPが確定する文字コードはShift-JISです。

## 4. XDFを生成して起動する

```sh
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/cli.xdf
```

この例は`WITH_CANNA=0`を指定し、Fuman・SDKの基本通知に加えて**指定したツリーだけ**を格納します。
Cannaは手順2でツリーへ入れた場合のみ含み、前回の`make`設定から暗黙追加しません。
下位の`tools/mkxdf128.py`では、ルートへのファイル追加用`--file`、
BINなどのディレクトリ用`--tree`も使えます。
同名で内容の異なる通知や既存名との重複・容量不足はエラーになり、
容量不足時には必要量と空き容量、成功時には残りの空きバイト数を表示します。
1,261,568バイトの2HD XDFなので、保存ファイルやコンパイル時の一時ファイルの空きも残してください。
マウント中のイメージや、編集済みファイルの唯一のコピーを再生成しないでください。
作り直したXDFへゲスト側の変更は引き継がれません。

`build/cli.xdf`をエミュレーターのdrive 0へ挿入し、リセットします。Fuman上で確認します。

```text
help
path
ls -lF
cat CONFIG.SYS
vim -n -T builtin_x68k WORK/JAPAN.TXT
```

catの例にはCAT.XとCONFIG.SYS、vimの例には試験対象のVimが必要です。
Canna常駐時は`A:\BIN\CANNA.X --status`で状態を確認できます。
`SHELL: lookup error FFFFFFFE`は外部実行ファイルが見つからない状態です。
BINの内容・PATH・挿入したディスクを確認してください。
引数なしのlsが動いても、LS.Xや他の外部ツールが入っている証拠にはなりません。

<a id="editing-disks"></a>

## Canna＋Vimの編集用2枚構成

このA/B構成は、AにCannaと辞書、BにVim・必要ならLS.XやCAT.Xを置く**編集用**です。
DEVTOOLSのコンパイラー・ヘッダー・ライブラリ一式をBへ加える構成ではありません。
その一式はBの容量を超え、Canna入りAにも分散する空きがありません。
C開発は[Cannaなしの参考構成と現在の容量制約](DEVTOOLS.ja.md)を参照してください。
Ubuntu用のクロスSDKはFuman上で実行できません。

新しい編集用ツリーへ、別途用意した対応Vimと通知を入れる例です。
LS.XやCAT.Xを使う場合は、それらの原通知も一緒に追加してください。

```sh
mkdir -p build/editor-root/BIN build/editor-root/WORK build/editor-root/LICENSES
cp "$HOME/fuman-tools/VIM.X" build/editor-root/BIN/VIM.X
cp -a "$HOME/fuman-tools/vim-notices/." build/editor-root/LICENSES/
make image WITH_CANNA=0 TREE=build/editor-root OUTPUT=build/editor-b.xdf
```

`vim-notices`は自分で用意するVim・リンクruntimeの原通知で、Fumanの配布物ではありません。
作成ツールはFuman・選定SDKの基本通知を別途自動追加します。
Bにも起動ファイルは入りますが、Aをdrive 0、Bをdrive 1へ入れてAから起動します。
AのAUTOEXEC.SHは次のようにします。CannaはAに入れ、CONFIG.SYSのPROCESSも有効にします。

```sh
path 'B:\BIN;A:\BIN'
export VIMINIT='set kt=1 nobackup nowritebackup'
A:\BIN\CANNA.X --install
```

スクリプトではセミコロンを引用符で囲みます。Fuman上で
`vim -n -T builtin_x68k B:\WORK\JAPAN.TXT`を使い、日本語入力・保存を確認します。
この手順は任意のVim版の互換性や追加ツールを収容できることを保証しません。

## XDFを配布する場合のCannaライセンス

Cannaを含む場合は、`LICENSES/CANNA.TXT`（Canna Project／NEC）と
`LICENSES/PUBDIC.TXT`（辞書）を含むパッケージの通知文書を保持してください。
Fuman独自の接続部分はMITですが、エンジン・辞書・リンクするruntimeにはそれぞれの条件があります。
[条件の概要と原文](../LICENSES/CANNA.md)を参照してください。

GCC・make・Vimの具体的な配置、起動設定、同梱のHELLO.C・MAKEFILEを使う手順は
[開発ツール入りXDF](DEVTOOLS.ja.md)を参照してください。
配布時は[ツールごとのライセンス](../LICENSES/DEVTOOLS.md)も確認します。
