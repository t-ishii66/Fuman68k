# SASI/SCSIストレージとHDD直接起動

[English](storage.md)

実験段階のストレージモジュールと、読取り用の診断コマンド`STORCHK.X`を用意しています。
実験版の`SCSIDRV.X`は、CONFIG.SYSから明示指定したFAT12領域を読取り専用ドライブとして
登録できます。一般的なHDDのパーティション自動認識や大容量FAT16には未対応です。
SASI経路は引き続き診断用の転送処理のみです。試験用媒体のコピーだけを使ってください。

## SCSI HDDからの直接起動（実験版）

生成するHDDからFumanとSHELLを直接起動します。OS入りフロッピー、Human68kの起動セクター、
COMMAND.Xは使いません。firmwareは含まないため、互換性のある外付けSCSI用firmwareを別途用意し、
起動元を**SCSIターゲットID 0**に設定してください。後述のPIO診断処理とは異なる、firmwareを利用した起動経路です。

最初の対応構成は、**16MiBのHDS内のオフセット32KiBに、1,261,568バイトのFAT12起動領域を1つ**置くものです。
残りの容量は未使用で、ファイル保存容量にはなりません。一般的なHuman68k形式FAT16 HDD、任意の領域構成、
別のターゲットID・セクターサイズ、SASI直接起動には未対応です。

[Ubuntuのビルド環境](BUILD.ja.md)を用意した後、実行します。

```sh
make hdd-image HDD_OUTPUT=build/fuman68k.hds
```

最小外部コマンド群、ソースから再ビルドするVimと通知に加え、独自の`SYS/FDD1.X`を格納します。
既定ではCannaは入りません。中間生成物`build/hdd-volume.xdf`はHDD専用カーネルを含むため、
**フロッピーの起動ディスクには使わないでください**。誤った引き継ぎではファイルシステム初期化前に停止します。
使用する媒体は`.hds`です。

既存ファイル・シンボリックリンクへの出力は拒否します。再ビルド時は新しい`HDD_OUTPUT`を指定するか、
以前のイメージを保存・移動してください。既存HDDのフォーマットは行いません。通常の`make`は引き続き標準XDFを作ります。
構成切替時にはカーネルのオブジェクトを作り直し、互換性のない古い結果を混在させません。

HDSを512バイトセクターのSCSIディスクとしてID 0へ接続し、外付けSCSIを有効にして、
エミュレーター・firmware側でHDD起動を選びます。SHELLの起動までフロッピーは不要です。
MAMEのx68000／IPL 1.0／cz6bs1外付けSCSIで、RAM 4MiB・12MiBを確認しています。
他のエミュレーター・firmware構成は未検証です。

| ドライブ | HDD直接起動時 |
| --- | --- |
| A: | 生成したHDDの起動領域 |
| B: | 物理フロッピー0 |
| C: | 同梱DEVICEドライバ経由の物理フロッピー1 |

生成時にCONFIG.SYSへ`DEVICE=\SYS\FDD1.X`を追加します。最初のDEVICE行として残してください。
物理IOCSのフロッピー番号は変更しません。B/Cには対応する2HD XDFを使い、HDD起動後の最初の挿入にも対応します。
マウント済みC:を内容の異なる媒体へ交換する場合は、この初期版では再起動が必要です。
開いたハンドルを保持したC:の自動再マウントは未対応です。

書込み可能なデータフロッピーを入れた後の操作例です。

```text
pwd
ls -lF A:/BIN
COPY A:/LICENSES/FUMAN.TXT B:/NOTICE.TXT
COPY B:/NOTICE.TXT C:/NOTICE.TXT
```

CONFIG.SYSの設定、AUTOEXEC.SH、自作プログラムは、新しい[追加ツリー](XDF-GUIDE.ja.md)で指定できます。

```sh
make hdd-image TREE=build/my-root HDD_OUTPUT=build/custom.hds
```

`SYS/FDD1.X`は予約名です。追加ツリーのSYSとCONFIG.SYSは大文字で用意してください。
この構成では従来のC:固定のFAT16 Linuxデータ領域用処理を使いません。その処理はフロッピー起動構成に残ります。
今回確認したのはCUIコマンドとスクリプトです。FX-WINDOWのタスク別ファイルセッションと常駐FEPの組込みは、
この最初のHDD起動構成では未対応です。

IPL、転送処理、HDD生成処理、FDD1ドライバは独自のMIT実装です。同梱Vim・SDK実行時ライブラリの通知はLICENSESに保持します。
[外部コンポーネントの条件](../THIRD_PARTY.ja.md)も参照してください。firmwareは別途用意する依存物で、HDSには組み込みません。

## ビルドと試験媒体の準備

[UbuntuでのSDK準備](BUILD.ja.md)を済ませ、リポジトリのルートで実行します。

```sh
make -C userland/storage-check
mkdir -p build/storage-check/tree/BIN
cp build/storage-check/STORCHK.X build/storage-check/tree/BIN/
make TREE=build/storage-check/tree OUTPUT=build/storage-check/console.xdf
```

内容の決まった新しい試験媒体を作成します。既存ファイルは上書きしません。

```sh
python3 tools/mkstorage_fixture.py build/storage-check/sasi.hds --sector-bytes 256 --sectors 16384 --x68scsi-header
python3 tools/mkstorage_fixture.py build/storage-check/scsi.hds --sector-bytes 512 --sectors 8192 --x68scsi-header
```

識別情報と検査データだけの媒体で、ファイルシステムやHDDの起動機能はありません。
`console.xdf`をフロッピードライブ0から起動します。ix68kではSASI用媒体をunit 0、
SCSI用媒体をunit 2へ接続します。同エミュレーターの2つのコントローラは接続媒体を共有します。
次のコマンドを別々に実行します。

```text
STORCHK sasi 0 256 16384
STORCHK scsi 2
```

先頭・連続・中間・末尾のセクターを読み、既知の内容と比較します。
不一致や転送エラーは失敗として終了します。フォーマット、書込みコマンド、バスリセット、
自動再試行は行いません。試験後は元の媒体のハッシュも比較してください。

## CONFIG.SYSからのSCSIドライバ組込み

UbuntuでSDKを準備した後、追加ドライバをビルドします。

```sh
make -C userland/storage-driver
mkdir -p build/storage-driver/tree/SYS build/storage-driver/files
cp build/storage-driver/SCSIDRV.X build/storage-driver/tree/SYS/
printf 'DEVICE=\\SYS\\SCSIDRV.X 2 64 1232\r\n' > build/storage-driver/tree/CONFIG.SYS
printf 'Hello from the SCSI volume\r\n' > build/storage-driver/files/HELLO.TXT
```

上記の検査パターンだけの媒体とは別に、1232セクターのFAT12領域を置いた4MiBの
試験用HDDを新規作成します。リポジトリのルートで実行してください。

```sh
python3 - <<'PYCODE'
from pathlib import Path
import sys
sys.path.insert(0, 'tools')
from data_image import render
volume, _ = render(Path('build/storage-driver/files'))
hdd = bytearray(8192 * 512)
hdd[:8] = b'X68SCSI1'
hdd[8:10] = (512).to_bytes(2, 'big')
hdd[10:14] = (8192).to_bytes(4, 'big')
hdd[64 * 512:64 * 512 + len(volume)] = volume
with Path('build/storage-driver/test.hds').open('xb') as out:
    out.write(hdd)
PYCODE
make WITH_CANNA=0 TREE=build/storage-driver/tree OUTPUT=build/storage-driver/console.xdf
```


後述する修正版ix68kのSCSI ID 2へ`test.hds`を接続し、FD0から`console.xdf`を
起動します。最初に登録された外部ユニットはE:です。シェルから`ls E:/`、
`cat E:/HELLO.TXT`で確認できます。外部ユニットを追加すると後続のドライブ文字を使います。
CONFIG.SYSの引数は、十進数のターゲットID（0～6）、開始位置（物理**512バイト**
セクター単位）、領域の大きさ（論理**1024バイト**セクター単位）です。
この例では32768バイト位置から1232論理セクターを指定します。
パーティションテーブルの走査やHDDからの起動方式の変更は行いません。

対応形式は、物理512バイトのSCSI媒体、FAT12、論理1024バイト/セクター、
1セクター/クラスター、最大1232セクター、FAT数1～2、FATあたり最大2セクター、
ルート最大192項目です。それ以外はINITで拒否し、利用可能なドライブを作りません。
一般的なHuman68k用HDDへの互換性を意味しません。固定媒体専用で、HDDを交換したら
エミュレーターを再起動してください。ドライバは書込み要求を拒否します。
DOSの書込みキャッシュによりWRITEが成功しても、CLOSE/flushでI/Oエラーとなる
場合があります。編集・コンパイル結果の保存先には使わないでください。
標準のディスクビルドでは、この追加ドライバは自動導入されません。

## 転送経路と制限

| モード | インターフェイス | 現在の制限 |
| --- | --- | --- |
| `sasi` | SASIのDATA/STATUSポートを直接使うPIO | READ(6)、LUN 0、明示したgeometry、21ビットのブロックアドレス |
| `scsi` | 内蔵MB89352のTEMP手動ハンドシェイク | READ CAPACITY(10)、READ(10)、イニシエーターID 7、LUN 0 |
| `scsi-iocs` | ファームウェアのIOCS F5 | 認識対象のROM領域だけ、READ(6)、LUN 0、21ビットのブロック範囲 |

`scsi`は内蔵コントローラが`0xE96020`に存在する構成だけで使ってください。
ハードウェアの自動検出やバスエラーからの復帰は行いません。SCSI直接転送は
切断・再接続やリンクコマンドに未対応です。失敗したコマンドが装置側で継続する場合があり、
復旧は呼出し側の明示的な方針で扱います。ポーリング回数には上限がありますが、
実時間のタイムアウトを保証するものではありません。IOCS経路の転送待ちはファームウェアに
依存し、標準の未対応ハンドラは呼び出さず中止します。初期の存在確認ではRAM常駐型の
置換ハンドラを認識しません。

共通層は全範囲とバッファサイズをI/O前に検査し、転送を分割して、途中失敗時にも
完全に受信したセクター数を報告します。全データを受信していても、非ゼロの終了状態はエラーです。
256・512・1024バイトのセクターを受け付けますが、すべての装置やエミュレーターで
各サイズを確認済みという意味ではありません。

新しい転送・媒体作成・診断コードは独立実装のMITライセンスです。Human68kのドライバ、
ファームウェア、抽出したROMデータは含みません。参照仕様は『Inside X68000』のSASI解説
（印刷438～439ページ）と、富士通の[MB87030マニュアル](https://ftpmirror.your.org/pub/misc/bitsavers/components/fujitsu/scsi/MB87030scsiUserMan_May86.pdf)
（手動イニシエーター転送・TEMPレジスター、印刷29・35ページ）などです。

SASI経路は256バイト、SCSI直接制御は512バイトのセクターを使用し、
ローカル修正版ix68kと4MiBの使い捨て試験媒体で読取りを確認しています。
SCSI直接制御には接続中のBSY信号とReset ACK/REQによるACK解除が必要です。
ix68kのcommit `6c58924` はこれらの信号処理の修正が必要で、無修正版は
SCSI直接制御の対応試験環境として扱いません。新しい転送経路の物理実機・
MAME・MPX68Kでの動作は未検証です。
