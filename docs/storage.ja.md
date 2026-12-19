# SASI/SCSIの読取り専用転送試験

[English](storage.md)

実験段階のストレージモジュールと、読取り用の診断コマンド`STORCHK.X`を用意しています。
**まだCONFIG.SYSから常駐させるブロックドライバではありません。**
パーティションのマウントやDOSドライブの追加は行わず、既存のHDDファイルシステムの
制限も変わりません。試験用媒体のコピーだけを使ってください。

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
