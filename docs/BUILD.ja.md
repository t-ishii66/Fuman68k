# UbuntuでFuman68kをビルドする

ビルド対象環境は **Ubuntu 24.04 LTS／x86_64（amd64）** です。
[English](BUILD.md)

このガイドはUbuntu向けです。この版では他のOSやCPUアーキテクチャ向けの手順は提供していません。
Docker、x68k-devel、Human68kシステムファイル、ROMはビルドに不要です。
SDKは公式GitHubから別途取得します。

## 1. Ubuntuの必要パッケージ

管理者権限のあるアカウントで実行します。

```sh
sudo apt-get update
sudo apt-get install -y git make build-essential python3 tar bzip2 wget ca-certificates patch libarchive-dev libgmp10 libmpfr6 libmpc3 libzstd1 zlib1g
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
SDKのライセンス表示は保持してください。[外部コンポーネントの条件](../THIRD_PARTY.ja.md)も参照してください。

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

GitHubのソースアーカイブも、展開後のMakefileの場所で`make`を実行できます。
最小・標準構成は**起動できるXDF 1枚**、`build/fuman68k.xdf`（1,261,568バイト）です。
Fuman・SHELLと、次の実際の外部コマンドが入ります。

| 配置 | 用途 |
| --- | --- |
| `BIN/LS.X` | `ls BIN`など、ファイル・ディレクトリ内容の一覧 |
| `BIN/CAT.X` | ファイルの表示・連結 |
| `BIN/VIM.X`・`BIN/VIM.HLP` | 編集とVimのヘルプ |
| `BIN/CP.X`・`BIN/MV.X`・`BIN/RM.X` | コピー・名前変更／移動・ファイル削除 |
| `BIN/MKDIR.X`・`BIN/RMDIR.X` | ディレクトリの作成・削除 |
| `BIN/COPY.X`・`BIN/DEL.X`・`BIN/DIR.X`・`BIN/TYPE.X` | Human形式のコピー・削除・一覧・内容表示 |
| その他のHuman68k形式の外部コマンド | [一覧・対応操作・制限](shell.ja.md#human68k形式のコマンド) |
| `BIN/SHELL.X` | 作業ディレクトリに関係なくスクリプトを実行 |

Vim 3.0/x68.7は、固定した公開ソースを自動取得・チェックサム検証し、同じSDKで再ビルドします。
別途用意したゲスト用ツールキットは不要です。Vimと実行時ライブラリの原通知も入ります。
**Cannaは最小構成には含みません。**

XDFをドライブ0へ入れて起動します。必要なfirmwareは別途用意してください。
ビルドにエミュレーターやfirmwareは不要です。Fuman上で次を試せます。

```text
ls BIN
ls -lF BIN
cat LICENSES/FUMAN.TXT
COPY LICENSES/FUMAN.TXT NOTICE.TXT
TYPE NOTICE.TXT
DEL NOTICE.TXT
vim NOTES.TXT
```

Vimは`i`で挿入、Escでノーマルモード、`:wq`とEnterで保存終了します。
標準の文字コードはShift-JISです。書込み可能な試用イメージのコピーを使ってください。
ビルド成功だけで全Human68kアプリの互換性を保証するものではありません。

別構成の実験的なHDD起動イメージは、[SCSI HDD起動ガイド](storage.ja.md#scsi-hddからの直接起動実験版)を参照してください。通常の`make`は引き続きXDF 1枚の最小構成です。

## 任意：Cannaによる日本語入力

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf
```

`build/canna.xdf`をドライブ0（**A**）、自動生成する`build/canna-ime.xdf`をドライブ1（**B**）へ入れます。
AにはLS・CAT・Vimに加えてCANNA.X、Bには辞書が入ります。Bは起動用ではなくデータ用です。
CONFIG.SYS、FEPの自動起動、Ctrl+Spaceの操作は[Cannaガイド](canna.ja.md)を参照してください。
任意の追加機能なので、最小構成で編集するだけならAだけで使えます。

## 任意：ホスト側テスト

ビルドにClangは必須ではありません。ホスト試験を実行する場合に追加します。

```sh
sudo apt-get install -y clang libclang-rt-dev
make test HOST_CC=clang
```

## 任意：自作アプリを入れた起動ディスク

```sh
make PROGRAM=/absolute/path/DEMO.X OUTPUT=/absolute/path/demo.xdf
```

アプリはASCII 8.3名のMC68000対応Human68k HU形式です。
このアプリ専用構成には、対話用ツールやCannaを自動追加しません。
[ライセンスの区分](../THIRD_PARTY.ja.md)はそれぞれ適用されます。

## 部品だけのビルドと既存イメージの保持

`make parts`はboot.bin・loader.bin・SHELL.Xだけを作り、ディスクを生成しません。
`make base-tools-package`は独自の基本コマンド27本、`make vim-package`はVimだけを作ります。
通常の`make`は、入力が同じならゲスト編集を含めて既存のイメージを保持します。
入力が変わったときは、未編集の生成媒体だけを再生成し、編集済み媒体は上書き前に拒否します。
Canna構成ではA/B両方を事前検査してから候補を配置します。
編集をバックアップして別の`OUTPUT`を使うか、`REPLACE_MODIFIED_IMAGE=1`で明示的に再生成してください。

オプションを変えても既定の出力名は同じです。構成を分けて保存する場合はOUTPUTも分けます。
`tools/mkxdf128.py`の直接実行は、低水準の明示的な上書き操作です。

`make clean`はカーネルとSHELLのオブジェクト・実行ファイルを削除し、XDFと部品キャッシュは残します。
`make distclean`はさらに`build/optional`と`build/*.xdf`および入力記録を削除し、ゲスト編集も失われます。
buildの深いサブディレクトリやbuild外のXDFは残ります。`TOOL`は任意のコマンド接頭辞で、通常のビルドでは空です。

## カスタムツリーの格納

構成ごとに新しいステージング領域を使います。例：

```sh
mkdir -p build/my-root/WORK build/my-root/TMP
printf 'Example text\r\n' > build/my-root/WORK/HELLO.TXT
make image TREE=build/my-root OUTPUT=build/custom.xdf
```

必須のLS・CAT・Vimを消すのではなく、**最小構成に追加して**ファイルを格納します。
ステージングの名前はASCII 8.3形式とします。異なる内容の同名衝突・予約名・通知不足・容量不足では停止します。
Fuman・Vim・SDKの原通知は自動で入ります。追加コマンドと起動設定は[XDFガイド](XDF-GUIDE.ja.md)を参照してください。
GCCやゲストmakeは別途必要で、[C開発環境の参考構成](DEVTOOLS.ja.md)に入手範囲と容量制限を記載しています。
UbuntuのクロスコンパイラーはFuman上のコマンドではありません。

## Vimのオフライン入力

`tools/optional/vim.py`に記載された原アーカイブを用意して指定します。

```sh
make VIM_ARCHIVE=/absolute/path/vim-3.0.tar.gz VIM_PORT_ARCHIVE=/absolute/path/vim3x687.lzh
```

展開前にチェックサムを検証します。対応するソースとビルド情報は、パッケージとともに
`build/optional/vim/`へ保持します。Vimの原通知をFumanのMITへ置き換えるものではありません。

## 困った場合

- コンパイラーがない：同じ端末でSDKのPATHを設定してください。
- Exec format error：選定SDKはx86_64 Linux向けです。
- 共有ライブラリ不足：libarchiveを含む必要パッケージを導入してください。
- 通信失敗：固定版のオフライン入力を使い、別の版へ無断で置き換えないでください。

SDKの詳細は[公式プロジェクト](https://github.com/yunkya2/elf2x68k)を参照してください。
