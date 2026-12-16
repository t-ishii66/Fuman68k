---
title: Third-party license notices
---

# Third-party license notices

Original Fuman68k code is licensed under [MIT](../LICENSE).
External SDK components retain their own license terms:

| Component | License notices |
| --- | --- |
| elf2x68k startup code and wrappers | [BSD-style terms](elf2x68k-src-LICENSE.txt) |
| Newlib 4.5.0.20241231 | [Component notices](COPYING.NEWLIB-4.5.0.20241231.txt) |
| GCC 13.4.0 runtime and support | [GPLv3](GCC-13.4.0-COPYING3.txt) |
| GCC runtime exception | [Runtime Library Exception 3.1](GCC-13.4.0-COPYING.RUNTIME.txt) |

The standard disk additionally includes Canna and Pubdic+ notices as
`LICENSES/CANNA.TXT` and `LICENSES/PUBDIC.TXT`. Their upstream text is available
from [Canna](https://github.com/canna-input/canna/blob/release-3.8p1/COPYRIGHT)
and [Pubdic+](https://github.com/canna-input/canna/blob/release-3.8p1/dic/ideo/pubdic/COPYRIGHT).
These filenames refer to the generated disk; upstream sources are fetched at
build time rather than vendored into this repository.

See [license boundaries and external components](../THIRD_PARTY.md) for
which components are used by the build and how their notices apply.

[Canna and dictionary license summary / 日本語](CANNA.md) describes the included components, original notices and distribution conditions.

Separately supplied guest GCC/make/Vim and supporting tools: [development-tool license summary / 日本語](DEVTOOLS.md).
