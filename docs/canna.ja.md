# Canna変換コマンドと試験的なコンソールFEP

[English](canna.md)

`CANNA.X`はCannaのローカル変換エンジンと標準Pubdic+辞書を使い、ローマ字から日本語へ変換します。
文節ごとの候補選択と、確定した文章のShift-JIS保存に対応します。
単体の変換コマンドと、FumanのDOSコンソール向けの試験的な常駐FEPを提供します。
一般的なHuman68kのFEP ABIや、IOCSから直接入力するアプリには対応していません。

標準のFuman起動ディスクには`BIN/CANNA.X`・辞書・ライセンス文書が入ります。
上流Cannaのソースはビルド時に取得し、Gitには同梱していません。
本書は開発中の現行版の説明であり、将来の版では実装・操作・ビルド手順が変わる可能性があります。

## この文書の案内

| 内容 | このファイル内の節 |
| --- | --- |
| ソースと生成物の配置 | [実装の配置](#integration) |
| Ubuntu・構成選択・オフライン取得 | [ビルド](#build) |
| パッケージの格納・CONFIG.SYS・AUTOEXEC.SH | [カスタムツリー](#custom-tree) |
| 常駐・キー操作・Vim・制限 | [コンソールFEP](#resident) |
| 単体変換・文章の保存 | [単体コマンド](#standalone) |
| Canna＋VimのA/B構成 | [編集用2枚](#editing-disks) |
| CANCHKと診断用Bディスク | [診断](#diagnostic) |
| 採用条件・再配布・原文 | [ライセンス](#licenses) |

<a id="integration"></a>

## 実装の配置

`userland/canna/`は、Fuman独自の接続部分のソースと、コンポーネント別ビルドの入口です。
ローマ字・Shift-JIS変換、候補の表示・操作、常駐コンソールFEP、対象機の設定、
DOSファイル操作への接続を含み、独自部分にはMITライセンスを適用します。
取得・ビルド・ホスト側の辞書作成・パッケージ化の補助ツールは`tools/optional/`にあります。
上流ソース、生成した辞書と実行ファイルは、Git管理対象外の`build/optional/canna/`に置きます。
別途Cannaのソースをチェックアウトする必要はありません。

<a id="build"></a>

## Ubuntuでのビルド

[ビルドガイド](BUILD.ja.md)のUbuntu環境とSDKを使います。
別の作業ディレクトリを指定した場合を除き、ホスト側コマンドはFumanのソースルートで実行します。
標準の`make`は固定版Cannaの構成要素を自動で用意します。
Ubuntuの前提パッケージに含まれる`build-essential`は、ホスト側の辞書作成ツールに必要です。

コンポーネントを新規に一つずつ作成する場合は、次を使えます。

```sh
make -C userland/canna fetch
make -C userland/canna build SDK_BIN=/absolute/path/to/m68k-xelf/bin
make -C userland/canna dictionaries
make -C userland/canna package
```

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

標準ビルドはMC68000用コマンドとホスト側で生成する辞書を作ります。
初回のCanna取得にはネット接続が必要で、pipによる追加パッケージは不要です。
検証済みの生成物は次回のビルドで再利用します。

Cannaなしの対話用ディスクや、独自アプリへCannaを追加する場合の指定は次のとおりです。
独自`PROGRAM=`の媒体は既定でCannaを含まず、`WITH_CANNA=1`で容量が足りる場合に追加します。

```sh
make WITH_CANNA=0 OUTPUT=build/minimal.xdf
make PROGRAM=/absolute/path/DEMO.X WITH_CANNA=1 OUTPUT=build/demo-canna.xdf
```

部品としてCannaパッケージだけを用意するターゲットは`make canna-package`です。

| 作成方法 | 起動プログラム | Canna・辞書 | その他のツール |
| --- | --- | --- | --- |
| `make` | SHELL.X | 入る。FEPは自動常駐しない | 入らない |
| `make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf` | SHELL.X | 入り、起動時に常駐 | 入らない |
| `make WITH_CANNA=0 OUTPUT=build/minimal.xdf` | SHELL.X | 入らない | 入らない |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | 指定したDEMO.X | 既定では入らない | 自分で追加したもの |
| 下のカスタムツリー | SHELL.X | コピーした場合か`WITH_CANNA=1`の場合 | 自分で追加したもの |

<a id="custom-tree"></a>

## カスタムツリーへの格納と起動設定

以下のホスト側手順は、Cannaを格納するか、常駐させるかを自分で選ぶ場合のものです。
構成ごとに新しいツリーを使います。ASCIIの8.3形式の名前だけを使い、
SHELL.X・FUMAN.SYS・FUMANJNL.SYSは作成ツールが入れるので重複して置きません。

```sh
make parts
mkdir -p build/cli-root/BIN build/cli-root/LICENSES build/cli-root/WORK build/cli-root/TMP
```

**Cannaあり**の場合は、完全なパッケージをツリーへコピーします。

```sh
make canna-package
cp -a build/optional/canna/package/. build/cli-root/
```

BIN/CANNA.X・SHARE/IME・LICENSESを一緒に入れます。CANNA.Xだけでは動きません。
基本通知の自動追加と同じ名前の原通知は、内容が同じなら重複して格納しません。
辞書データは約715KiBです。**Cannaなし**なら上のパッケージ作成・コピーを省き、
後述のPROCESS指定と常駐コマンドも追加しません。

最初のPATHを指定するAUTOEXEC.SHを用意します。

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
EOF
```

**日本語コンソール入力を自動常駐させる場合**だけ、さらに次を実行します。

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
```

自分のCONFIG.SYSやAUTOEXEC.SHを使う場合は、`WITH_FEP=0`のまま格納します。
`WITH_FEP=1`とツリー内のCONFIG.SYS／AUTOEXEC.SHは競合エラーになります。
**Cannaを入れるが常駐しない場合**はPROCESS指定と常駐コマンドを省略します。
単体変換は使えますが、SHELLやVimの入力には介入しません。
後から手動で常駐させる場合は、CONFIG.SYSのPROCESS指定を有効にした媒体で再起動してから、
`A:\BIN\CANNA.X --install`を実行します。Cannaはコマンド／常駐サービスで、
`DEVICE=CANNA.X`とは書きません。

```sh
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/cli.xdf
```

この例ではCannaを既にツリーへコピーしたので、`WITH_CANNA=0`で暗黙の追加を止めます。
手動コピーをせず、同じTREEへ標準パッケージを追加したい場合は`WITH_CANNA=1`を使えます。
同名・同内容は一つへまとめ、異なる内容は衝突として拒否します。
作成時には空き容量を確認し、既存出力を置換する前に容量不足を検出します。
編集ファイルや一時ファイルの空きを残し、マウント中の媒体を作り直さないでください。

試験対象のnative Vim3は実行ファイルだけで277,386バイトあり、標準Canna一式と
同じXDFには収まりません。この組合せには[編集用の2枚構成](#editing-disks)を使います。
Vim3向けのVIMINIT設定と、日本語入力の操作・文字コードは次の節を参照してください。

<a id="resident"></a>

## 常駐コンソールFEP

書込み可能なディスクのコピーを使ってください。
コンソールFEPの動作はMC68000の2MiB・12MiB環境で試験しています。
Vimの入力・保存は277,386バイトのnative Vim3ビルドを対象に選定試験を行ったもので、
任意のVim版や、すべてのアプリ・メモリ容量の組合せを確認したものではありません。
この版では2MiB環境のVimによる日本語入力は未検証です。
大きな文書の編集や他の常駐プログラムとの併用には、追加の空きメモリが必要です。

標準のCanna入りディスクを起動時から常駐させる場合は、次のように作成します。

```sh
make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf
```

起動設定を自分で指定する場合、標準ディスクには設定ファイルを作るエディターや
SHELLリダイレクトがありません。
Ubuntu側で[起動設定入りイメージを作成](#custom-tree)し、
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
PROCESSが使えない場合は辞書読込み前に拒否し、初期化が失敗するまで待たせません。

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
エンジンの辞書キャッシュは512エントリです。ビルド時には、検証した一時コピーの
`lib/RK/context.c`で上流の5120エントリを512へ変更します。取得ソース自体は変更せず、
マニフェストへ原ソースと実際にコンパイルしたソースのハッシュを記録します。
これらは初期の固定予算であり、
任意の文書や変換が2MiBで動くという保証ではありません。
接続されていない`CANNA-FEP`タスクがある旨を報告された場合は、再起動してから導入してください。
同名タスクの所有者を推測したり、強制的にメモリを解放したりはしません。

これはDOSコンソールへの接続であり、CONFIG.SYSのデバイスドライバではありません。
IOCS直接入力、Human68k標準のKNJCTRL/FEP互換、FX-WINDOW連携は未実装で、学習も無効です。
対応するコンソール入力を使わないアプリには、単体変換コマンドを利用してください。

<a id="standalone"></a>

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
上のカスタムツリーの手順でCannaを入れた`build/cli-root`を使います。
Aの起動設定を次の内容へ更新して、A用XDFを作成します。

```sh
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path 'B:\BIN;A:\BIN'
export VIMINIT='set kt=1 nobackup nowritebackup'
A:\BIN\CANNA.X --install
EOF
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
make image WITH_CANNA=0 TREE=build/cli-root OUTPUT=build/canna-edit-a.xdf
```

スクリプトではセミコロンを引用符で囲みます。Fuman上で
`vim -n -T builtin_x68k B:\WORK\JAPAN.TXT`を使い、日本語入力・保存を確認します。
この手順は任意のVim版の互換性や追加ツールを収容できることを保証しません。

<a id="diagnostic"></a>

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

<a id="licenses"></a>

## ライセンスと再配布

Fumanが採用するCanna 3.8p1のローカル変換エンジンと標準Pubdic+辞書は、
Fuman本体とは別の著作物です。CANNA.X全体を「FumanのMITライセンスだけ」として扱わないでください。

| 対象 | 著作権者・条件 | 生成パッケージ／XDF内の原文 |
| --- | --- | --- |
| Cannaエンジン | Canna ProjectおよびNEC Corporationによる許諾条項 | `LICENSES/CANNA.TXT` |
| Pubdic+標準辞書 | Pubdic+ Projectによる独自の許諾条項 | `LICENSES/PUBDIC.TXT` |
| Fuman独自の接続コード・FEP | Fuman68kのMITライセンス | `LICENSES/FUMAN.TXT` |
| リンクされるSDKランタイム | elf2x68k・Newlib・GCC runtimeそれぞれの条件 | `LICENSES/`内の対応文書 |

Cannaの許諾は利用・複製・改変・配布・販売を認めますが、著作権表示と許諾文の保持、
付随文書への記載、著作者・貢献者・NECの名称を事前の書面許可なく宣伝に使わないこと等の条件があります。
無保証・免責の条項も原文に含まれます。Canna ProjectとNECの両方の条項を確認してください。
Canna・NEC・貢献者の名称を使うことは、それらによる推奨を示しません。

Pubdic+は目的を問わず利用・複製・改変・配布を許諾する独立した条件と無保証・免責を持ちます。
一般的なMITテンプレートへの置換はせず、原文を残します。Pubdic+の和文と英文に差がある場合は和文が優先します。

標準ビルドは上流から取得した原文を`build/optional/canna/package/LICENSES/`と生成XDFに格納します。
Cannaを含むXDFやパッケージを配布するときは、CANNA.Xと辞書だけを取り出さず、
`LICENSES/`・README・MANIFESTを含むパッケージ全体を保持してください。独自のツール入りXDFでも同じです。
自分で取得・ビルドする方式でも、配布時の条件はなくなりません。

この手順でビルドするのは採用したエンジン・辞書・Fuman独自の接続コードです。
GPLのcanuumフロントエンドとzipcode生成ツールはビルドしません。
Cannaや辞書を追加・変更する場合は、その追加部分の条件も確認します。
Cannaなし構成でも、Fumanおよび使用するSDKランタイムの条件は残ります。

原文と出自は次を参照してください。

- [Canna 3.8p1リリース](https://github.com/canna-input/canna/releases/tag/release-3.8p1)
- [Canna ProjectとNECの許諾条項](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)
- [Pubdic+の原通知](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT)
- [FumanのMITライセンス](../LICENSE)
- [SDKランタイムの通知](../LICENSES/index.ja.md)

上記の`CANNA.TXT`と`PUBDIC.TXT`は**生成パッケージ／XDF内**のファイル名であり、
このリポジトリへ登録したファイルではありません。上流ソースと原通知はビルド時に取得します。
本節は採用コンポーネントの案内です。適用条件は、この要約ではなく完全な原文を参照してください。
