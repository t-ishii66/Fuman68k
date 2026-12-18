# Canna変換コマンドと試験的なコンソールFEP

[English](canna.md)

`CANNA.X`はCannaのローカル変換エンジンと標準Pubdic+辞書を使い、ローマ字から日本語へ変換します。
文節ごとの候補選択と、確定した文章のShift-JIS保存に対応します。
単体の変換コマンドと、FumanのDOSコンソール向けの試験的な常駐FEPを提供します。
一般的なHuman68kのFEP ABIや、IOCSから直接入力するアプリには対応していません。

標準のFuman起動ディスクには`BIN/CANNA.X`・辞書・ライセンス文書が入ります。
上流Cannaのソースはビルド時に取得し、Gitには同梱していません。

## Ubuntuでのビルド

[ビルドガイド](BUILD.ja.md)のUbuntu環境とSDKを使います。
標準の`make`は固定版Cannaの構成要素を自動で用意します。
Ubuntuの前提パッケージに含まれる`build-essential`は、ホスト側の辞書作成ツールに必要です。

コンポーネント別に作成する場合は、`userland/canna/`で`make fetch`、
`make build SDK_BIN=/absolute/path/to/m68k-xelf/bin`、`make dictionaries`、`make package`を使えます。
`tools/optional/canna.py`にも同名の操作があります。
`ensure`は完成済みの構成要素を検証して再利用し、変更された部分を再ビルドします。

取得対象はCanna 3.8p1に固定し、展開前にSHA-256を検証します。
`fetch`または`ensure`の`--archive /path/to/Canna38p1.tar.xz`で、固定版アーカイブをオフライン指定できます。
通常のmakeからは`make canna-package CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz`で指定します。
ビルド前にはソースファイルをアーカイブと照合します。
コンポーネント別のコマンドは既存の出力ディレクトリを保持するため、再実行する場合は
出力を別の場所へ移すか、`ensure`を使ってください。
標準ビルドで置き換えた出力は`build/optional/canna/previous/`へ保持します。

辞書作成ツールは作成時刻を記録するため、別々のビルドで辞書の全バイトが一致するとは限りません。
マニフェストには実際のファイルのハッシュを記録します。
生成パッケージには`BIN/CANNA.X`、`SHARE/IME/{CANNA,USER,GROUP}`、`LICENSES/`、
`README.txt`、`MANIFEST.TXT`が入り、8.3形式の名前を使います。
現在のカーネル・シェルとの組合せは1,261,568バイトのXDF 1枚に収まり、
作成ツールが残りの空き容量を表示します。辞書データは約715KiBです。
常駐サービスのコードの大きさによって残容量は変わります。

## 常駐コンソールFEP

書込み可能なディスクのコピーを使ってください。
MC68000の2MiB・12MiB環境で、SHELLとnative Vim3による短い日本語の入力・保存を試験しています。
Vimの互換対象は277,386バイトのnative Vim3ビルドで、任意のVim版ではありません。
大きな文書の編集や他の常駐プログラムとの併用には、追加の空きメモリが必要です。

標準ディスクには設定ファイルを作るエディターやSHELLリダイレクトがありません。
Ubuntu側で[起動設定入りイメージを作成](XDF-GUIDE.ja.md#startup)し、
`A:\CONFIG.SYS`へ次のバックグラウンド処理設定を格納して再起動します。

```text
PROCESS=8 2 1
```

続いてSHELLから次を実行するか、同じ1行を`A:\AUTOEXEC.SH`へ追加します。

```text
A:\BIN\CANNA.X --install
```

組込み処理はSHELLへ戻り、変換を担当する処理が常駐します。
`A:\BIN\CANNA.X --status`で状態を確認できます。
`--install`付きでは単体の行単位変換を開かず、`:q`の入力待ちにもなりません。
`--install`を付けなければ、従来の単体変換コマンドとして動作します。
辞書はローカルで使うため、ネットワーク上の変換サーバーは不要です。
組込み中は辞書の読込みを表示します。10MHz・少量メモリの環境では時間がかかるため、
組込み結果が出るまで次のコマンド入力を待ってください。

- **Ctrl+Space**：日本語ON/OFFの暫定的な基本操作です。
  Ctrl+バックスラッシュ（JISではCtrl+円）とHELPも代替として使えます。
- ローマ字を入力すると、かなを組み立てます。Backspaceで未確定のローマ字、
  または完成したかな1文字を削除します。Spaceで変換し、さらにSpaceで次候補へ進みます。
- 複数文節の場合は左右カーソルで対象文節を選択します。
  行頭の`[n/total]`は、Spaceで候補を変更する文節を示します。
- Enterで選択した文字列を確定します。このEnterは改行を送りません。
  さらにEnterを押すと改行やSHELLコマンドの実行になります。
- Escで候補から読みに戻り、次のEscで読みを取り消します。
  未確定文字が空なら日本語入力をOFFにし、Escをアプリへ渡します。

HELPでも常駐FEPを切り替えられます。MPX68KではSystem → Key Remapping → F11 → Helpに設定し、
F11（メディアキー付きのキーボードでは必要に応じてFn+F11）を押します。
FEP常駐中はHELPを切替用に予約します。これはControlをゲストへ送らない環境での代替操作です。
常駐を解除すると、HELPは通常のファンクションキーの動作に戻ります。

MAMEでCtrl+Spaceが届かない場合はnatural keyboardを無効にし、エミュレートされた
キーボードで操作してください。ホストやエミュレータによるキーの捕捉とFEPの組込みは
別の問題です。常駐状態は`A:\BIN\CANNA.X --status`で確認できます。

SHELLでは日本語OFFで`echo `を入力し、ONにして`nihongo`、Space、Enterの順で入力します。
OFFに戻してからEnterを押すと、確定した日本語を含むコマンドを実行できます。
Vimでは先にInsertモードへ入ってからONにします。Normalモードへ戻る前にOFFにするか、
未確定文字が空の状態でEscを押して、OFFにすると同時にNormalモードへ戻ります。
現在のX68000用Vim3では、**日本語を入力する前に**`:set kt=1`を実行してください。
初期状態の文字コード設定と文字処理用の表を明示的に同期する必要があります。
8.3形式のファイルシステムでは`nobackup nowritebackup`で非対応のバックアップ名を避けます。
これらを自動設定する場合は、`AUTOEXEC.SH`へ次の行を追加できます。

```sh
export VIMINIT='set kt=1 nobackup nowritebackup'
```

FEPは確定した文章をShift-JISのバイト列で渡します。Vimの改行形式は別のエディター設定です。
DOS入力の利用者が別の前景プロセスへ切り替わると、未確定文字をリセットし、日本語入力をOFFにします。
SHELLで`A:\BIN\CANNA.X --remove`を実行すると、常駐処理を停止し、
常駐メモリと辞書のファイルハンドルを解放します。
未確定の入力は破棄するため、編集を終え、SHELLへ戻ってから解除してください。
確定済みでもアプリがまだ受け取っていない文字は破棄します。
受け付けられないキーや変換の失敗時はベルを鳴らし、修正できるように現在の読みを残します。
`--remove`は常駐処理の終了を待ちます。その後は再起動せずに再導入できます。

導入時には、後から起動するエディターが隣接メモリを使う前に、変換用ヒープの余裕128KiBを確保します。
この確保や辞書の初期化に失敗した場合は、入力を捕捉せず導入を中止します。
エンジンの辞書キャッシュは512エントリです。これらは初期の固定予算であり、
任意の文書や変換が2MiBで動くという保証ではありません。
接続されていない`CANNA-FEP`タスクがある旨を報告された場合は、再起動してから導入してください。
同名タスクの所有者を推測したり、強制的にメモリを解放したりはしません。

これはDOSコンソールへの接続であり、CONFIG.SYSのデバイスドライバではありません。
IOCS直接入力、Human68k標準のKNJCTRL/FEP互換、FX-WINDOW連携は未実装で、学習も無効です。
対応するコンソール入力を使わないアプリには、単体変換コマンドを利用してください。

## 単体コマンドでの変換・文章入力

パッケージをAドライブへ配置した場合の例です。

```text
A:\BIN\CANNA.X nihongo
A:\BIN\CANNA.X -o JAPAN.TXT nihongo
A:\BIN\CANNA.X -o LETTER.TXT
```

1行目は日本語をShift-JISで表示し、2行目は`JAPAN.TXT`を作成します。
ローマ字を引数で指定した場合は、各文節の第1候補を選びます。
文章は`watashihanihonjindesu`のように続けて入力します。
空白を含める場合は、引用符で囲んだ1つの引数にします。

ローマ字の引数がない場合は、ローマ字の行を入力するプロンプトを表示し、文節ごとに候補を示します。
候補の通し番号を入力してEnterを押してください。
Enterだけなら表示ページの第1候補を選択し、`n`・`p`でページを移動します。
`q`は入力中の行を取り消します。ローマ字のプロンプトで`:q`またはEOFを入力すると終了します。
この単体モードは行単位の選択であり、カーソルキーで編集中の文字列を操作する常駐FEPとは異なります。

全ての文節を確定してから、その行を出力します。行を取り消すと何も書きません。
ただしディスク書込みに失敗した場合は、途中までの新規ファイルが残ることがあります。
出力先には既存ファイルを指定できません。最初の行を確定した時点で作成し、各行末をCRLFにします。
`-o`なしでは、確定した文章を標準出力、プロンプトと候補を標準エラーへ出します。
辞書が別ドライブにある場合は、その場所を指定します。

```text
A:\BIN\CANNA.X -d B:\SHARE\IME -o NEW.TXT
```

ローマ字は一般的なヘボン式・訓令式、拗音、促音、`n`・`nn`・`n'`、
`x`・`l`による小さいかな、一般的な句読点に対応します。
未対応・未完成の綴りはエラーになります。読みはCannaの文字単位で255文字までです。
対応するShift-JIS表現にない候補は、別の文字に黙って置き換えず、エラーにします。
標準のUIとエラーメッセージは英語です。

学習は無効です。ただしCannaは頻度ファイルを書込み用に開いたり、初期化中にユーザー・グループの
ディレクトリを作成したりするため、書込み可能なコピーを使ってください。
Human68kのFEP制御コールやFX-WINDOW連携は提供せず、ネットワーク変換サーバーも不要です。

## 診断

`CANCHK.X`はローカル変換エンジン用の別の診断プログラムです。
標準の`build/optional/canna/package`はそのまま保持し、次で診断用の
`build/optional/canna/package-diagnostic`を作成します。標準パッケージの退避・上書きは不要です。

```sh
python3 tools/optional/canna.py ensure --with-diagnostic
```

コンポーネントを既に作った場合は`package --with-diagnostic`でも作れます。
この個別操作では既存の診断用パッケージがあると停止するので、再利用・更新には上の`ensure`を使います。
診断用パッケージ全体を、Canna・辞書・SHELL入りAへ追加すると容量不足になります。
CANCHK本体と通知だけを別のBディスクへ格納します。

```sh
make parts
mkdir -p build/check-root/BIN build/check-root/LICENSES
cp build/optional/canna/package-diagnostic/BIN/CANCHK.X build/check-root/BIN/
cp -a build/optional/canna/package-diagnostic/LICENSES/. build/check-root/LICENSES/
make image WITH_CANNA=0 TREE=build/check-root OUTPUT=build/check-b.xdf
```

通常のCanna入りAをdrive 0、`check-b.xdf`をdrive 1に挿入してAから起動し、実行します。

```text
B:\BIN\CANCHK.X A:\SHARE\IME
```

成功すると`CANNA PASS local conversion`を表示します。
「かんじ」の候補に「漢字」が含まれることを、正確なEUC-JPのコード単位で確認します。

## ライセンス

採用したCannaのエンジンはCanna Project／NECの許諾文、Pubdic+辞書は独自の許諾文を維持します。
FumanのMITライセンスへ変更するものではありません。
生成パッケージには両方の原通知とSDKランタイムの通知が入るため、生成物を配布するときも保持してください。
GPLのcanuumフロントエンドとzipcode生成ツールは、この手順ではビルドしません。
自分で取得・ビルドする方式でも、配布時の条件はなくなりません。

原文は[Canna 3.8p1](https://github.com/canna-input/canna/releases/tag/release-3.8p1)、
[Canna本体の条件](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)、
[Pubdic+の条件](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT)を参照してください。

採用コンポーネント、保持する原文、配布条件の概要は[Canna・辞書のライセンス](../LICENSES/CANNA.md)にまとめています。
