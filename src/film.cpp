#include "film.h"

#include <lucent/jpeg.h>

#include <optional>
#include <utility>

namespace bug_report {

Film::Film(const Rml::String &tag) : Rml::Element(tag) {
}

Rml::ElementPtr Film::make(const lucent::clip::Clip &clip) {
  // RmlUi frees an element through the instancer that made it, also while it shuts down.
  static Rml::ElementInstancerGeneric<Film> instancer;
  Rml::Factory::RegisterElementInstancer("bug-report-film", &instancer);
  Rml::ElementPtr element = Rml::Factory::InstanceElement(nullptr, "bug-report-film",
                                                          "bug-report-film", Rml::XMLAttributes());
  if (auto *film = dynamic_cast<Film *>(element.get())) {
    film->mClip = &clip;
    film->show(0);
  }
  return element;
}

void Film::show(double second) {
  const lucent::clip::Frame *frame = mClip->frame_at(second);
  if (frame == nullptr || frame == mFrame) {
    return;
  }
  mFrame = frame;
  mTexture = Rml::CallbackTextureSource([frame](const Rml::CallbackTextureInterface &texture) {
    const std::optional<lucent::jpeg::Picture> picture = lucent::jpeg::decode(frame->jpeg);
    return picture && texture.GenerateTexture({picture->rgba.data(), picture->rgba.size()},
                                              {picture->width, picture->height});
  });
}

void Film::OnRender() {
  Rml::RenderManager *manager = GetRenderManager();
  if (manager == nullptr || mFrame == nullptr) {
    return;
  }
  Rml::Mesh mesh;
  Rml::MeshUtilities::GenerateQuad(mesh, {0, 0}, GetBox().GetSize(Rml::BoxArea::Content),
                                   Rml::ColourbPremultiplied(255, 255), {0, 0}, {1, 1});
  manager->MakeGeometry(std::move(mesh))
      .Render(GetAbsoluteOffset(Rml::BoxArea::Content), mTexture.GetTexture(*manager));
}

} // namespace bug_report
