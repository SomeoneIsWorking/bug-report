// bug_report::Form — the in-window editor for one lucent::bug_report::Draft, as an RmlUi document.
//
// The form lives in the CONSUMER's RmlUi context: the application keeps its own render interface,
// system interface, fonts, event routing and frame loop, and this class only loads, drives and
// unloads one modal document. It shows every picture attachment (Screenshot / Reference) side by
// side, lists the other attachments, and takes the player's feedback in one text field, whose first
// line is the report's summary.
//
// Pictures are loaded through the context's render interface by file path, so that interface's
// `LoadTexture` must decode the image format the application wrote (PNG in practice).
//
// Under the text a line names everything that goes with the report. After the save, showSaved turns
// the form into a page that says where the report lies.
//
// The last seconds before the report, when the application kept them (lucent/clip.h), play in a
// loop beside the pictures, and the player chooses whether they go with the report.
//
// Keys: Escape cancels; Ctrl+Enter saves. On the page after the save, Escape and Enter close it.
// Mouse: dragging on a picture marks a region the feedback is about (several are allowed);
// "Clear marks" removes them. Marks come back in text() with the typed words.
#pragma once

#include <lucent/bug_report.h>
#include <lucent/clip.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>

namespace Rml {
class Context;
} // namespace Rml

namespace bug_report {

struct FormOptions {
  std::string fontFamily;           // a family the consumer already loaded into RmlUi
  std::string heading = "Feedback"; // the form's title line
  // Kept by the consumer as long as the form exists; none, or one without pictures, shows nothing.
  const lucent::clip::Clip *recording = nullptr;
  // The page after the save. Its button to open the report's folder is there when `openFolder` is.
  std::string savedNote = "Nothing was sent.";
  std::string closeLabel = "Close";
  std::function<void(const std::filesystem::path &folder)> openFolder;
};

class Form {
public:
  enum class Outcome : std::uint8_t {
    Editing,       // the player is still writing
    SaveRequested, // the player pressed Save; the consumer commits the draft
    Cancelled,     // the player cancelled; the consumer discards the draft
    ShowingSaved,  // the page after the save is up
    Closed,        // the player closed that page; the consumer destroys the form
  };

  // Load and show the form for `draft`, focused on its text. The draft must stay open and the
  // context must stay alive while the form exists; destroying the form closes its document. When
  // the document cannot be loaded, loaded() is false and outcome() is Cancelled, so a consumer's
  // ordinary cancel path cleans up.
  Form(Rml::Context &context, const lucent::bug_report::Draft &draft, const FormOptions &options);
  ~Form();
  Form(const Form &) = delete;
  Form &operator=(const Form &) = delete;

  bool loaded() const;
  Outcome outcome() const;
  lucent::bug_report::PlayerText text() const;

  // Plays the recording on by the time since the last call; call it every frame.
  void advance(double seconds);
  // The recording's moment on show, for a consumer that plays its sound along.
  double recordingAt() const;
  // Whether the recording goes with the report: yes until the player leaves it out.
  bool recordingIncluded() const;
  void includeRecording(bool included);
  // Writes the recording into the draft and attaches it, if it is to go along; call it before the
  // commit. Once it is attached the choice is made, and a second call does nothing. False, with
  // `error`, when it could not be written.
  bool attachRecording(lucent::bug_report::Draft &draft, int rate, std::string &error);

  // A save the consumer could not complete (no text, a disk error): show why and return
  // to Editing so the player can fix it.
  void rejectSave(std::string_view reason);

  // The draft was committed to `folder`: say so, in place of the form. The draft and the recording
  // are not needed any more, and text() is empty from here on.
  void showSaved(const std::filesystem::path &folder);

  // Replace what the player typed and marked, for keyboardless drivers (a control channel, a test).
  void fill(const lucent::bug_report::PlayerText &text);

  // Programmatic Save / Cancel, and Close and Open the folder on the page after the save, for
  // keyboardless drivers (a control channel, a test).
  void requestSave();
  void requestCancel();
  void requestClose();
  void requestOpenFolder();

private:
  class Impl;
  std::unique_ptr<Impl> mImpl;
};

} // namespace bug_report
