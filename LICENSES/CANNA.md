# Canna and dictionary license notices / Canna・辞書のライセンス

## 日本語

Fumanが採用するCanna 3.8p1のローカル変換エンジンと標準辞書は、
Fuman本体とは別の著作物です。CANNA.X全体を「FumanのMITライセンスだけ」として扱わないでください。

| 対象 | 著作権者・条件 | 生成XDF内の原文 |
| --- | --- | --- |
| Cannaエンジン | Canna ProjectおよびNEC Corporationによる許諾条項 | `LICENSES/CANNA.TXT` |
| Pubdic+標準辞書 | Pubdic+ Projectによる独自の許諾条項 | `LICENSES/PUBDIC.TXT` |
| Fuman独自の接続コード・FEP | Fuman68kのMITライセンス | `LICENSES/FUMAN.TXT` |
| リンクされるSDKランタイム | elf2x68k・Newlib・GCC runtimeそれぞれの条件 | XDFの`LICENSES/`内の対応文書 |

Cannaの許諾は利用・複製・改変・配布・販売を認めますが、著作権表示と許諾文の保持、
付随文書への記載、著作者・貢献者・NECの名称を事前の書面許可なく宣伝に使わないこと等の条件があります。
無保証・免責の条項も原文に含まれます。Canna ProjectとNECの両方の条項を確認してください。

Pubdic+は目的を問わず利用・複製・改変・配布を許諾する独立した条件と無保証・免責を持ちます。
一般的なMITテンプレートへの置換はせず、原文を残します。Pubdic+の和文と英文に差がある場合は和文が優先します。

標準ビルドは上流から取得した原文を`build/optional/canna/package/LICENSES/`と生成XDFに格納します。
Cannaを含むXDFやパッケージを配布するときは、CANNA.Xと辞書だけを取り出さず、
`LICENSES/`・README・MANIFESTを含むパッケージを保持してください。
この手順で配布対象になるのは採用したエンジン・辞書・接続コードであり、
GPLのcanuumフロントエンドとzipcode生成ツールはビルドしません。
Cannaや辞書を追加・変更する場合は、その追加部分の条件も確認します。
Cannaなし構成でも、Fumanおよび使用するSDKランタイムの条件は残ります。

これは採用コンポーネントの案内です。適用条件は以下の原文を参照してください。

## English

Canna 3.8p1's local engine, Pubdic+ dictionaries and Fuman's original integration
are separate works. CANNA.X is not covered solely by Fuman's MIT license.

- The Canna Project and NEC permission clauses allow use, copying, modification,
  distribution and sale subject to retaining copyright and permission notices,
  including them in supporting documentation, and restrictions on using the
  authors', contributors' and NEC's names in advertising without prior written
  permission. Preserve the warranty/liability disclaimers and both clauses.
- Pubdic+ has its own permission and disclaimer text. Retain that text rather
  than substituting a generic MIT template. Its Japanese notice takes precedence
  if the Japanese and English versions differ.
- Fuman's original integration/FEP is MIT. Linked SDK runtime components retain
  their separate terms; see [component boundaries](../THIRD_PARTY.md).

The build copies original Canna/Pubdic+ notices into the generated package and
XDF as `LICENSES/CANNA.TXT` and `LICENSES/PUBDIC.TXT`. Keep LICENSES, README and
MANIFEST with redistributed packages, including custom tool XDFs. The GPL canuum
frontend and zipcode-generation tools are not built by this recipe. Additional
components retain their own terms. A no-Canna image still has Fuman/SDK terms.

## Original terms / 原文

- [Canna 3.8p1: Canna Project and NEC clauses](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)
- [Pubdic+ Japanese and English notice](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT)
- [Fuman MIT](../LICENSE)
- [SDK notices](index.md)

`CANNA.TXT` and `PUBDIC.TXT` above name files **inside the generated package/XDF**,
not files checked into this repository. Upstream source and notices are obtained
at build time. The complete original notices, rather than this summary, govern.
