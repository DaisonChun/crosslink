#include "GalleryActivity.h"

#include <FsHelpers.h>
#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>

#include "activities/util/ImageViewerActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

void GalleryActivity::scanDirectory(const char* path) {
  auto dir = Storage.open(path);
  if (!dir || !dir.isDirectory()) return;

  char name[500];
  for (auto file = dir.openNextFile(); file; file = dir.openNextFile()) {
    if (file.isDirectory()) continue;
    file.getName(name, sizeof(name));
    if (name[0] == '.') continue;

    const std::string fileName(name);
    if (!FsHelpers::hasBmpExtension(fileName) && !FsHelpers::hasPngExtension(fileName) &&
        !FsHelpers::hasJpgExtension(fileName))
      continue;

    std::string fullPath = path;
    if (fullPath.empty()) fullPath = "/";
    if (fullPath.back() != '/') fullPath.push_back('/');
    fullPath += fileName;
    if (std::find(images.begin(), images.end(), fullPath) == images.end()) images.push_back(std::move(fullPath));
  }
}

void GalleryActivity::scanImages() {
  images.clear();
  scanDirectory("/");
  scanDirectory("/Pictures");
  scanDirectory("/图片");
  scanDirectory("/DCIM");
  FsHelpers::sortFileList(images);
  if (selected >= static_cast<int>(images.size())) selected = std::max(0, static_cast<int>(images.size()) - 1);
}

std::string GalleryActivity::displayName(const int index) const {
  if (index < 0 || index >= static_cast<int>(images.size())) return {};
  const size_t slash = images[index].find_last_of('/');
  return slash == std::string::npos ? images[index] : images[index].substr(slash + 1);
}

void GalleryActivity::onEnter() {
  Activity::onEnter();
  scanImages();
  requestUpdate();
}

void GalleryActivity::openSelected() {
  if (selected < 0 || selected >= static_cast<int>(images.size())) return;
  startActivityForResultWith<ImageViewerActivity>([](const ActivityResult&) {}, images[selected], true);
}

void GalleryActivity::loop() {
  const int count = static_cast<int>(images.size());
  buttonNavigator.onNext([this, count] {
    selected = ButtonNavigator::nextIndex(selected, count);
    requestUpdate();
  });
  buttonNavigator.onPrevious([this, count] {
    selected = ButtonNavigator::previousIndex(selected, count);
    requestUpdate();
  });

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    openSelected();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    activityManager.goToApps();
  }
}

void GalleryActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int sw = renderer.getScreenWidth();
  const int sh = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, sw, metrics.headerHeight}, tr(STR_GALLERY));

  const int listY = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int listH = sh - listY - metrics.buttonHintsHeight - metrics.verticalSpacing;
  if (images.empty()) {
    renderer.drawCenteredText(UI_10_FONT_ID, listY + listH / 2, tr(STR_NO_IMAGES_FOUND), true);
  } else {
    GUI.drawButtonMenu(renderer, Rect{0, listY, sw, listH}, static_cast<int>(images.size()), selected,
                       [this](int i) { return displayName(i); }, [](int) { return UIIcon::Image; }, 0);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), images.empty() ? "" : tr(STR_SELECT), tr(STR_DIR_UP),
                                             tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
