# Project state

Current focus: the first consumer (Tomba! 2 through psxport) in a real window.

| Item | Status | Evidence / gap |
|---|---|---|
| Report folder lifecycle (open, attach, commit, discard, prune) | verified | `tests/test_bug_report.cpp` |
| `report.json` and `README.md` renderings | verified | `tests/test_bug_report.cpp` |
| Form: load, picture paths, Save/Cancel/keys, rejection | verified | `tests/test_bug_report.cpp` (null renderer and font engine) |
| The form names what goes along; a page after the save says where the report lies | verified | `tests/test_bug_report.cpp`; AVPE looked at both in its own picture at 1080p (2026-12-30) |
| Programmatic fill for keyboardless drivers (`Form::fill`) | verified | `tests/test_bug_report.cpp` |
| Marking where the bug shows (drag on a picture; fractions in `report.json`, spans in `README.md`) | verified | `tests/test_bug_report.cpp` (a drag inside the form's own context, click-is-not-a-mark, where the box is drawn, Clear, commit refusals); not yet used in a real window |
| Form laid out at full width (styled scrollbar) | verified | `tests/test_bug_report.cpp` layout checks; reported collapsed in Tomba! 2 before the fix |
| The last seconds play in the form, and go with the report unless left out | partial | `tests/test_bug_report.cpp` (decoded pictures, loop, the choice, the written file); not yet in a real window, no consumer hands a clip over |
| First consumer: psxport / Tomba! 2 | partial | headless REPL report saved and replayed byte-identical (psxport `docs/project-state.md` S024); the form drawn over a real window is not yet run |
| Gamepad navigation of the form | missing | keyboard and mouse only |
| Hosted CI (Linux, Windows, macOS) | missing | no workflow yet |

## Comparison baseline

Before this library there was no in-app bug report: a player described a bug in chat, with a
screenshot taken by hand and no reproduction.
