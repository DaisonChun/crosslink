#pragma once

#include <string>
#include <vector>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class GalleryActivity final : public Activity {
 public:
  GalleryActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Gallery", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void scanImages();
  void scanDirectory(const char* path);
  void openSelected();
  std::string displayName(int index) const;

  std::vector<std::string> images;
  ButtonNavigator buttonNavigator;
  int selected = 0;
};
