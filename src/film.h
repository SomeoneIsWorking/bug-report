// The recording's picture in the form: one frame of a clip, drawn over the element's whole box.
#pragma once

#include <lucent/clip.h>

#include <RmlUi/Core.h>

namespace bug_report {

class Film final : public Rml::Element {
public:
  explicit Film(const Rml::String &tag);

  // The element to put into a document. The clip must outlive it.
  static Rml::ElementPtr make(const lucent::clip::Clip &clip);

  // Shows the picture of a moment. A picture is unpacked only when it is another one than before.
  void show(double second);

protected:
  void OnRender() override;

private:
  const lucent::clip::Clip *mClip = nullptr;
  const lucent::clip::Frame *mFrame = nullptr;
  Rml::CallbackTextureSource mTexture;
};

} // namespace bug_report
