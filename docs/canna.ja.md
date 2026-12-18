# Canna変換コマンドと試験的なコンソールFEP

[English](canna.md)

`CANNA.X`はCannaのローカル変換エンジンと標準Pubdic+辞書を使い、ローマ字から日本語へ変換します。
文節ごとの候補選択とShift-JISでの保存、単体変換コマンド、FumanのDOSコンソール向け常駐FEPを提供します。
一般的なHuman68kのFEP ABIや、IOCSから直接入力するアプリには対応していません。

Cannaは**任意機能**です。既定の`make`はSHELLと外部コマンドLS.X・CAT.X・VIM.Xを含む起動ディスク1枚です。
Cannaを指定すると、プログラムを入れたAと辞書用データディスクBの2枚を作ります。
上流ソースはビルド時に取得し、Gitには同梱しません。本書は開発中の現行版の説明であり、将来変更される可能性があります。

## この文書の案内

| 内容 | このファイル内の節 |
| --- | --- |
| ソースと生成物 | [実装の配置](#integration) |
| Ubuntu・構成選択・オフライン取得 | [ビルド](#build) |
| 追加ファイル・CONFIG.SYS・AUTOEXEC.SH | [カスタムツリー](#custom-tree) |
| 常駐・キー操作・Vim・制限 | [コンソールFEP](#resident) |
| 単体変換・文章の保存 | [単体コマンド](#standalone) |
| Canna＋VimのA/B構成 | [編集用2枚](#editing-disks) |
| CANCHKによる確認 | [診断](#diagnostic) |
| 採用条件・再配布・原文 | [ライセンス](#licenses) |

<a id="integration"></a>

## 実装の配置

`userland/canna/`にはFuman独自のMITライセンスの接続部分を置きます。
ローマ字・Shift-JIS変換、候補UI、常駐FEP、対象機の設定、DOSファイル操作への接続を含みます。
取得・ビルド・ホスト側辞書作成・パッケージ化の補助ツールは`tools/optional/`にあります。
上流ソースと生成物はGit管理対象外の`build/optional/canna/`へ置き、別途チェックアウトする必要はありません。

中間パッケージは引き続き`BIN/CANNA.X`、`SHARE/IME/{CANNA,USER,GROUP}`、`LICENSES/`、
`README.txt`、`MANIFEST.TXT`を含み、8.3形式の名前を使います。
標準の対話用イメージでは`tools/userland_image.py`が分割し、実行ファイルを`A:\BIN\CANNA.X`、
辞書を`B:\SHARE\IME`に置きます。中間パッケージのソース・辞書・通知の配置は変更しません。

<a id="build"></a>

## Ubuntuでのビルド

[ビルドガイド](BUILD.ja.md)のUbuntu環境とSDKを使い、Fumanのソースルートで実行します。
最小の外部コマンドとVimだけなら次の1枚構成です。

```sh
make
```

Cannaを追加する場合は明示します。

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf
```

**A: `build/canna.xdf`**と**B: `build/canna-ime.xdf`**ができます。
両方を挿入してAから起動してください。Bは起動用ではなく辞書データ用です。どちらも書き込み可能な作業コピーを使います。
`make WITH_CANNA=0 OUTPUT=build/minimal.xdf`なら指定したAの1枚だけで、LS.X・CAT.X・Vimは含まれます。

| ビルド | Aの内容 | Bの辞書ディスク | コンソールFEP |
| --- | --- | --- | --- |
| `make` | SHELL・LS.X・CAT.X・Vim | なし | なし |
| `make WITH_CANNA=1 OUTPUT=build/canna.xdf` | 最小ツール＋CANNA.X | `build/canna-ime.xdf` | 手動 |
| `make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf` | 最小ツール＋CANNA.X | `build/fuman-fep-ime.xdf` | 自動 |
| `make PROGRAM=/path/DEMO.X OUTPUT=build/demo.xdf` | 指定アプリ | 既定ではなし | なし |

`PROGRAM=`によるアプリ専用イメージは低レベルの別用途で、対話用環境は自動では入りません。
詳細は[ビルドガイド](BUILD.ja.md)を参照してください。
`WITH_FEP=1`はCannaも有効にします。矛盾する`WITH_CANNA=0`との併用は拒否します。
作成処理は各媒体の容量を確認し、ゲストで変更した媒体の上書きを保護します。
マウント中の媒体を再ビルドしないでください。ホスト側で名前や場所を変えてもゲストのドライブ文字は変わりません。

Canna 3.8p1に固定し、展開前にSHA-256を検証します。初回はネット接続と、ホスト辞書作成用の`build-essential`が必要です。
pipパッケージは不要です。固定アーカイブをオフライン指定する場合:

```sh
make WITH_CANNA=1 OUTPUT=build/canna.xdf CANNA_ARCHIVE=/absolute/path/Canna38p1.tar.xz
```

媒体を作らず構成要素だけ用意する場合は`make canna-package`です。新規に個別作成することもできます。

```sh
make -C userland/canna fetch
make -C userland/canna build SDK_BIN=/absolute/path/to/m68k-xelf/bin
make -C userland/canna dictionaries
make -C userland/canna package
```

`tools/optional/canna.py`も同名の操作を持ちます。`fetch`と`ensure`は`--archive /path/to/Canna38p1.tar.xz`に対応します。
`ensure`は完成済みの構成要素を検証して再利用し、変更分を再構築します。個別コマンドは既存出力を保持します。
置き換えたキャッシュは`build/optional/canna/previous/`へ保持します。ビルド前にはソースをアーカイブと照合します。
辞書には作成時刻が記録されるため独立ビルドの全バイトが一致するとは限らず、マニフェストには実際のハッシュを記録します。
辞書データは約715 KiBです。作成処理はAとBの空き容量を個別に表示します。

<a id="custom-tree"></a>

## カスタムツリーと起動設定

構成ごとに新しい追加ツリーを作り、ASCIIの8.3形式のファイル名を使います。
SHELL.X・FUMAN.SYS・FUMANJNL.SYSと最小コマンドは作成処理が用意するため、重複するコピーを入れません。
Canna中間パッケージ全体をAへコピーせず、`WITH_CANNA=1`による自動分割を使ってください。

```sh
mkdir -p build/cli-root/WORK build/cli-root/TMP
cat > build/cli-root/AUTOEXEC.SH <<'EOF'
path A:\BIN
EOF
make image WITH_CANNA=1 TREE=build/cli-root OUTPUT=build/cli-canna.xdf
```

Aに`build/cli-canna.xdf`、Bに`build/cli-canna-ime.xdf`を挿入します。
同じ追加ファイルでCannaなしにするなら`WITH_CANNA=0`です。LS.X・CAT.X・VimはAに残ります。
`make parts`や`make canna-package`は構成要素の準備だけで、対話用媒体の作成を代替しません。

自前の起動設定でコンソールFEPを自動導入する例:

```sh
printf 'PROCESS=8 2 1\n' > build/cli-root/CONFIG.SYS
printf 'A:\\BIN\\CANNA.X --install\n' >> build/cli-root/AUTOEXEC.SH
make image WITH_CANNA=1 WITH_FEP=0 TREE=build/cli-root OUTPUT=build/cli-fep.xdf
```

生成したA/Bを使います。自前のCONFIG.SYSやAUTOEXEC.SHと自動生成設定が衝突しないよう、`WITH_FEP=0`にします。
常駐入力が不要ならPROCESS設定と導入コマンドを省きます。単体変換は利用できます。

辞書は環境変数`CANNA_HOME`を使い、未指定・空なら`B:\SHARE\IME`です。別の辞書なら起動前に指定します。

```sh
export CANNA_HOME='A:\CUSTOM\IME'
```

単体コマンドの明示的な`-d`はこの設定より優先します。常駐ワーカーは導入時の環境を継承するため、
辞書の変更時は解除して再導入してください。Cannaはコマンドと常駐サービスであり、`DEVICE=CANNA.X`ドライバではありません。

<a id="resident"></a>

## コンソールFEP

書き込み可能なコピーを使い、Bを挿したままにします。コンソールFEP自体はMC68000の2 MiBと12 MiBで確認しています。
Vimの入力・保存確認は採用したVim3.0/x68.7版についてであり、任意の版や全メモリ構成を保証するものではありません。
2 MiBでのVim日本語入力は保証していません。大きい文書や他の常駐プログラムには追加メモリが必要です。

自動起動は次で作成します。

```sh
make WITH_FEP=1 OUTPUT=build/fuman-fep.xdf
```

手動導入の場合は`A:\CONFIG.SYS`に次を設定して再起動します。

```text
PROCESS=8 2 1
```

同梱Vimで編集するか、[追加ツリー](#custom-tree)で再現可能な設定を用意します。
SHELLから実行するか`A:\AUTOEXEC.SH`へ追加します。

```text
A:\BIN\CANNA.X --install
```

導入後はSHELLに戻り、ワーカーが常駐します。`A:\BIN\CANNA.X --status`で確認します。
`--install`なしなら単体の行変換コマンドです。ネットワーク変換サーバーは不要です。
10 MHz機では辞書読込に時間がかかります。PROCESSスケジューリングがない場合は読込前に導入を拒否します。

- **Ctrl+Space**: 当面の日本語入力ON/OFFの基本キーです。Ctrl+バックスラッシュ（JISではCtrl+¥）とHELPも使えます。
- ローマ字でかなを入力し、Backspaceで未確定ローマ字またはかなを削除します。Spaceで変換し、再度押すと候補が変わります。
- 複数文節では左右キーで選択し、`[n/total]`で位置を表示します。
- Enterで改行なしの確定、もう一度EnterでSHELLコマンド実行や改行になります。
- Escで候補から読みに戻り、さらに読みを取消します。未確定文字が空なら入力をOFFにしてアプリにもEscを渡します。

MPX68KではSystem → Key RemappingでF11をHelpに割り当て、F11（またはFn+F11）を使えます。
導入中はHELPを切替用に使い、解除後は通常へ戻します。MAMEがCtrl+Spaceを奪うならnatural keyboardを無効にしてエミュレート側のキー入力を使います。
ホストのキー処理と導入状態は別なので、`CANNA.X --status`で切り分けます。

SHELLでは入力OFFで`echo `を入力し、ONにして`nihongo`、Space、Enter、OFF、Enterで実行します。
VimではInsertモードに入ってからONにし、Normalモードに戻る前にOFFにします。
未確定文字がないときのEscは入力OFFとNormalモードへの復帰を兼ねられます。

同梱Vimは固定した公開ソースから再構築します。既定設定はShift-JIS（`kt=1`）、旧FEP呼出し無効（`fc=0`）、
非対応のバックアップ名を避ける`nobackup nowritebackup`です。`vim FILE`で起動でき、別途エディタのバイナリは不要です。
明示した`VIMINIT`は保持するため、既定設定を置き換える場合はこれらの設定も残してください。
ソースと別ライセンスは[開発ツールガイド](DEVTOOLS.ja.md)を参照してください。

FEPはShift-JISのバイト列を確定し、改行形式はエディタ側の別設定です。
DOS入力先が別プロセスになると未確定入力をリセットしてOFFにします。
編集を終えてSHELLへ戻ってから`A:\BIN\CANNA.X --remove`を実行します。
ワーカーのメモリ・辞書解放を待ち、未確定入力と未消費の確定文字は破棄します。再起動せずに再導入できます。
受け付けないキーや変換失敗時は、読みを維持してベルを鳴らします。

導入時に変換用ヒープ128 KiBを確保して、エディタが隣接メモリを使い切ることを防ぎます。失敗時は入力を奪いません。
辞書キャッシュは512エントリーです。検証した一時コピーの`lib/RK/context.c`を上流の5120から512へ変更し、取得ソース自体は保持します。
マニフェストには原本とコンパイル対象のハッシュを記録します。この固定予算で2 MiBの全文章の変換を保証するものではありません。
所属不明のCANNA-FEPタスクが報告されたら再導入前に再起動してください。推測による強制解放はしません。

IOCS直接入力やHuman68k標準KNJCTRL/FEP互換は未実装で、学習も無効です。
FX-WINDOWの任意Canna機能は[別のローカル接続](#editing-disks)を使い、コンソール常駐サービスの導入では有効になりません。

<a id="standalone"></a>

## 単体コマンド

Canna入りA/Bを挿入して実行します。

```text
A:\BIN\CANNA.X nihongo
A:\BIN\CANNA.X -o JAPAN.TXT nihongo
A:\BIN\CANNA.X -o LETTER.TXT
```

最初は日本語をShift-JISで表示し、次は`JAPAN.TXT`を作ります。ローマ字引数があれば各文節の第1候補を選びます。
`watashihanihonjindesu`のように連続した文を指定でき、空白を含む引数は引用します。
引数がなければ行単位の入力と文節候補を表示します。候補番号とEnterで選択、Enterのみなら表示中の先頭候補、
`n`と`p`でページ変更、`q`でその行を取消します。ローマ字入力で`:q`またはEOFなら終了します。
矢印キーで未確定文字を編集するUIではありません。

全文節の確定後に書き込みます。取消時は書き込まず、ディスクエラー時は途中の新規ファイルが残ることがあります。
出力ファイルは未作成である必要があり、最初の確定行で作成します。改行はCRLFです。
`-o`なしなら確定文字はstdout、案内・候補はstderrへ出します。

別の辞書を明示する例:

```text
A:\BIN\CANNA.X -d A:\CUSTOM\IME -o NEW.TXT
```

優先順位は明示`-d`、`CANNA_HOME`、既定`B:\SHARE\IME`です。
一般的なヘボン式・訓令式、拗音、促音、`n`・`nn`・`n'`、`x`・`l`による小書き、通常の句読点に対応します。
読みはCannaコード単位で255文字までです。未対応・不完全なローマ字やShift-JISにない候補は、黙って置換せず拒否します。
標準UIとエラーは英語です。

学習は無効ですが、初期化で頻度ファイルを書込用に開き、ユーザー・グループディレクトリを作る場合があります。
辞書ディスクも書込可能な作業コピーにしてください。このコマンドはHuman68k FEP制御やFX-WINDOWの入力経路を実装しません。
ネットワーク変換サーバーは不要です。

<a id="editing-disks"></a>

## CannaとVimの編集用2枚

最小構成にも`A:\BIN\LS.X`・`CAT.X`・`VIM.X`とVimのヘルプ・設定・通知が入ります。Cannaだけが追加機能です。

```sh
make WITH_FEP=1 OUTPUT=build/canna-edit.xdf
cp build/canna-edit.xdf build/run-a.xdf
cp build/canna-edit-ime.xdf build/run-b.xdf
```

`run-a.xdf`をドライブ0、`run-b.xdf`をドライブ1に入れ、Aから起動します。
コマンドとVimはA、辞書`SHARE/IME`と通知は起動しないBです。別途VimやB側のエディタツリーを用意する必要はありません。
手動導入なら`WITH_CANNA=1`を使い、[前述の手順](#resident)でPROCESSを設定して導入します。
`vim JAPAN.TXT`でInsertモードに入り、Ctrl+Spaceで変換します。Normalモードに戻る前にOFFにし、`:wq`で保存終了します。
空き容量に応じてどちらのドライブにも作業ファイルを置けますが、Canna使用中にBを取り外さないでください。

ゲスト用GCC・make・ライブラリ一式は[容量と入手性の制限](DEVTOOLS.ja.md#capacity)がある別の参考構成です。
Vimが再現可能になったことはコンパイラ一式の再現を意味しません。Ubuntu用クロスSDKはFuman内では実行できません。

GUIの既定`FX_CANNA=0`も最小コマンドとVimを含むAの1枚です。独自のCanna接続を有効にするには:

```sh
make -C userland/fx-window FX_CANNA=1 OUTPUT=../../build/fx-window-canna image
```

`build/fx-window-canna/fxwin.xdf`をA、`build/fx-window-canna/fxwin-ime.xdf`をBへ挿入します。
コンソール用常駐サービスを導入せず、デスクトップがBの辞書を使います。
`vim FILE`はデスクトップ対応の起動処理を使うので、手動の`-d`や起動スクリプトは不要です。
文字コードはShift-JISです。操作と制限は[FX-WINDOWガイド](fx-window.ja.md)を参照してください。

<a id="diagnostic"></a>

## ローカルエンジンの診断

`CANCHK.X`は別の診断コマンドです。標準の中間パッケージを変更せず、診断パッケージを用意します。

```sh
python3 -B tools/optional/canna.py ensure --with-diagnostic
```

構成要素が完成済みなら`package --with-diagnostic`でも`build/optional/canna/package-diagnostic`を作れます。
個別のpackage操作は既存出力を拒否し、`ensure`は検証・再利用または更新します。
Bの辞書を診断媒体に置き換えず、通常のCanna構成のAへ診断コマンドを追加します。

```sh
mkdir -p build/check-root/BIN build/check-root/LICENSES
cp build/optional/canna/package-diagnostic/BIN/CANCHK.X build/check-root/BIN/
cp -a build/optional/canna/package-diagnostic/LICENSES/. build/check-root/LICENSES/
make image WITH_CANNA=1 TREE=build/check-root OUTPUT=build/canna-check.xdf
```

Aに`build/canna-check.xdf`、Bに`build/canna-check-ime.xdf`を挿し、次を実行します。

```text
A:\BIN\CANCHK.X B:\SHARE\IME
```

この例では明示した辞書パスを使います。省略時は`CANNA_HOME`、未設定・空なら`B:\SHARE\IME`です。
成功時は`CANNA PASS local conversion`と表示します。かんじの候補に漢字が含まれることを、EUC-JPのコード単位で比較します。
これは診断だけで、常駐FEPや外部サーバーは導入しません。
Cannaを含まない最小媒体にはCANCHK.Xは入りません。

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

上流から取得した原文は`build/optional/canna/package/LICENSES/`に格納します。
標準のイメージ作成処理はエンジンをA、辞書をBに分け、それぞれの媒体に適用される通知を保持します。
辞書側にはREADMEとMANIFESTも入ります。2枚組を配布するときは、これらの通知と出自情報も保持してください。
パッケージ全体を1枚のXDFへ収める必要はありませんが、必要な通知を省いて実行ファイルや辞書だけを配布することはできません。
自分で取得・ビルドする方式でも、配布時の条件はなくなりません。

この手順でビルドするのは採用したエンジン・辞書・Fuman独自の接続コードです。
GPLのcanuumフロントエンドとzipcode生成ツールはビルドしません。
Cannaや辞書を追加・変更する場合は、その追加部分の条件も確認します。
Cannaなし構成でも、Fumanおよび使用するSDKランタイムの条件は残ります。
Vimと最小ツールの別条件は[開発ツールのライセンス](DEVTOOLS.ja.md#licenses)を参照してください。

原文と出自は次を参照してください。

- [Canna 3.8p1リリース](https://github.com/canna-input/canna/releases/tag/release-3.8p1)
- [Canna ProjectとNECの許諾条項](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)
- [Pubdic+の原通知](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT)
- [FumanのMITライセンス](../LICENSE)
- [SDKランタイムの通知](../LICENSES/index.ja.md)

上記の`CANNA.TXT`と`PUBDIC.TXT`は**生成パッケージ／XDF内**のファイル名であり、
このリポジトリへ登録したファイルではありません。上流ソースと原通知はビルド時に取得します。
本節は採用コンポーネントの案内です。適用条件は、この要約ではなく完全な原文を参照してください。
