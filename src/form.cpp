#include "bug_report/form.h"

#include "film.h"

#include <lucent/bug_report.h>
#include <lucent/text.h>

#include <RmlUi/Core.h>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace bug_report {

using lucent::bug_report::Attachment;
using lucent::bug_report::Draft;
using lucent::bug_report::is_picture;
using lucent::bug_report::Mark;
using lucent::bug_report::PlayerText;
using lucent::bug_report::Report;

namespace {

// Text and attribute values carried into RML. The player's own text never goes through here: it
// lives in form controls and is read back with GetValue.
std::string escapeRml(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  for (const char ch : text) {
    switch (ch) {
    case '&':
      out += "&amp;";
      break;
    case '<':
      out += "&lt;";
      break;
    case '>':
      out += "&gt;";
      break;
    case '"':
      out += "&quot;";
      break;
    case '\'':
      out += "&#39;";
      break;
    default:
      out += ch;
      break;
    }
  }
  return out;
}

constexpr std::string_view kStyle = R"(
body {
  width: 100%;
  height: 100%;
  background-color: #000000b8;
  color: #e9e9ee;
  font-size: 16dp;
}
#panel {
  position: absolute;
  left: 3%;
  right: 3%;
  top: 3%;
  bottom: 3%;
  padding: 16dp 20dp;
  background-color: #1b1c21f4;
  border: 1dp #4b4e5c;
  border-radius: 8dp;
  overflow-y: auto;
}
/* RmlUi draws a scrollbar only from these rules; an overflow box whose scrollbar has no styled size
   gives its content no width at all. */
scrollbarvertical {
  width: 10dp;
}
scrollbarvertical slidertrack {
  background-color: #00000040;
}
scrollbarvertical sliderbar {
  background-color: #4b4e5c;
  border-radius: 4dp;
}
scrollbarvertical sliderarrowdec, scrollbarvertical sliderarrowinc {
  height: 0;
}
h1 {
  display: block;
  font-size: 22dp;
  font-weight: bold;
  margin-bottom: 12dp;
}
#pictures {
  display: flex;
  flex-direction: row;
  flex-wrap: wrap;
  justify-content: space-between;
}
.picture {
  display: block;
  margin-bottom: 10dp;
}
/* Its width is set from its picture's shape (Form::Impl::fitFrames); marks are measured on it. */
.frame {
  display: block;
  position: relative;
  border: 1dp #4b4e5c;
  cursor: crosshair;
}
.frame img {
  display: block;
  width: 100%;
}
.film {
  display: block;
  border: 1dp #4b4e5c;
}
bug-report-film {
  display: block;
  width: 100%;
  height: 100%;
}
.left-out .film {
  opacity: 0.25;
}
.picture button {
  margin: 6dp 0 0 0;
  padding: 4dp 12dp;
}
.mark {
  position: absolute;
  border: 2dp #ff5050;
  background-color: #ff505033;
}
.caption {
  display: block;
  color: #a9abb8;
  font-size: 14dp;
  margin-top: 4dp;
}
label {
  display: block;
  color: #a9abb8;
  font-size: 14dp;
  margin-top: 10dp;
  margin-bottom: 4dp;
}
textarea {
  display: block;
  box-sizing: border-box;
  width: 100%;
  padding: 6dp 8dp;
  background-color: #0e0f13;
  border: 1dp #565a69;
  border-radius: 4dp;
  color: #f2f2f6;
  height: 9em;
}
textarea:focus {
  border-color: #7fa8ff;
}
#contents {
  display: block;
  color: #a9abb8;
  font-size: 14dp;
  margin-top: 10dp;
}
#folder {
  display: block;
  margin: 10dp 0;
  padding: 6dp 8dp;
  background-color: #0e0f13;
  border-radius: 4dp;
  word-break: break-word;
}
#error {
  display: block;
  color: #ff8a80;
  margin-top: 8dp;
}
#actions {
  display: flex;
  flex-direction: row;
  justify-content: flex-end;
  align-items: center;
  margin-top: 12dp;
}
#hint {
  color: #8b8d99;
  font-size: 14dp;
  margin-right: 16dp;
}
button {
  display: inline-block;
  padding: 7dp 18dp;
  margin-left: 8dp;
  border-radius: 4dp;
  background-color: #33353f;
  color: #f2f2f6;
  cursor: pointer;
}
button:hover, button:focus {
  background-color: #454857;
}
button#save, button#close {
  background-color: #2f66d6;
}
button#save:hover, button#save:focus, button#close:hover, button#close:focus {
  background-color: #4078ea;
}
)";

std::string buildDocument(const Report &report, const FormOptions &options) {
  std::string rml = "<rml><head><title>";
  rml += escapeRml(options.heading);
  rml += "</title><style>";
  rml += kStyle;
  rml += "body { font-family: \"";
  rml += escapeRml(options.fontFamily);
  rml += "\"; }</style></head><body><div id=\"panel\"><h1>";
  rml += escapeRml(options.heading);
  rml += "</h1><div id=\"pictures\">";
  for (const Attachment &attachment : report.attachments) {
    if (!is_picture(attachment.role)) {
      continue;
    }
    rml += "<div class=\"picture\"><div class=\"frame\"><img src=\"";
    rml += escapeRml(attachment.file);
    rml += "\"/></div><span class=\"caption\">";
    rml += escapeRml(attachment.label);
    rml += "</span></div>";
  }
  if (options.recording != nullptr && !options.recording->frames.empty()) {
    rml += "<div class=\"picture\" id=\"recording\"><div class=\"film\"></div>"
           "<span class=\"caption\" id=\"recording-state\"></span>"
           "<button id=\"include\"></button></div>";
  }
  rml += "</div>"
         "<label for=\"feedback\">What happened, or what to change</label>"
         "<textarea id=\"feedback\"></textarea>";
  rml += "<span id=\"contents\"></span><span id=\"error\"></span>"
         "<div id=\"actions\"><span id=\"hint\">Drag on a picture to mark it &#183; Esc cancel "
         "&#183; Ctrl+Enter save</span><button id=\"clear\">Clear marks</button>"
         "<button id=\"cancel\">Cancel</button><button id=\"save\">Save</button></div>"
         "</div></body></rml>";
  return rml;
}

// What goes with the report, for the line that says so: its files by their labels, then the names
// of its facts. `recording` is empty when none goes along.
std::string contentsOf(const Report &report, const std::string &recording) {
  std::string out = "In the report: the words";
  const auto pictures = std::ranges::count_if(report.attachments, [](const Attachment &entry) {
    return is_picture(entry.role);
  });
  if (pictures > 0) {
    out += ", " + lucent::text::counted(static_cast<std::size_t>(pictures), "picture");
  }
  if (!recording.empty()) {
    out += ", " + recording;
  }
  for (const Attachment &attachment : report.attachments) {
    // The recording joins the attachments at the save; it is named above.
    if (!is_picture(attachment.role) &&
        attachment.role != lucent::bug_report::AttachmentRole::Recording) {
      out += ", " + (attachment.label.empty() ? attachment.file : attachment.label);
    }
  }
  for (std::size_t i = 0; i < report.facts.size(); ++i) {
    out += (i == 0 ? "; also: " : ", ") + report.facts[i].name;
  }
  return out;
}

std::string buildSavedPage(const std::filesystem::path &folder, const FormOptions &options) {
  std::string rml = "<h1>Saved</h1><span>The report is in this folder:</span><span id=\"folder\">";
  rml += escapeRml(lucent::text::utf8(folder));
  rml += "</span><span id=\"note\">";
  rml += escapeRml(options.savedNote);
  rml += "</span><div id=\"actions\">";
  if (options.openFolder) {
    rml += "<button id=\"open-folder\">Open the folder</button>";
  }
  rml += "<button id=\"close\">";
  rml += escapeRml(options.closeLabel);
  rml += "</button></div>";
  return rml;
}

// The nearest picture frame at or above `element`, or null.
Rml::Element *frameOf(Rml::Element *element) {
  for (; element != nullptr; element = element->GetParentNode()) {
    if (element->IsClassSet("frame")) {
      return element;
    }
  }
  return nullptr;
}

double clamp01(double value) {
  return value < 0 ? 0 : (value > 1 ? 1 : value);
}

// The id of the nearest element at or above `element` that has one of the action ids.
std::string actionOf(Rml::Element *element) {
  for (; element != nullptr; element = element->GetParentNode()) {
    const Rml::String &id = element->GetId();
    if (id == "save" || id == "cancel" || id == "clear" || id == "include" || id == "close" ||
        id == "open-folder") {
      return id;
    }
  }
  return {};
}

} // namespace

class Form::Impl final : public Rml::EventListener {
public:
  Impl(Rml::Context &context, const Draft &draft, const FormOptions &options)
      : mOptions(options), mReport(draft.report()) {
    // The document's URL sits inside the draft directory, so each picture's relative src resolves
    // to the file the application wrote there (RmlUi joins src onto the document's directory).
    const std::string url = (draft.directory() / "bug-report.rml").generic_string();
    mDocument = context.LoadDocumentFromMemory(buildDocument(draft.report(), options), url);
    if (mDocument == nullptr) {
      mOutcome = Outcome::Cancelled;
      return;
    }
    for (const Rml::EventId id : kEvents) {
      mDocument->AddEventListener(id, this, id == Rml::EventId::Keydown);
    }
    // The frames were written in attachment order, one per picture, so each one's picture is known.
    Rml::ElementList frames;
    mDocument->GetElementsByClassName(frames, "frame");
    std::size_t next = 0;
    for (const Attachment &attachment : draft.report().attachments) {
      if (is_picture(attachment.role) && next < frames.size()) {
        mFrames.push_back({frames[next++], attachment.file});
      }
    }
    fitFrames();
    addFilm(options.recording);
    showContents();
    mDocument->Show(Rml::ModalFlag::Modal, Rml::FocusFlag::Document);
    if (Rml::Element *feedback = mDocument->GetElementById("feedback")) {
      feedback->Focus();
    }
  }

  ~Impl() override {
    if (mDocument == nullptr) {
      return;
    }
    for (const Rml::EventId id : kEvents) {
      mDocument->RemoveEventListener(id, this, id == Rml::EventId::Keydown);
    }
    mDocument->Close();
  }

  Impl(const Impl &) = delete;
  Impl &operator=(const Impl &) = delete;
  Impl(Impl &&) = delete;
  Impl &operator=(Impl &&) = delete;

  void ProcessEvent(Rml::Event &event) override {
    if (mOutcome == Outcome::ShowingSaved) {
      processSavedPage(event);
      return;
    }
    if (mOutcome != Outcome::Editing) {
      return;
    }
    switch (event.GetId()) {
    case Rml::EventId::Mousedown:
      beginMark(event);
      return;
    case Rml::EventId::Mousemove:
      dragMark(event);
      return;
    case Rml::EventId::Mouseup:
      endMark(event);
      return;
    case Rml::EventId::Click: {
      const std::string action = actionOf(event.GetTargetElement());
      if (action == "save") {
        mOutcome = Outcome::SaveRequested;
      } else if (action == "cancel") {
        mOutcome = Outcome::Cancelled;
      } else if (action == "clear") {
        clearMarks();
      } else if (action == "include") {
        includeRecording(!mIncluded);
      }
      return;
    }
    default:
      break;
    }
    const auto key = static_cast<Rml::Input::KeyIdentifier>(
        event.GetParameter<int>("key_identifier", Rml::Input::KI_UNKNOWN));
    const bool ctrl = event.GetParameter<int>("ctrl_key", 0) != 0;
    if (key == Rml::Input::KI_ESCAPE) {
      mOutcome = Outcome::Cancelled;
      event.StopPropagation();
    } else if (key == Rml::Input::KI_RETURN && ctrl) {
      mOutcome = Outcome::SaveRequested;
      event.StopPropagation();
    }
  }

  bool loaded() const {
    return mDocument != nullptr;
  }
  const std::vector<Mark> &marks() const {
    return mMarks;
  }
  Outcome outcome() const {
    return mOutcome;
  }
  void setOutcome(Outcome outcome) {
    if (mDocument != nullptr && mOutcome == Outcome::Editing) {
      mOutcome = outcome;
    }
  }

  std::string valueOf(const char *id) const {
    if (mDocument == nullptr) {
      return {};
    }
    auto *control = rmlui_dynamic_cast<Rml::ElementFormControl *>(mDocument->GetElementById(id));
    return control != nullptr ? control->GetValue() : std::string();
  }

  void setValue(const char *id, const std::string &value) {
    if (mDocument == nullptr) {
      return;
    }
    if (auto *control =
            rmlui_dynamic_cast<Rml::ElementFormControl *>(mDocument->GetElementById(id))) {
      control->SetValue(value);
    }
  }

  void advance(double seconds) {
    if (mFilm == nullptr || mClip->seconds <= 0) {
      return;
    }
    mAt = std::fmod(mAt + std::max(seconds, 0.0), mClip->seconds);
    mFilm->show(mAt);
  }
  double recordingAt() const {
    return mAt;
  }
  bool recordingIncluded() const {
    return mFilm != nullptr && mIncluded;
  }
  void includeRecording(bool included) {
    if (mFilm == nullptr || mAttached) {
      return;
    }
    mIncluded = included;
    showChoice();
  }

  bool attachRecording(Draft &draft, int rate, std::string &error) {
    if (!recordingIncluded() || mAttached) {
      return true;
    }
    constexpr std::string_view kFile = "recording.avi";
    const std::optional<std::filesystem::path> path = draft.path_for(kFile, error);
    if (!path || !lucent::clip::write_avi(*mClip, rate, *path, error) ||
        !draft.attach(kFile, lucent::bug_report::AttachmentRole::Recording, lastSeconds(), error)) {
      return false;
    }
    mAttached = true;
    showChoice();
    return true;
  }

  void showSaved(const std::filesystem::path &folder) {
    if (mDocument == nullptr) {
      return;
    }
    // Everything that pointed into the form goes with its elements.
    mDrag = Drag{};
    mFrames.clear();
    mBoxes.clear();
    mMarks.clear();
    mFilm = nullptr;
    mFolder = folder;
    mDocument->GetElementById("panel")->SetInnerRML(buildSavedPage(folder, mOptions));
    mDocument->GetElementById("close")->Focus();
    mOutcome = Outcome::ShowingSaved;
  }
  void closeSaved() {
    if (mOutcome == Outcome::ShowingSaved) {
      mOutcome = Outcome::Closed;
    }
  }
  void openFolder() {
    if (mOutcome == Outcome::ShowingSaved && mOptions.openFolder) {
      mOptions.openFolder(mFolder);
    }
  }

  void rejectSave(std::string_view reason) {
    if (mDocument == nullptr || mOutcome == Outcome::ShowingSaved) {
      return;
    }
    if (Rml::Element *error = mDocument->GetElementById("error")) {
      error->SetInnerRML(escapeRml(reason));
    }
    mOutcome = Outcome::Editing;
  }

private:
  static constexpr Rml::EventId kEvents[] = {Rml::EventId::Click, Rml::EventId::Keydown,
                                             Rml::EventId::Mousedown, Rml::EventId::Mousemove,
                                             Rml::EventId::Mouseup};
  // Below this fraction of a picture's width or height a press is a click, not a mark.
  static constexpr double kMinimumMark = 0.01;
  // A picture's height in hundredths of the window's.
  static constexpr float kPictureHeight = 36.0F;

  // A picture's frame in the document and the attachment it shows.
  struct PictureFrame {
    Rml::Element *frame;
    std::string file;
  };

  // A region being dragged out on one picture frame; a null frame is no drag.
  struct Drag {
    Rml::Element *frame = nullptr;
    Rml::Element *box = nullptr;
    double startX = 0;
    double startY = 0;
    Mark mark;
  };

  void processSavedPage(Rml::Event &event) {
    if (event.GetId() == Rml::EventId::Click) {
      const std::string action = actionOf(event.GetTargetElement());
      if (action == "close") {
        closeSaved();
      } else if (action == "open-folder") {
        openFolder();
      }
    } else if (event.GetId() == Rml::EventId::Keydown) {
      const auto key = static_cast<Rml::Input::KeyIdentifier>(
          event.GetParameter<int>("key_identifier", Rml::Input::KI_UNKNOWN));
      // The Ctrl+Enter that saved may still be held and repeat.
      const bool enter =
          key == Rml::Input::KI_RETURN && event.GetParameter<int>("ctrl_key", 0) == 0;
      if (key == Rml::Input::KI_ESCAPE || enter) {
        closeSaved();
        event.StopPropagation();
      }
    }
  }

  void showContents() {
    std::string recording;
    if (recordingIncluded()) {
      recording = lastSeconds();
      recording.front() = 't'; // inside a sentence
    }
    mDocument->GetElementById("contents")->SetInnerRML(escapeRml(contentsOf(mReport, recording)));
  }

  // Each frame as wide as its picture is at kPictureHeight, so the fields and buttons fit under the
  // pictures on a wide window.
  void fitFrames() {
    for (const PictureFrame &shown : mFrames) {
      Rml::Element *image = shown.frame->GetFirstChild();
      Rml::Vector2f size;
      float ratio = 0;
      if (image != nullptr && image->GetIntrinsicDimensions(size, ratio) && size.y > 0) {
        shown.frame->SetProperty(Rml::PropertyId::Width,
                                 Rml::Property(kPictureHeight * size.x / size.y, Rml::Unit::VH));
      }
    }
  }

  void addFilm(const lucent::clip::Clip *clip) {
    Rml::Element *picture = mDocument->GetElementById("recording");
    if (picture == nullptr) {
      return;
    }
    mClip = clip;
    Rml::Element *box = picture->GetFirstChild();
    box->SetProperty(Rml::PropertyId::Height, Rml::Property(kPictureHeight, Rml::Unit::VH));
    box->SetProperty(Rml::PropertyId::Width,
                     Rml::Property(kPictureHeight * static_cast<float>(clip->width) /
                                       static_cast<float>(std::max(clip->height, 1)),
                                   Rml::Unit::VH));
    mFilm = dynamic_cast<Film *>(box->AppendChild(Film::make(*clip)));
    showChoice();
  }

  std::string lastSeconds() const {
    return "The last " + std::to_string(std::max(1L, std::lround(mClip->seconds))) + " seconds";
  }

  void showChoice() {
    mDocument->GetElementById("recording")->SetClass("left-out", !mIncluded);
    mDocument->GetElementById("recording-state")
        ->SetInnerRML(lastSeconds() +
                      (mIncluded ? ", going with the report" : ", not going with the report"));
    Rml::Element *button = mDocument->GetElementById("include");
    button->SetInnerRML(mIncluded ? "Leave it out" : "Add it");
    if (mAttached) {
      button->SetProperty(Rml::PropertyId::Display, Rml::Style::Display::None);
    }
    showContents();
  }

  // The pointer as fractions of the frame's content box (which the picture fills exactly).
  static Rml::Vector2f pointerIn(Rml::Element &frame, const Rml::Event &event) {
    const Rml::Vector2f origin = frame.GetAbsoluteOffset(Rml::BoxArea::Content);
    const Rml::Vector2f size = frame.GetBox().GetSize(Rml::BoxArea::Content);
    const Rml::Vector2f pointer{static_cast<float>(event.GetParameter<int>("mouse_x", 0)),
                                static_cast<float>(event.GetParameter<int>("mouse_y", 0))};
    if (size.x <= 0 || size.y <= 0) {
      return {0, 0};
    }
    return {(pointer.x - origin.x) / size.x, (pointer.y - origin.y) / size.y};
  }

  void beginMark(const Rml::Event &event) {
    Rml::Element *frame = frameOf(event.GetTargetElement());
    if (frame == nullptr || event.GetParameter<int>("button", 0) != 0) {
      return;
    }
    const Rml::Vector2f at = pointerIn(*frame, event);
    mDrag = Drag{frame, newBox(*frame), clamp01(at.x), clamp01(at.y),
                 Mark{pictureOf(frame), 0, 0, 0, 0}};
    place(mDrag);
  }

  void dragMark(const Rml::Event &event) {
    if (mDrag.frame == nullptr) {
      return;
    }
    const Rml::Vector2f at = pointerIn(*mDrag.frame, event);
    const double x = clamp01(at.x);
    const double y = clamp01(at.y);
    mDrag.mark.x = std::min(mDrag.startX, x);
    mDrag.mark.y = std::min(mDrag.startY, y);
    mDrag.mark.width = std::abs(x - mDrag.startX);
    mDrag.mark.height = std::abs(y - mDrag.startY);
    place(mDrag);
  }

  void endMark(const Rml::Event &event) {
    if (mDrag.frame == nullptr) {
      return;
    }
    dragMark(event);
    if (mDrag.mark.width < kMinimumMark || mDrag.mark.height < kMinimumMark) {
      mDrag.frame->RemoveChild(mDrag.box);
    } else {
      mMarks.push_back(mDrag.mark);
      mBoxes.push_back(mDrag.box);
    }
    mDrag = Drag{};
  }

  static void place(const Drag &drag) {
    const auto percentOf = [](double fraction) {
      return Rml::Property(static_cast<float>(fraction * 100.0), Rml::Unit::PERCENT);
    };
    drag.box->SetProperty(Rml::PropertyId::Left, percentOf(drag.mark.x));
    drag.box->SetProperty(Rml::PropertyId::Top, percentOf(drag.mark.y));
    drag.box->SetProperty(Rml::PropertyId::Width, percentOf(drag.mark.width));
    drag.box->SetProperty(Rml::PropertyId::Height, percentOf(drag.mark.height));
  }

  std::string pictureOf(const Rml::Element *frame) const {
    for (const PictureFrame &shown : mFrames) {
      if (shown.frame == frame) {
        return shown.file;
      }
    }
    return {};
  }

  Rml::Element *newBox(Rml::Element &frame) {
    Rml::ElementPtr box = mDocument->CreateElement("div");
    box->SetClass("mark", true);
    return frame.AppendChild(std::move(box));
  }

public:
  // Replace the marks, drawing each on the frame of the picture it names. A mark naming no shown
  // picture is kept (the commit refuses it by name) but has nothing to be drawn on.
  void setMarks(const std::vector<Mark> &marks) {
    if (mDocument == nullptr) {
      return;
    }
    clearMarks();
    for (const Mark &mark : marks) {
      mMarks.push_back(mark);
      for (const PictureFrame &shown : mFrames) {
        if (shown.file == mark.file) {
          const Drag drawn{shown.frame, newBox(*shown.frame), 0, 0, mark};
          place(drawn);
          mBoxes.push_back(drawn.box);
        }
      }
    }
  }

private:
  void clearMarks() {
    for (Rml::Element *box : mBoxes) {
      box->GetParentNode()->RemoveChild(box);
    }
    mBoxes.clear();
    mMarks.clear();
  }

  const FormOptions mOptions;
  const Report mReport;          // as it was when the form opened
  std::filesystem::path mFolder; // of the saved report
  Rml::ElementDocument *mDocument = nullptr;
  Outcome mOutcome = Outcome::Editing;
  std::vector<PictureFrame> mFrames;
  Drag mDrag; // frame is null while nothing is being dragged
  std::vector<Mark> mMarks;
  const lucent::clip::Clip *mClip = nullptr;
  Film *mFilm = nullptr; // in the document; null without a recording
  double mAt = 0;
  bool mIncluded = true;
  bool mAttached = false;
  std::vector<Rml::Element *> mBoxes; // every drawn mark box, removed by clearMarks
};

Form::Form(Rml::Context &context, const Draft &draft, const FormOptions &options)
    : mImpl(std::make_unique<Impl>(context, draft, options)) {
}

Form::~Form() = default;

bool Form::loaded() const {
  return mImpl->loaded();
}

Form::Outcome Form::outcome() const {
  return mImpl->outcome();
}

// The first line is the summary; the lines after it are the description.
PlayerText Form::text() const {
  const std::string feedback = mImpl->valueOf("feedback");
  const std::size_t start = feedback.find_first_not_of(" \t\r\n");
  if (start == std::string::npos) {
    return PlayerText{{}, {}, mImpl->marks()};
  }
  const std::size_t end = feedback.find('\n', start);
  std::string summary =
      feedback.substr(start, end == std::string::npos ? std::string::npos : end - start);
  summary.erase(summary.find_last_not_of(" \t\r") + 1);
  std::string description = end == std::string::npos ? std::string() : feedback.substr(end + 1);
  return PlayerText{std::move(summary), std::move(description), mImpl->marks()};
}

void Form::fill(const PlayerText &text) {
  mImpl->setValue("feedback",
                  text.description.empty() ? text.summary : text.summary + "\n" + text.description);
  mImpl->setMarks(text.marks);
}

void Form::advance(double seconds) {
  mImpl->advance(seconds);
}

double Form::recordingAt() const {
  return mImpl->recordingAt();
}

bool Form::recordingIncluded() const {
  return mImpl->recordingIncluded();
}

void Form::includeRecording(bool included) {
  mImpl->includeRecording(included);
}

bool Form::attachRecording(Draft &draft, int rate, std::string &error) {
  return mImpl->attachRecording(draft, rate, error);
}

void Form::rejectSave(std::string_view reason) {
  mImpl->rejectSave(reason);
}

void Form::showSaved(const std::filesystem::path &folder) {
  mImpl->showSaved(folder);
}

void Form::requestClose() {
  mImpl->closeSaved();
}

void Form::requestOpenFolder() {
  mImpl->openFolder();
}

void Form::requestSave() {
  mImpl->setOutcome(Outcome::SaveRequested);
}

void Form::requestCancel() {
  mImpl->setOutcome(Outcome::Cancelled);
}

} // namespace bug_report
