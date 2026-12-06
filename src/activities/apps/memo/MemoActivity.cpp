#include "MemoActivity.h"

#include <HalStorage.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr char kMemoRoot[] = "/.crosspoint";
constexpr char kMemoDir[] = "/.crosspoint/memos";
constexpr char kLegacyMemoPath[] = "/.crosspoint/memo.txt";
constexpr size_t kMaxMemoBytes = 1024;
constexpr size_t kMaxMemos = 64;

std::string readMemoFile(const char* path) {
  HalFile file;
  if (!Storage.openFileForRead("MEMO", path, file)) return {};
  const size_t size = std::min(static_cast<size_t>(file.fileSize64()), kMaxMemoBytes);
  std::string text(size, '\0');
  if (size > 0 && file.read(text.data(), size) != static_cast<int>(size)) return {};
  return text;
}
}  // namespace

void MemoActivity::migrateLegacyMemo() {
  if (!Storage.exists(kLegacyMemoPath)) return;
  const std::string legacy = readMemoFile(kLegacyMemoPath);
  if (!legacy.empty()) saveMemo("/.crosspoint/memos/note-00000001.txt", legacy);
  Storage.remove(kLegacyMemoPath);
}

void MemoActivity::loadMemos() {
  memos.clear();
  if (!Storage.exists(kMemoRoot)) Storage.mkdir(kMemoRoot);
  if (!Storage.exists(kMemoDir)) Storage.mkdir(kMemoDir);
  migrateLegacyMemo();

  auto dir = Storage.open(kMemoDir);
  if (!dir || !dir.isDirectory()) return;
  dir.rewindDirectory();
  char name[96];
  for (auto file = dir.openNextFile(); file && memos.size() < kMaxMemos; file = dir.openNextFile()) {
    if (file.isDirectory() || !file.getName(name, sizeof(name))) continue;
    const std::string fileName(name);
    if (fileName.rfind("note-", 0) != 0 || fileName.size() < 10 || fileName.substr(fileName.size() - 4) != ".txt")
      continue;
    const std::string path = std::string(kMemoDir) + "/" + fileName;
    memos.push_back(Memo{path, readMemoFile(path.c_str())});
  }
  std::sort(memos.begin(), memos.end(), [](const Memo& a, const Memo& b) { return a.path > b.path; });
  selected = std::clamp(selected, 0, static_cast<int>(memos.size()));
}

bool MemoActivity::saveMemo(const std::string& path, const std::string& text) {
  if (!Storage.exists(kMemoRoot) && !Storage.mkdir(kMemoRoot)) return false;
  if (!Storage.exists(kMemoDir) && !Storage.mkdir(kMemoDir)) return false;
  HalFile file;
  if (!Storage.openFileForWrite("MEMO", path, file)) return false;
  if (!text.empty()) file.write(reinterpret_cast<const uint8_t*>(text.data()), text.size());
  file.flush();
  return true;
}

std::string MemoActivity::nextMemoPath() const {
  unsigned long nextId = 1;
  for (const auto& memo : memos) {
    const size_t marker = memo.path.rfind("note-");
    if (marker == std::string::npos) continue;
    nextId = std::max(nextId, std::strtoul(memo.path.c_str() + marker + 5, nullptr, 10) + 1);
  }
  char path[64];
  std::snprintf(path, sizeof(path), "%s/note-%08lu.txt", kMemoDir, nextId);
  return path;
}

std::string MemoActivity::memoTitle(const int index) const {
  if (index == 0) return tr(STR_MEMO_NEW);
  if (index < 1 || index > static_cast<int>(memos.size())) return {};
  const std::string& text = memos[static_cast<size_t>(index - 1)].text;
  const size_t lineEnd = text.find_first_of("\r\n");
  const std::string title = text.substr(0, std::min(lineEnd, static_cast<size_t>(48)));
  return title.empty() ? tr(STR_MEMO_UNTITLED) : title;
}

void MemoActivity::editSelected() {
  if (editorOpen) return;
  const bool creating = selected == 0;
  const std::string path = creating ? nextMemoPath() : memos[static_cast<size_t>(selected - 1)].path;
  const std::string initial = creating ? std::string{} : memos[static_cast<size_t>(selected - 1)].text;
  editorOpen = startActivityForResultWith<KeyboardEntryActivity>(
      [this, path, creating](const ActivityResult& result) {
        editorOpen = false;
        if (!result.isCancelled) {
          const std::string& text = std::get<KeyboardResult>(result.data).text;
          if (!text.empty() && saveMemo(path, text)) {
            loadMemos();
            if (creating) selected = 1;
          }
        }
        requestUpdate();
      },
      creating ? tr(STR_MEMO_NEW) : tr(STR_MEMO_EDIT), initial, kMaxMemoBytes, InputType::ChineseText);
}

void MemoActivity::selectNext() {
  const int count = static_cast<int>(memos.size()) + 1;
  selected = count > 0 ? (selected + 1) % count : 0;
  requestUpdate();
}

void MemoActivity::onEnter() {
  Activity::onEnter();
  loadMemos();
  requestUpdate();
}

void MemoActivity::loop() {
  int touchX = 0;
  int touchY = 0;
  const int closeSize = 52;
  if (mappedInput.wasScreenTapped(touchX, touchY) && touchX >= renderer.getScreenWidth() - closeSize &&
      touchY >= 0 && touchY < closeSize) {
    activityManager.goToApps();
    return;
  }

  const bool circle = mappedInput.wasReleased(MappedInputManager::Button::Back) ||
                      mappedInput.wasReleased(MappedInputManager::Button::Confirm);
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    activityManager.goToApps();
  } else if (mappedInput.wasReleased(MappedInputManager::Button::Left) ||
             mappedInput.wasReleased(MappedInputManager::Button::Down) ||
             mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    selectNext();
  } else if (circle) {
    editSelected();
  }
}

void MemoActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int sw = renderer.getScreenWidth();
  const int sh = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, sw, metrics.headerHeight}, tr(STR_MEMO));
  const int closeSize = 52;
  const int closeX = sw - closeSize;
  const int closeY = metrics.topPadding;
  renderer.drawRoundedRect(closeX + 6, closeY + 4, closeSize - 12, closeSize - 12, 2, 8, true);
  const char* closeLabel = "X";
  const int closeLabelX = closeX + (closeSize - renderer.getTextWidth(UI_12_FONT_ID, closeLabel)) / 2;
  renderer.drawText(UI_12_FONT_ID, closeLabelX, closeY + 13, closeLabel, true);

  const int listY = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int listH = sh - listY - metrics.buttonHintsHeight - metrics.verticalSpacing;
  GUI.drawButtonMenu(renderer, Rect{0, listY, sw, listH}, static_cast<int>(memos.size()) + 1, selected,
                     [this](int index) { return memoTitle(index); },
                     [](int index) { return index == 0 ? UIIcon::Text : UIIcon::File; }, 0);

  const auto labels = mappedInput.mapLabels(tr(STR_MEMO_NEXT), tr(STR_MEMO_OPEN), "", tr(STR_BACK));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
