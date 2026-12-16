# Fuman68k Canna integration

This directory is the development and installation entry point for the standard
Canna Japanese conversion command. It contains original MIT-licensed romaji and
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
No separate Canna repository under the parent's external directory is required.

See [the build and usage instructions](../../docs/canna.md).
The output is a standalone command, not yet a system-wide FEP.
