# bug-report

An in-app bug report for RmlUi C++ applications. The player presses a key, the application
freezes and captures what it knows, and a form inside the application's own window lets the player
describe the bug. The report is saved as a folder anyone (or any agent) can read:

```text
<root>/20261005-142233-tomba-falls-through-the-floor/
  report.json      machine-readable report (format "bug-report/1")
  README.md        the same report for a person
  screen.png ...   whatever the application attached: pictures, input recordings, saves
```

- **`lucent::bug_report::Draft`** (Lucent's `lucent/bug_report.h`) owns one report's folder from the moment it is opened until it is committed
  (renamed to its final name) or discarded (removed). The application writes its captures into
  `draft.path_for(name)` and records them with `attach`.
- **`Form`** is a modal RmlUi document loaded into the application's *own* context. It shows every
  picture attachment side by side, names everything that goes with the report, and collects the feedback in one field (its first line is the summary). After the save it says where the report lies.
- **The application owns** the hotkey, freezing, what to capture, the render interface (which must
  decode the pictures it attaches through `LoadTexture`), fonts, and where `<root>` is.

## Consuming

CMake target `bug_report::bug_report` (C++20). Add it after your own RmlUi and Lucent so it
links `RmlUi::Core` and `lucent::lucent` from the same build; without a `lucent::lucent` target it
adds the shared checkout (`LUCENT_ROOT`, `~/repo/lucent`). Standard RmlUi version: **6.3**. Built on its own (for its
tests) it takes RmlUi from `BUG_REPORT_RMLUI_DIR` or a sibling `../RmlUi` / `../../RmlUi`.

```cpp
lucent::bug_report::Draft::prune_abandoned(root);                 // once, at startup

std::string error;
auto draft = lucent::bug_report::Draft::open(root, "My Game", std::chrono::system_clock::now(), error);
write_png(*draft->path_for("screen.png", error), pixels);
draft->attach("screen.png", lucent::bug_report::AttachmentRole::Screenshot, "The screen", error);
draft->add_fact("frame", std::to_string(frame));
draft->set_reproduction({"Replay the recorded input", {}, "my-game --replay repro.pad"});

bug_report::Form form(*context, *draft, {.fontFamily = "Fira Sans", .recording = &clip}); // the clip is optional
// each frame, while frozen: feed events, form.advance(seconds), update and render the context, then:
switch (form.outcome()) {
case bug_report::Form::Outcome::SaveRequested:
  if (std::optional<std::filesystem::path> saved;
      form.attachRecording(*draft, 12, error) && (saved = draft->commit(form.text(), error))) { form.showSaved(*saved); }
  else { form.rejectSave(error); }
  break;
case bug_report::Form::Outcome::Cancelled:
  draft->discard();
  break;
case bug_report::Form::Outcome::Closed: // the page after the save
  leave_the_form();
  break;
case bug_report::Form::Outcome::ShowingSaved:
case bug_report::Form::Outcome::Editing:
  break;
}
```

Keys in the form: Escape cancels, Ctrl+Enter saves.

### What goes along, and where it lies

- Whatever is attached before the form opens is named under the text by its label, the recording while it is left in, and
  the facts by their names. Attach a log first, with `draft->attach_text("game.log", role, "the log", text, error)`: it
  takes the user's name and home folder out (Lucent's `lucent/privacy.h`), as the draft does with facts, labels and the
  reproduction. The player's own words stay as written.
- `showSaved(folder)` turns the form into a page with the folder's path and "Nothing was sent." (`savedNote`). An
  application that can open a folder gives `openFolder`, and the page has a button for it; `closeLabel` names the other
  button. A consumer that destroys the form at the commit instead shows no page.
- `requestSave`, `requestCancel`, `requestClose`, `requestOpenFolder`, `includeRecording` and `fill` do what the buttons
  and fields do, for a control channel or a test.

### The last seconds

An application that keeps its last seconds (Lucent's `lucent/clip_recorder.h` keeps them) hands them over as `recording`. They
play in a loop beside the pictures, with a button to leave them out. `attachRecording` writes `recording.avi` into the draft, if they are wanted, with the
role `recording`. The form is silent: `recordingAt()` says which moment it shows, for an application that plays the sound along.

## Verifying

`python3 tools/verify.py` — clang-format check, Clang build, clang-tidy, CTest.

Built with AI assistance (Claude and other LLMs).
