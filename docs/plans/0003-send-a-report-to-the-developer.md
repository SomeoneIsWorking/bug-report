---
id: 3
title: Send a report to the developer
status: planned
created: 2026-12-27
---

# 0003 — Send a report to the developer

User, 2026-12-27: players could be told about the in-game bug report, but there is no way for them to send one. Wanted, perhaps, in all
of the user's ports; on hold until the user says to start.

Proposed design, not yet decided:

1. After saving, the form offers "Send to the developer". It packs the report into one ZIP and shows it in its folder.
2. It opens the browser at the port's GitHub page for a new issue, with title and text filled in: the player's words, game, version,
   system, level.
3. The player drags the ZIP into the page and submits it. GitHub takes no attachment through an address, so this step stays theirs, and
   so does the account.

The ZIP is public once attached. It leaves out the memory state (it holds parts of the game), and paths lose the player's user name.
The picture, a clip small enough for GitHub's size limit, the input recording and the facts go in. Whether a memory card may go in is open.

Open: phones and handhelds without a browser at hand, and players without a GitHub account.
