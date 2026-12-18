# コマンドを使えるXDFを作る

[English](XDF-GUIDE.md)。[UbuntuとSDKの準備](BUILD.ja.md)を済ませ、Fumanのソースディレクトリで
以下のホスト側コマンドを実行します。ゲスト側コマンドはFuman上で実行します。

本書は開発中の現行版を説明しています。将来の版では、実装・仕様・操作方法・ビルド手順が本書の記載から変更される可能性があります。

## 構成を選ぶ

| 作成方法 | 起動プログラム | 外部コマンド |
| --- | --- | --- |
| `make` | 標準SHELL.X | 標準の内蔵コマンド。外部ツールは別途用意 |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | 指定したDEMO.X | 自分で追加したもの |
| 以下の`make image TREE=...` | SHELL.X | ツリーへ入れたもの |

標準の日本語入力構成とCannaなしの選択は、[Cannaガイドの構成一覧](canna.ja.md#build)を参照してください。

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
作成ツールも自動追加します。上のコピー先名を使うと同じ内容の基本通知を重複格納しません。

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
FumanのMITライセンスは第三者ツールへ適用されません。[ライセンスの区分](../THIRD_PARTY.ja.md)を参照してください。
この手順は第三者ツールを一括ダウンロード・導入するスクリプトではありません。

日本語入力を追加する場合は、[Cannaのカスタムツリー設定](canna.ja.md#custom-tree)を参照してください。

<a id="startup"></a>

## 2. 起動時の動作を設定する

一般的なPATHと起動メッセージを設定する例です。

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
echo Fuman68k is ready
EOF
```

このファイルは対話SHELLの起動前に実行されます。文法は[SHELLの説明](shell.ja.md)を参照してください。
日本語入力の常駐・Vimの設定は[Cannaガイド](canna.ja.md#custom-tree)にまとめています。

## 3. XDFを生成して起動する

```sh
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/cli.xdf
```

この例は`WITH_CANNA=0`を指定し、Fuman・SDKの基本通知に加えて**指定したツリーだけ**を格納します。
この例で追加されるアプリはTREE内のものだけで、前回のビルド設定は引き継ぎません。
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
cat AUTOEXEC.SH
vim -n -T builtin_x68k WORK/NOTES.TXT
```

catの例にはCAT.X、vimの例には試験対象のVimが必要です。
`SHELL: lookup error FFFFFFFE`は外部実行ファイルが見つからない状態です。
BINの内容・PATH・挿入したディスクを確認してください。
引数なしのlsが動いても、LS.Xや他の外部ツールが入っている証拠にはなりません。

日本語の編集用2枚構成は[Canna＋Vimの手順](canna.ja.md#editing-disks)、
Cannaの配布条件は[Cannaのライセンス](canna.ja.md#licenses)を参照してください。

GCC・make・Vimの具体的な配置、起動設定、同梱のHELLO.C・MAKEFILEを使う参考構成は
[開発ツール](DEVTOOLS.ja.md)にまとめています。
