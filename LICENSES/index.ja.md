---
title: 外部コンポーネントのライセンス原文
---

# ライセンス原文

[English](index.md)

採用した版と配布時の扱いは[外部コンポーネントとライセンス](../THIRD_PARTY.ja.md)を参照してください。
Cannaと開発ツールの詳細は、それぞれのガイドにまとめています。

- [Cannaと辞書の条件](../docs/canna.ja.md#licenses)
- [開発ツールの条件](../docs/DEVTOOLS.ja.md#licenses)

このリポジトリに保持するSDKの原文は次のとおりです。

- [elf2x68kのBSD系通知](elf2x68k-src-LICENSE.txt)
- [Newlibの各コンポーネントの通知](COPYING.NEWLIB-4.5.0.20241231.txt)
- [GCCのGPLv3](GCC-13.4.0-COPYING3.txt)
- [GCC Runtime Library Exception 3.1](GCC-13.4.0-COPYING.RUNTIME.txt)

標準Vimビルドでは、取得した原通知を`UGANDA.TXT`・`VIMREAD.TXT`・`VIMPORT.TXT`・
`VIMDIFF.TXT`として生成パッケージの`LICENSES`へ保持します。これらはビルド時に
原ソースアーカイブから取り出すもので、この索引へ複製しません。完全な対応ソース一式と
再ビルド手順は[ゲストツール](../docs/DEVTOOLS.ja.md#inputs)を参照してください。

LS/CAT・Vim接続コードを含むFuman独自のコードには[MIT](../LICENSE)を適用します。
法的な原文は元の言語のまま保持します。この案内で原文を置き換えるものではありません。
