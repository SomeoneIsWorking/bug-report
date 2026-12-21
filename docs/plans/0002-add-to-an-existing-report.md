---
id: 0002
title: Add a new report to an existing one
status: planned
created: 2026-12-22
---

# Add a new report to an existing one

Asked for 2026-12-22 (Fedora), as an idea to keep: some reports continue an earlier one or are more evidence for it,
but the form can only file separate reports, so the link between them is lost.

## Design

- The form gets an "Add to" choice: a new report (the default), or one of the recent reports of this game, listed by
  summary, time and thumbnail, newest first.
- An added report is still captured whole, with its own pictures, marks, state and text. Its `report.json` names the
  report it belongs to (`parent`, the id of the first one), so no earlier folder is rewritten.
- Adding to a report that itself has a parent uses that parent, so a group is one level deep.
- re-harness `feedback_inbox.py list` prints a group together under its first report. An addition to a report already
  recorded lists again, with the record the first one went into.

## Done when

In a running game, a second report is filed under the first, and the inbox lists the two as one.
