# Changelog

[日本語](CHANGELOG.ja.md)

## Unreleased

- Add an experimental generated SCSI-ID0 HDD boot profile with a bounded FAT12 volume, native IPL, protected image creation and HDD-A/FD0-B/FD1-C drive assignments.

- Assign the boot floppy to A: and the other floppy to B:, including physical-drive-1 startup. Keep physical media identities stable and use logical letters in the startup PSP.

- Add original Human-style file, directory, search, comparison and text commands to the standard disk. Accept case-insensitive SHELL built-in names and CHDIR/CD..; document the supported Human68k command subset.

- Skip desktop and window pixels hidden by opaque upper windows; update Files surfaces without clearing unchanged cells.

- Draw cached adjacent ASCII cells together and skip Files toolbar buttons outside the repaint area.

- Batch Files directory scans and publish completed listings directly to GUI cells; repaint only the affected window. Reduce shared file-session copies and timer deadline scans, and notify blocked terminal readers and writers when I/O becomes ready.

- Retain mouse button edges and timestamps in an independent FX input task, and repaint only changed Files selection rows so short double-clicks can open folders and applications during drawing.


- Include external CP, MV, RM, MKDIR and RMDIR in minimum command disks.


- Make the standard command disk a single A image with external LS, CAT and source-rebuilt Vim3, help and notices. Resolve all `ls` forms through external LS.X.
- Make Canna opt-in: keep its executable on A and generate a separate dictionary B image. Apply the same layout to FX-WINDOW.


- Use a sixteen-level gray palette in FX-WINDOW; include desktop labels in icon
  click targets and add graphical Files controls, row highlighting and double-click opening.

- Add an experimental grayscale FX-WINDOW desktop with two application
  workers, terminal text selection/paste and a bounded Files browser with
  preview, exclusive file copies, rename and directory creation.

- Add `Free and Open Source | MIT License | 2026` below the boot banner.
- Reject resident Canna installation before dictionary loading when PROCESS
  scheduling is unavailable.
- Separate English and Japanese guides and consolidate each topic's setup,
  usage and licensing in its own guide.
- Include the pinned Canna engine, standard dictionaries and original notices
  when explicitly requested; add an experimental resident DOS-console FEP
  with Ctrl+Space input switching.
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

- Add `make image TREE=...`, standard `WITH_FEP=1` startup images, and an
  offline `CANNA_ARCHIVE` input. Keep diagnostic Canna packages separate from
  the standard package and document a separate CANCHK disk.
- Add interactive `set` environment inspection and distinguish editing-only
  Canna/Vim disks from guest-development reference layouts that do not fit
  the named full tool set with notices.
- Restore the console FEP status area when disabling or removing input.
- Accept forward-slash file paths while preserving Shift-JIS filename bytes
  and the documented EXEC attached-option behavior.
- Identify rejected PROCESS settings separately from DEVICE failures.
- Use tar directly for the verified SDK archive on Ubuntu.

## 0.01 — development (2026-12-12)

Initial version: OS, SHELL 0.7.0, standalone build rules and XDF packager.
Original code is licensed under MIT; linked SDK runtimes retain their own terms.

Interactive startup executes `A:\AUTOEXEC.SH` using SHELL script syntax,
replacing the limited FUMAN.RC startup file.

CONFIG.SYS PROCESS enables the background-task DOS interface, including
registration, scheduling, communication, waits and sub-memory managers.
