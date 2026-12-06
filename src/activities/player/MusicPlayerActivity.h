#pragma once

#include <atomic>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <memory>
#include <string>
#include <vector>

#include "../Activity.h"

class MusicPlaybackEngine;

class MusicPlayerActivity final : public Activity {
 public:
  MusicPlayerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::string initialPath = {});
  ~MusicPlayerActivity() override;

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return true; }
  bool skipLoopDelay() override { return false; }

 private:
  enum class View { Library, Player };

  static void scanTaskEntry(void* argument);
  bool startScan();
  void stopScan();
  void scanMusic();
  void scanDirectory(const std::string& directory, int depth);
  void openTrack(size_t index);
  void stopPlayback();
  void selectAdjacent(int delta);
  std::string displayName(const std::string& trackPath) const;

  std::string initialPath;
  std::vector<std::string> tracks;
  std::unique_ptr<MusicPlaybackEngine> engine;
  TaskHandle_t scanTaskHandle = nullptr;
  std::atomic<bool> scanStopRequested{false};
  std::atomic<bool> scanComplete{false};
  bool scanCompletionHandled = false;
  View view = View::Library;
  size_t selectedIndex = 0;
  uint32_t shownProgress = 101;
};
