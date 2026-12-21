# コマンドを使えるXDFを作る

[English](XDF-GUIDE.md)。[UbuntuとSDKの準備](BUILD.ja.md)を済ませ、Fumanのソースディレクトリで
以下のホスト側コマンドを実行します。ゲスト側コマンドはFuman上で実行します。

本書は開発中の現行版を説明しています。将来の版では、実装・仕様・操作方法・ビルド手順が本書の記載から変更される可能性があります。

最小構成には[Human68k形式のコマンド](shell.ja.md#human68k形式のコマンド)も入ります。
対応操作・制限・標準コマンドの未対応分は、同ガイドを参照してください。

## 構成を選ぶ

| 作成方法 | 起動プログラム | 格納されるツール |
| --- | --- | --- |
| `make` | 標準SHELL.X | 外部LS.X・CAT.X・VimをAディスク1枚へ格納 |
| `make WITH_CANNA=1` | 標準SHELL.X | 最低限ツールとCanna本体をA、辞書を付属のBディスクへ格納 |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | 指定したDEMO.X | 自分で追加したもの。最低限のシェル用ツールは自動追加しない |
| 以下の`make image TREE=...` | SHELL.X | 最低限ツールと指定したツリー |

既定のビルドは、固定した公開ソースから選定したVim移植版を取得・ビルドし、
Fuman独自のLS.X・CAT.Xをビルドします。必要なヘルプ・設定・ライセンス通知も格納します。
Vim用の別ディスクを用意する必要はありません。
`pwd`・`cd`・`echo`・`path`・`help`はシェル内蔵で、`ls`・`cat`は
`A:\BIN`の外部プログラムを実行します。ゲスト用GCC・makeは追加のツールです。
ホスト用クロスSDKの導入だけでは入りません。[開発ツール](DEVTOOLS.ja.md)を参照してください。

```sh
make
```

`build/fuman68k.xdf`をAドライブとして起動します。日本語入力は
[Cannaの構成一覧](canna.ja.md#build)を参照してください。Cannaは既定で無効です。
`WITH_CANNA=1`ではBドライブ用の`build/fuman68k-ime.xdf`も自動生成します。
日本語入力の使用中は辞書ディスクを取り外さないでください。

最小構成には`cp`・`mv`・`rm`・`mkdir`・`rmdir`も入ります。
構文と制限は[SHELLのファイル操作](shell.ja.md#ファイル操作コマンド)を参照してください。

## 1. 追加ファイルを用意する

最低限ツールのためのツリー準備は不要です。作業ファイルや起動設定を追加する場合は、
構成ごとに新しいディレクトリを用意します。

```sh
mkdir -p build/cli-root/WORK build/cli-root/TMP
```

ツリーがディスクのルートになります。文書を含むすべてのファイル・ディレクトリ名を
ASCIIの8.3形式にしてください。自動生成するFUMAN.SYS・FUMANJNL.SYS・ツールを
置き換えないでください。同名で内容が異なる場合はエラーになります。
追加アプリに必要なデータ・ソース・ライセンス通知も保持してください。
FumanのMITライセンスは第三者ツールへ適用されません。[ライセンスの区分](../THIRD_PARTY.ja.md)を参照してください。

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

SHELL・LS.X・CAT.X・Vimと指定したツリーを、起動可能な1枚のディスクへ格納します。
`WITH_CANNA=0`は明示していますが、指定しない場合も既定値です。
Fuman・SDK・Vimの通知は自動追加されます。`PROGRAM=...`を指定した独自アプリ用の
イメージは、従来どおりそのアプリ用の構成です。手作業で組み立てる場合は、
下位の`tools/mkxdf128.py`の`--file`・`--tree`も使えます。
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
vim WORK/NOTES.TXT
```

Vimは通常コンソール用の設定を自動選択します。`i`で挿入、Escでノーマルモード、
`:wq`で保存終了します。`SHELL: lookup error FFFFFFFE`は外部実行ファイルが
見つからない状態です。BINの内容・PATH・挿入したディスクを確認してください。
既定のイメージでは`ls`・`cat`のどちらも外部コマンドです。

日本語の編集用2枚構成は[Canna＋Vimの手順](canna.ja.md#editing-disks)、
Cannaの配布条件は[Cannaのライセンス](canna.ja.md#licenses)を参照してください。

GCC・make・Vimの具体的な配置、起動設定、同梱のHELLO.C・MAKEFILEを使う参考構成は
[開発ツール](DEVTOOLS.ja.md)にまとめています。
