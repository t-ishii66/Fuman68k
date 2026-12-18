# Fuman68k Canna integration

This directory is the development and installation entry point for the standard
Canna conversion command and experimental DOS-console FEP. It contains original MIT-licensed romaji and
Shift-JIS conversion, candidate UI, target configuration and DOS file adapters.

The standard top-level `make` includes Canna automatically. For individual
component builds:

```sh
make fetch
make build SDK_BIN=/absolute/path/to/m68k-xelf/bin
make dictionaries
make package
```

The build helpers live in `tools/optional/`. Upstream Canna source, dictionaries
and executables stay in ignored `build/optional/canna/`; they are not vendored.
An additional Canna source checkout is not required.

See [the build and usage instructions](../../docs/canna.md).
Without service options, CANNA.X retains its standalone line-based converter
and `-o` new-file output. For the experimental resident DOS-console mode, build an image with
`make WITH_FEP=1` from the repository root, or follow the
[host-side startup recipe](../../docs/XDF-GUIDE.md#startup) to enable
`PROCESS=8 2 1`, then run `A:\BIN\CANNA.X --install` after rebooting.
The same install line in AUTOEXEC.SH returns to SHELL. `A:\BIN\CANNA.X --status` queries the
service; `A:\BIN\CANNA.X --remove` stops it and waits for the resident worker to exit.
Return to SHELL before removal; pending input is discarded.

Use **Ctrl+Space** as the provisional primary Japanese input ON/OFF key.
Ctrl+backslash (Ctrl+¥ on JIS) and HELP remain alternatives.

HELP also toggles the resident console FEP. In MPX68K, set System → Key
Remapping → F11 → Help and press F11 (Fn+F11 on keyboards with media keys).
While the FEP is installed, HELP is reserved for this purpose. This provides a
toggle on hosts that do not forward Control. After removal, HELP has its normal
function-key behavior.

Space converts/cycles candidates, Enter commits without a newline, and another
Enter sends the line. Esc returns to reading, cancels it, then turns off and passes
through when empty. In Vim, enable it in Insert mode and disable before Normal.
Switching DOS input to another foreground process resets preedit and turns it off.

This feature is experimental: short SHELL and native Vim3 input/saving were
tested on MC68000 with 2 MiB and 12 MiB. Larger sessions need more memory.
Vim compatibility targets only the current native
Vim3 build (277,386 bytes). It does not provide direct IOCS keyboard interception,
Human68k-standard FEP control, FX-WINDOW integration or learning.

The optional local-engine diagnostic is packaged separately under
`build/optional/canna/package-diagnostic`; it does not replace the standard
package. See [the separate B-disk procedure](../../docs/canna.md#diagnostic).
