# Changelog

## Unreleased

- Include the pinned Canna engine, standard dictionaries and original notices
  when building the default disk; add an experimental resident DOS-console FEP
  with Ctrl+Space input switching.
- Support shell `ls -l`, `-F` and combined options without an external LS.X.
- Add the original `examples/hello` C source and explicit Makefile.
- Document Canna/no-Canna tool disks, A/B floppy layouts, optional guest
  development tools, and their separate redistribution requirements.
- Clarify that the guest-development configuration needs modified tool builds
  whose complete public reproduction inputs are not yet provided.
- Add builtin `test`/`[` conditions, clearer external-LS diagnostics, and
  script-only `export` help.
- Add component-only build targets and preserve guest-modified images during
  ordinary builds; include Fuman/SDK notices in all generated images.
- Show the boot application filename and report Canna dictionary loading; clear
  the complete FEP mode label when switching input state.
- Correct Canna recipe notice duplication and clarify host-side startup setup,
  quoting, script expansion and application-monitor behavior.

## 0.01 — development (2026-12-12)

Initial version: OS, SHELL 0.7.0, standalone build rules and XDF packager.
Original code is licensed under MIT; linked SDK runtimes retain their own terms.

Interactive startup executes `A:\AUTOEXEC.SH` using SHELL script syntax,
replacing the limited FUMAN.RC startup file.

CONFIG.SYS PROCESS enables the background-task DOS interface, including
registration, scheduling, communication, waits and sub-memory managers.
