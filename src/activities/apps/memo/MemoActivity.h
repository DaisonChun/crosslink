#pragma once

#include <string>
#include <vector>

#include "activities/Activity.h"

class MemoActivity final : public Activity {
 public:
  MemoActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("Memo", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  struct Memo {
    std::string path;
    std::string text;
  };

  void loadMemos();
  void migrateLegacyMemo();
  bool saveMemo(const std::string& path, const std::string& text);
  std::string nextMemoPath() const;
  std::string memoTitle(int index) const;
  void editSelected();
  void selectNext();

  std::vector<Memo> memos;
  int selected = 0;
  bool editorOpen = false;
};
