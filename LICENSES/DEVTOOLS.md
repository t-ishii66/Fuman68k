# Guest development-tool licenses / 開発ツールのライセンス

## 日本語

開発ツール入りXDFは、Fumanのビルド時に別途用意したプログラムを組み合わせる構成です。
ツールをFumanのMITへ変更するものではありません。ここで説明する版以外は、その版の原文を確認してください。
ビルド時に自分で取得する形でも、生成したXDFを他者へ配布するなら各ツールの配布条件が適用されます。

| 構成要素 | 対象とする版・条件 | XDF／配布物に残すもの |
| --- | --- | --- |
| Fuman・SHELL・Hello World例 | MIT | LICENSE、著作権・許諾文 |
| GCC driver/CPP | GCC 1.30 Tool#2／gcc1p p8由来の移植版。GPL-2.0-or-laterの組合せ | COPYING、各ソースの表示、対応する完全な移植ソース・差分・ビルド手順 |
| GCC CC1 | GCC 1.42由来。GNU GPL（原ソースの版指定とCOPYINGを保持） | 対応ソース・生成ソースの再生成手順・移植差分・COPYING |
| GNU make | 3.79 human68k-1.4由来。GPL、付属glob等には個別のLGPL条項もある | COPYING・COPYING.LIB等、変更した部分を含む対応ソース・ビルド手順 |
| Vim3 | Vim 3.0／x68.7由来。原uganda.txtのpublic-domain表記と各ソース・移植文書 | uganda.txt、作者・移植者の文書、リンクruntimeの通知。現行Vimの条件へ置き換えない |
| HAS060X | 2.0.3。HAS060の配布規定を引き継ぐ独自条件 | 原版・改造版の説明と必要な原アーカイブ。MIT/GPLと決めつけない |
| HLKX | 1.1.0。原HLKの配布規定を引き継ぐ独自条件 | 原文・アーカイブ中の必要ファイルを保持。営利目的の配布不可、配布経費は可という条件に注意 |
| PD LIBC／CRT／headers | Project LIBC 1.1.32。原文のPDS宣言 | 採用版のREADME・各ファイルの表示。追加ファイルの別条件も確認 |
| p8 LIBGNU | GPL-2.0-or-laterと、その版に付属するruntimeリンク例外 | COPYING、libgccの原READMEと例外文・対応ソース。現行GCCの例外文で置き換えない |
| 補助headersを追加する場合 | 例：kg68k/cheadersは0BSD | その版の原通知と追加ファイルの条件 |
| ツールへリンクしたSDK runtime | elf2x68k BSD系、Newlib各条項、GCC runtime GPL＋適用例外 | 実際にリンクした版の通知。Ubuntu用SDKと旧guest LIBGNUを混同しない |
| Cannaを追加する場合 | Canna Project／NEC、Pubdic+等 | [Cannaの原通知と条件](CANNA.md) |

GNUツールの実行ファイルを配布するときは、ライセンス名だけを書くのでは足りません。
採用ライセンスの方法に従い、対応するソース・変更・ビルド用資材も提供します。
この構成ではXDFと一緒にソース一式を添える方式を基本とし、別版の上流ソースへのリンクだけを
「対応ソース」の代わりにはしません。完全な通知・対応ソース・必要な原アーカイブを
XDFと一緒にホスト側の配布アーカイブへまとめます。作成ツールは各ディスクへ
Fuman・選定SDKの基本通知を自動追加します。この機能を無効化して容量を回避する方法はありません。
追加ツール自身が要求する通知の配置も守ってください。

以下の完全な参考ツール一式は、現在の2枚構成では基本通知を追加する空きがありません。
[DEVTOOLSの容量制約](../docs/DEVTOOLS.ja.md#容量と利用できる範囲)を確認し、
配布可能・収容可能なツール構成を別途用意するまで、実行可能な開発キットとは扱わないでください。

ホスト側配布物の例（自分が実際に用意した内容を収録します）:

```text
release/
  dev-a.xdf
  dev-b.xdf
  LICENSES/           # 各componentの原文
  SOURCES/           # 実行ファイルに対応するソース・差分・生成手順
  BUILD/             # ビルドスクリプト・版・必要SDKの説明
  ORIGINAL/          # 配布規定上必要な完全な原アーカイブ
  COMPONENTS.TXT     # 版・出自URL・ファイルhash・変更点との対応
```

この表は開発版の参考構成です。全体を無条件の「MIT開発キット」や、商用再配布可能な一式とは扱いません。
特にHLKを含む場合は独自の非営利配布条件が残ります。別のリンカーへ置き換える場合も互換試験が必要です。

HELLO.Cや自作プログラムのソースのライセンスと、使用したコンパイラーのライセンスは別です。
生成されたHELLO.Xについては、リンクされたCRT・LIBC・LIBGNU等の実際の条項と例外を確認してください。
新しいGCC Runtime Library Exceptionを、異なる古いruntimeへ自動適用することはできません。

## English

The guest-development image combines separate works at build time; it is not
an MIT relicensing of GCC, make, Vim, assembler, linker or libraries. For the
reference versions above, retain original notices and the applicable GNU
COPYING/COPYING.LIB texts, provide corresponding modified sources and build
materials when distributing GNU executables, and preserve required original
archives. A link to unrelated upstream sources is not a matching source release.

Vim3's old public-domain statement does not cover its separately linked SDK
runtime. PD LIBC's original PDS declaration does not cover arbitrary added files.
LIBGNU has its own GPL and historical linking exception; the modern GCC runtime
exception is not a replacement. HAS060X follows HAS060's original conditions.
HLKX retains noncommercial-distribution terms and requirements to keep archive
contents complete, so the combined kit is not unconditionally commercially
redistributable. Compiler licensing and the terms of libraries linked into a
user program are separate questions. Canna retains [its own terms](CANNA.md).

Keep the actual tool versions, provenance URLs, hashes, local modifications,
complete source/build materials, runtime notices and original archives with the
release as illustrated above. The builder still places basic Fuman/SDK notices
inside every image; external copies do not disable that requirement. The complete
named reference kit has no room for those notices in its current two-image
layout. See [capacity limits](../docs/DEVTOOLS.md#capacity-boundary); it is not
a ready-to-distribute development kit. This summary does not replace original terms.

<a id="sources"></a>

## Sources / 原文・出自

- [gcc1p source and licensing](https://github.com/kg68k/gcc1p) and [p8](https://github.com/kg68k/gcc1p/releases/tag/p8)
- [GNU make source archives](https://ftp.gnu.org/gnu/make/) — guest port changes require their own matching source
- [Vim 3.0 original source archive](https://ftp.nluug.nl/pub/vim/unix/vim-3.0.tar.gz) — retain the x68.7 port notices too
- [HAS060X distribution terms](https://github.com/kg68k/has060xx#license)
- [HLKX distribution terms](https://github.com/kg68k/hlkx#license)
- [Project LIBC source and original PDS statement](https://github.com/kg68k/libc-src#license)
- [Supplemental headers](https://github.com/kg68k/cheaders#license)
- [Fuman and SDK component boundaries](../THIRD_PARTY.md)
