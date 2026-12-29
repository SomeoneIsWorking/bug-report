#include "bug_report/form.h"

#include <lucent/bug_report.h>
#include <lucent/clip.h>
#include <lucent/jpeg.h>

#include <RmlUi/Core.h>

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>

// Exercises the form inside a real RmlUi context: what the player is shown, the outcome of Save and
// Cancel, and the values read back. The report and its draft are Lucent's, tested there.
namespace {

namespace fs = std::filesystem;

int g_failures = 0;

#define CHECK(condition)                                                                           \
  do {                                                                                             \
    if (!(condition)) {                                                                            \
      std::fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, #condition);                    \
      ++g_failures;                                                                                \
    }                                                                                              \
  } while (0)

fs::path makeRoot(const char *name) {
  const fs::path root = fs::current_path() / "test-output" / name;
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root, ec);
  return root;
}

void writeFile(const fs::path &path, const std::string &contents) {
  std::ofstream file(path, std::ios::binary | std::ios::trunc);
  file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
}

std::chrono::system_clock::time_point fixedNow() {
  return std::chrono::system_clock::time_point(std::chrono::seconds(1790000000));
}

// Where `file` goes in `draft`; a refused name fails the test and yields a path nothing writes to.
fs::path attachmentPath(const lucent::bug_report::Draft &draft, const char *file) {
  std::string error;
  const std::optional<fs::path> path = draft.path_for(file, error);
  CHECK(path.has_value());
  return path.value_or(fs::path());
}

std::optional<lucent::bug_report::Draft> openDraft(const fs::path &root) {
  std::string error;
  std::optional<lucent::bug_report::Draft> draft =
      lucent::bug_report::Draft::open(root, "Test Title", fixedNow(), error);
  CHECK(draft.has_value());
  CHECK(error.empty());
  return draft;
}

// RmlUi needs a render interface to create a context; nothing is drawn in these tests.
class NullRenderInterface final : public Rml::RenderInterface {
public:
  Rml::CompiledGeometryHandle CompileGeometry(Rml::Span<const Rml::Vertex>,
                                              Rml::Span<const int>) override {
    return 1;
  }
  void RenderGeometry(Rml::CompiledGeometryHandle, Rml::Vector2f, Rml::TextureHandle) override {
  }
  void ReleaseGeometry(Rml::CompiledGeometryHandle) override {
  }
  Rml::TextureHandle LoadTexture(Rml::Vector2i &dimensions, const Rml::String &source) override {
    lastTexture = source;
    dimensions = {4, 3};
    return 1;
  }
  Rml::TextureHandle GenerateTexture(Rml::Span<const Rml::byte> bytes,
                                     Rml::Vector2i dimensions) override {
    if (dimensions == Rml::Vector2i{16, 8}) {
      filmRed = bytes[0];
      ++filmPictures;
    }
    return 1;
  }
  void ReleaseTexture(Rml::TextureHandle) override {
  }
  void EnableScissorRegion(bool) override {
  }
  void SetScissorRegion(Rml::Rectanglei) override {
  }

  Rml::String lastTexture;
  int filmRed = -1; // of the recording's picture drawn last
  int filmPictures = 0;
};

void sendKey(Rml::Context &context, Rml::Input::KeyIdentifier key, int modifiers) {
  context.ProcessKeyDown(key, modifiers);
  context.ProcessKeyUp(key, modifiers);
}

// A press at `from` and a release at `to`, as fractions of a picture frame.
struct Stroke {
  Rml::Vector2f from;
  Rml::Vector2f to;
};

void dragOn(Rml::Context &context, Rml::Element &frame, const Stroke &stroke) {
  const Rml::Vector2f from = stroke.from;
  const Rml::Vector2f to = stroke.to;
  const Rml::Vector2f origin = frame.GetAbsoluteOffset(Rml::BoxArea::Content);
  const Rml::Vector2f size = frame.GetBox().GetSize(Rml::BoxArea::Content);
  const auto at = [&](Rml::Vector2f fraction) {
    return Rml::Vector2i{static_cast<int>(origin.x + fraction.x * size.x),
                         static_cast<int>(origin.y + fraction.y * size.y)};
  };
  context.ProcessMouseMove(at(from).x, at(from).y, 0);
  context.ProcessMouseButtonDown(0, 0);
  context.ProcessMouseMove(at(to).x, at(to).y, 0);
  context.ProcessMouseButtonUp(0, 0);
  context.Update();
}

bool near(double value, double expected) {
  return value > expected - 0.02 && value < expected + 0.02;
}

std::string shownText(Rml::ElementDocument &document, const char *id) {
  const Rml::Element *element = document.GetElementById(id);
  return element != nullptr ? element->GetInnerRML() : std::string();
}

void testMarking(Rml::Context &context, Rml::ElementDocument &document, bug_report::Form &form) {
  Rml::ElementList frames;
  document.GetElementsByClassName(frames, "frame");
  CHECK(frames.size() == 1);
  if (frames.size() != 1) {
    return;
  }
  // Dragged right-to-left and bottom-to-top: the mark is still the box between the two points.
  dragOn(context, *frames[0], {.from = {0.75F, 0.6F}, .to = {0.25F, 0.2F}});
  std::vector<lucent::bug_report::Mark> marks = form.text().marks;
  CHECK(marks.size() == 1);
  if (marks.size() == 1) {
    CHECK(marks[0].file == "screen.png");
    CHECK(near(marks[0].x, 0.25) && near(marks[0].y, 0.2));
    CHECK(near(marks[0].width, 0.5) && near(marks[0].height, 0.4));
  }
  Rml::ElementList drawn;
  document.GetElementsByClassName(drawn, "mark");
  CHECK(drawn.size() == 1);

  // A press without a drag is a click, not a mark.
  dragOn(context, *frames[0], {.from = {0.5F, 0.5F}, .to = {0.5F, 0.5F}});
  CHECK(form.text().marks.size() == 1);

  // The box lies where on the picture the mark says.
  form.fill({"Here", "", {{"screen.png", 0.25, 0.2, 0.5, 0.4}}});
  context.Update();
  Rml::ElementList boxes;
  document.GetElementsByClassName(boxes, "mark");
  CHECK(boxes.size() == 1);
  if (boxes.size() == 1) {
    const Rml::Vector2f picture = frames[0]->GetBox().GetSize(Rml::BoxArea::Content);
    const Rml::Vector2f at = boxes[0]->GetAbsoluteOffset(Rml::BoxArea::Border) -
                             frames[0]->GetAbsoluteOffset(Rml::BoxArea::Content);
    CHECK(near(at.x / picture.x, 0.25) && near(at.y / picture.y, 0.2));
    CHECK(near(boxes[0]->GetBox().GetSize(Rml::BoxArea::Content).x / picture.x, 0.5));
  }
  if (Rml::Element *clear = document.GetElementById("clear")) {
    clear->Click();
  }
  CHECK(form.text().marks.empty());
  boxes.clear();
  document.GetElementsByClassName(boxes, "mark");
  CHECK(boxes.empty());
}

void testForm(Rml::Context &context, NullRenderInterface &render) {
  const fs::path root = makeRoot("form");
  std::optional<lucent::bug_report::Draft> draft = openDraft(root);
  if (!draft) {
    return;
  }
  std::string error;
  writeFile(attachmentPath(*draft, "screen.png"), "png");
  CHECK(draft->attach("screen.png", lucent::bug_report::AttachmentRole::Screenshot, "Native <wide>",
                      error));
  writeFile(attachmentPath(*draft, "repro.pad"), "pad");
  CHECK(draft->attach("repro.pad", lucent::bug_report::AttachmentRole::Reproduction, "Pad", error));

  bug_report::FormOptions options;
  options.fontFamily = "Test Sans";
  {
    bug_report::Form form(context, *draft, options);
    CHECK(form.loaded());
    CHECK(form.outcome() == bug_report::Form::Outcome::Editing);
    context.Update();
    context.Render();
    // The picture's relative src resolved inside the draft directory.
    CHECK(fs::path(render.lastTexture) == draft->directory() / "screen.png");
    // Laid out as a page, not collapsed to its narrowest word: an overflow box whose scrollbar
    // RmlUi has no styled size for gives its content no width at all.
    if (Rml::ElementDocument *laidOut = context.GetDocument(0)) {
      const float contextWidth = static_cast<float>(context.GetDimensions().x);
      Rml::Element *feedback = laidOut->GetElementById("feedback");
      CHECK(feedback != nullptr && feedback->GetClientWidth() > contextWidth * 0.8F);
      Rml::ElementList pictures;
      laidOut->GetElementsByClassName(pictures, "picture");
      CHECK(!pictures.empty());
      // Each picture a share of the window's height, and Save under them still in the window.
      const float contextHeight = static_cast<float>(context.GetDimensions().y);
      for (Rml::Element *picture : pictures) {
        Rml::Element *image = picture->GetFirstChild()->GetFirstChild();
        CHECK(std::abs(image->GetClientHeight() - contextHeight * 0.36F) < 1.0F);
      }
      Rml::Element *save = laidOut->GetElementById("save");
      CHECK(save != nullptr && save->GetAbsoluteTop() + save->GetOffsetHeight() <= contextHeight);
      testMarking(context, *laidOut, form);
    }

    Rml::ElementDocument *document = context.GetDocument(0);
    CHECK(document != nullptr);
    if (document != nullptr) {
      form.fill({"\n  Floor clip  ", "Fell through", {}});
      const lucent::bug_report::PlayerText text = form.text();
      CHECK(text.summary == "Floor clip");
      CHECK(text.description == "Fell through");

      // Enter is a new line; it does not save.
      sendKey(context, Rml::Input::KI_RETURN, 0);
      CHECK(form.outcome() == bug_report::Form::Outcome::Editing);
      sendKey(context, Rml::Input::KI_RETURN, Rml::Input::KM_CTRL);
      CHECK(form.outcome() == bug_report::Form::Outcome::SaveRequested);
      form.rejectSave("disk full");
      CHECK(form.outcome() == bug_report::Form::Outcome::Editing);
      Rml::Element *message = document->GetElementById("error");
      CHECK(message != nullptr && message->GetInnerRML() == "disk full");

      form.requestCancel();
      CHECK(form.outcome() == bug_report::Form::Outcome::Cancelled);
    }
  }
  context.Update(); // the closed document unloads
  CHECK(context.GetNumDocuments() == 0);

  bug_report::Form escaped(context, *draft, options);
  sendKey(context, Rml::Input::KI_ESCAPE, 0);
  CHECK(escaped.outcome() == bug_report::Form::Outcome::Cancelled);

  bug_report::Form driven(context, *draft, options);
  driven.fill(lucent::bug_report::PlayerText{
      "Scripted", "From a control channel", {{"screen.png", 0.1, 0.1, 0.2, 0.2}}});
  CHECK(driven.text().marks.size() == 1);
  CHECK(driven.text().summary == "Scripted");
  CHECK(driven.text().description == "From a control channel");
  driven.requestSave();
  CHECK(driven.outcome() == bug_report::Form::Outcome::SaveRequested);
}

// Two seconds: a dark picture, then a bright one.
lucent::clip::Clip twoSeconds() {
  lucent::clip::Clip clip{.width = 16, .height = 8, .seconds = 2};
  for (const std::uint8_t shade : {std::uint8_t{20}, std::uint8_t{220}}) {
    const std::vector<std::uint8_t> pixels(std::size_t{16} * 8 * 4, shade);
    clip.frames.push_back({.at = static_cast<double>(clip.frames.size()),
                           .jpeg = lucent::jpeg::encode({pixels, 16, 8}, 90)});
  }
  return clip;
}

// The player sees the last seconds play, and only a recording they leave in goes with the report.
void testRecording(Rml::Context &context, NullRenderInterface &render) {
  const fs::path root = makeRoot("recording");
  const lucent::clip::Clip clip = twoSeconds();
  bug_report::FormOptions options;
  options.fontFamily = "Test Sans";
  options.recording = &clip;
  for (const bool wanted : {true, false}) {
    std::optional<lucent::bug_report::Draft> draft = openDraft(root);
    if (!draft) {
      return;
    }
    bug_report::Form form(context, *draft, options);
    const auto drawn = [&](double seconds) {
      form.advance(seconds);
      context.Update();
      context.Render();
      return render.filmRed;
    };
    CHECK(std::abs(drawn(0.5) - 20) < 8);
    CHECK(std::abs(drawn(0.7) - 220) < 8);
    const int pictures = render.filmPictures;
    drawn(0.1);
    CHECK(render.filmPictures == pictures); // the same picture is not unpacked again
    CHECK(std::abs(drawn(1.0) - 20) < 8);   // from the start again

    form.includeRecording(wanted);
    CHECK(form.recordingIncluded() == wanted);
    // The line under the text tells the same.
    CHECK((shownText(*context.GetDocument(0), "contents").find("the last 2 seconds") !=
           std::string::npos) == wanted);
    std::string error;
    CHECK(form.attachRecording(*draft, 12, error));
    CHECK(form.attachRecording(*draft, 12, error)); // a save tried again after a refusal
    form.includeRecording(false);
    CHECK(!form.recordingIncluded() || wanted);
    const std::optional<fs::path> saved = draft->commit({"Seen", "", {}}, error);
    CHECK(saved.has_value());
    if (saved) {
      CHECK(fs::exists(*saved / "recording.avi") == wanted);
      CHECK(!wanted || lucent::clip::read_avi(*saved / "recording.avi", error).has_value());
    }
  }
  context.Update();
}

// Before the save the player reads what goes along, and after it where the report lies.
void testBeforeAndAfterTheSave(Rml::Context &context, NullRenderInterface &render) {
  const fs::path root = makeRoot("before-and-after");
  std::optional<lucent::bug_report::Draft> draft = openDraft(root);
  if (!draft) {
    return;
  }
  std::string error;
  writeFile(attachmentPath(*draft, "screen.png"), "png");
  CHECK(draft->attach("screen.png", lucent::bug_report::AttachmentRole::Screenshot, "", error));
  CHECK(draft->attach_text("game.log", lucent::bug_report::AttachmentRole::Context, "the log",
                           "started", error));
  draft->add_fact("graphics card", "a card");

  const lucent::clip::Clip clip = twoSeconds();
  fs::path opened;
  bug_report::FormOptions options;
  options.fontFamily = "Test Sans";
  options.recording = &clip;
  options.closeLabel = "Back to the game";
  options.openFolder = [&opened](const fs::path &folder) {
    opened = folder;
  };
  bug_report::Form form(context, *draft, options);
  const std::string contents = shownText(*context.GetDocument(0), "contents");
  for (const char *part : {"1 picture", "the last 2 seconds", "the log", "graphics card"}) {
    CHECK(contents.find(part) != std::string::npos);
  }

  form.requestClose(); // there is no page to close yet
  CHECK(form.outcome() == bug_report::Form::Outcome::Editing);
  form.fill({"Fell over", "", {{"screen.png", 0.1, 0.1, 0.2, 0.2}}});
  form.requestSave();
  CHECK(form.attachRecording(*draft, 12, error));
  const std::optional<fs::path> saved = draft->commit(form.text(), error);
  CHECK(saved.has_value());
  if (!saved) {
    return;
  }
  form.showSaved(*saved);
  form.advance(1); // the frame loop runs on
  context.Update();
  context.Render();
  CHECK(form.outcome() == bug_report::Form::Outcome::ShowingSaved);
  CHECK(shownText(*context.GetDocument(0), "folder").find(saved->filename().string()) !=
        std::string::npos);
  CHECK(shownText(*context.GetDocument(0), "close") == "Back to the game");
  const int pictures = render.filmPictures;
  form.advance(1);
  CHECK(render.filmPictures == pictures); // the recording has stopped
  form.requestOpenFolder();
  CHECK(opened == *saved);
  CHECK(form.outcome() == bug_report::Form::Outcome::ShowingSaved);
  // The Ctrl+Enter that saved, still held, does not take the page away; Enter does.
  sendKey(context, Rml::Input::KI_RETURN, Rml::Input::KM_CTRL);
  CHECK(form.outcome() == bug_report::Form::Outcome::ShowingSaved);
  sendKey(context, Rml::Input::KI_RETURN, 0);
  CHECK(form.outcome() == bug_report::Form::Outcome::Closed);
}

} // namespace

int main() {
  NullRenderInterface render;
  Rml::FontEngineInterface fonts; // no text is measured or drawn in these tests
  Rml::SetRenderInterface(&render);
  Rml::SetFontEngineInterface(&fonts);
  Rml::Initialise();
  Rml::Context *context = Rml::CreateContext("bug_report_test", Rml::Vector2i(1280, 720));
  CHECK(context != nullptr);
  if (context != nullptr) {
    testForm(*context, render);
    testRecording(*context, render);
    testBeforeAndAfterTheSave(*context, render);
  }
  Rml::Shutdown();

  if (g_failures != 0) {
    std::fprintf(stderr, "%d check(s) failed\n", g_failures);
    return 1;
  }
  std::printf("bug_report_tests: all checks passed\n");
  return 0;
}
