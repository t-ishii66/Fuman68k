# UbuntuでFuman68kをビルドする

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。
[English instructions](BUILD.md)

このガイドはUbuntu向けです。この版では他のOSやCPUアーキテクチャ向けの手順は提供していません。
Docker、x68k-devel、Human68kシステムファイル、ROMはビルドに不要です。
SDKは公式GitHubから別途取得します。

## 1. Ubuntuの必要パッケージ

管理者権限のあるアカウントで実行します。

```sh
sudo apt-get update
sudo apt-get install -y git make build-essential python3 tar bzip2 wget ca-certificates libgmp10 libmpfr6 libmpc3 libzstd1 zlib1g
```

Pythonは3.10以降を使用します。pipによるパッケージ追加は不要です。

## 2. SDKをユーザーディレクトリへ導入

```sh
mkdir -p "$HOME/fuman-build"
cd "$HOME/fuman-build"
wget -O elf2x68k-Linux-20260602.tar.bz2 https://github.com/yunkya2/elf2x68k/releases/download/20260602/elf2x68k-Linux-20260602.tar.bz2
printf '%s  %s\n' 625968297d140b5b5a47edbc67d69a0b505b0891adb152b45adeee5329fd9832 elf2x68k-Linux-20260602.tar.bz2 | sha256sum -c -
tar -xjf elf2x68k-Linux-20260602.tar.bz2
export PATH="$PWD/m68k-xelf/bin:$PATH"
m68k-xelf-gcc --version
```

チェックサムが`OK`になった場合だけ先へ進んでください。コンパイラの版は13.4.0です。
SDKにはSHELLのビルドに必要なNewlibが含まれます。`install-xclib.sh`の実行は不要です。
SDKのライセンス表示は保持してください。[外部コンポーネントの条件](../THIRD_PARTY.md)も参照してください。

PATHの設定は現在の端末だけに有効です。新しい端末では次を実行します。

```sh
export PATH="$HOME/fuman-build/m68k-xelf/bin:$PATH"
```

## 3. Fuman68kを取得してビルド

```sh
cd "$HOME/fuman-build"
git clone https://github.com/t-ishii66/Fuman68k.git
cd Fuman68k
make
ls -l build/fuman68k.xdf
```

GitHubのソースアーカイブを取得した場合は、展開後のMakefileがあるディレクトリで`make`を実行してください。

出力は`build/fuman68k.xdf`（1,261,568バイト）。Fuman68k、SHELL、`BIN/CANNA.X`、
Canna標準辞書、ライセンス文書が入ります。標準ビルドでは固定版Canna 3.8p1を取得し、
SHA-256を検証してからMC68000コマンドと辞書を生成します。初回の取得にはネット接続が必要です。
イメージの生成にはエミュレータやfirmwareは不要です。
起動する場合はX68000エミュレータのフロッピードライブ0へ挿入し、
必要なfirmwareはそれぞれの条件に従って別途用意してください。
ビルドの成功だけで、全Human68kアプリの動作を保証するものではありません。

## 任意：ホスト側テスト

XDFのビルドにはClangは不要です。付属テストを実行する場合だけ追加します。

```sh
sudo apt-get install -y clang libclang-rt-dev
make test HOST_CC=clang
```

## 任意：自作アプリを入れた起動ディスク

Fuman68kのソースディレクトリで実行します。

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

アプリはMC68000対応のHuman68k HU形式実行ファイルで、名前はASCIIの8.3形式とします。
現在のFumanカーネルと指定アプリがXDFへ格納されます。
アプリのライセンスはFumanとは別です。[ライセンスの範囲](../THIRD_PARTY.md)を参照してください。

`make clean`はオブジェクト・実行ファイル・ホスト試験用実行ファイルを削除し、
XDFと外部componentは残します。`make distclean`はさらに`build/optional/`、
`build/*.xdf`とビルド記録も削除し、そのイメージ内のゲスト側編集も失われます。
どちらも外部パスに指定したOUTPUTは削除しません。
`TOOL`は任意の実行コマンド接頭辞で、標準では空です。

## 困った場合

- `m68k-xelf-gcc: not found`：同じ端末で上記PATHを設定してください。
- `Exec format error`：`uname -m`を確認してください。このSDKはx86_64 Linux用です。
- 共有ライブラリがない：手順1のパッケージを導入してください。

SDKの詳細は[公式プロジェクト](https://github.com/yunkya2/elf2x68k)を参照してください。

## Cannaの組込み

標準の対話用ディスクにはCannaが入ります。上流ソースと生成物はGit管理外の
`build/optional/canna/`へ置き、検証済みの生成物を次回のビルドで再利用します。
更新前のコンポーネントは`build/optional/canna/previous/`に保存します。
コンポーネント単位のビルドは[Cannaガイド](canna.ja.md)、使い方は[README](../README.ja.md)を参照してください。

`make WITH_CANNA=0 OUTPUT=build/minimal.xdf`で、別名のCannaなし対話用ディスクを生成できます。
独自`PROGRAM=`を指定するディスクは既定でCannaを含みません。
容量が足りる場合は`WITH_CANNA=1`で追加できます。
ディスク作成ツールは、既存の出力イメージを置き換える前に容量を確認します。

## コマンド・Vim・開発環境を追加する

[ツール入りXDFの作成手順](XDF-GUIDE.ja.md)でBIN・INCLUDE・LIBの配置、
Cannaの格納と常駐の違い、Cannaなし構成、A/Bディスクの作成方法を説明しています。
標準ビルドには外部LS.X・CAT.X・VIM.X・GCC・makeは入りません。

GCC・make・Vimの具体的な配置、起動設定、同梱のHELLO.C・MAKEFILEを使う手順は
[開発ツール入りXDF](DEVTOOLS.ja.md)を参照してください。
配布時は[ツールごとのライセンス](../LICENSES/DEVTOOLS.md)も確認します。

## 部品だけのビルドと既存イメージの保持

`make parts`はboot.bin・loader.bin・SHELL.Xだけを作り、XDFを更新しません。
`make canna-package`はCannaのパッケージだけを用意します。
通常の`make`は入力・設定が同じなら既存XDFを再生成せず、ゲスト側の編集を保持します。
入力が変わっていて既存XDFもゲストで変更されている場合は、上書きを拒否します。
別の`OUTPUT`を使うか、編集内容をバックアップしてから`REPLACE_MODIFIED_IMAGE=1`で明示的に再生成します。
`tools/mkxdf128.py`の直接実行は明示的な生成操作で、既存出力を置換します。

生成媒体にはFumanのMITと選定SDKの基本通知が自動で入ります。
追加アプリやライブラリの通知は別途確認し、必要な文書をツリーへ加えてください。

## 起動時FEPとツリーの格納

`make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf`は標準SHELL・Cannaに加え、
PROCESSを指定するCONFIG.SYSとCannaを常駐させるAUTOEXEC.SHを自動格納します。
自分の起動設定を使う場合は`WITH_FEP=0`としてツリーへ設定を入れます。
`WITH_FEP=1`とツリー内CONFIG.SYS／AUTOEXEC.SHの併用は競合エラーになります。

`make image WITH_CANNA=0 TREE=build/my-root OUTPUT=build/custom.xdf`で、
部品をビルドして指定ツリーと基本通知を格納します。Cannaをツリーへ手動コピーしない場合、
`WITH_CANNA=1`で標準パッケージを追加できます。同名・同内容のファイルは一つへまとめ、
異なる内容の衝突は拒否します。オフラインアーカイブは
`CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz`で指定できます。
