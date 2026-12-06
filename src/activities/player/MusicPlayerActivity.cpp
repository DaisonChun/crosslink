#include "MusicPlayerActivity.h"

#if FREEINK_DEVICE_READPICO && defined(BRIGHTOS_ENABLE_MP3_PLAYER)

#include <Arduino.h>
#include <AudioFileSource.h>
#include <AudioGeneratorMP3a.h>
#include <AudioOutput.h>
#include <FsHelpers.h>
#include <HalStorage.h>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include <algorithm>
#include <atomic>
#include <memory>

#include "BoardReadPicoPins.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "util/ButtonNavigator.h"

namespace {
constexpr uint32_t PWM_CARRIER_HZ = 62500;
constexpr uint8_t PWM_BITS = 8;
constexpr float PLAYBACK_GAIN = 1.0f;
constexpr int32_t PLAYBACK_PREAMP_NUMERATOR = 20;
constexpr int32_t PLAYBACK_PREAMP_DENOMINATOR = 1;
constexpr size_t AUDIO_READ_CACHE_BYTES = 128 * 1024;
constexpr size_t MAX_TRACKS = 256;
constexpr int MAX_SCAN_DEPTH = 12;

class HalAudioFileSource final : public AudioFileSource {
 public:
  explicit HalAudioFileSource(const std::string& path) { open(path.c_str()); }
  ~HalAudioFileSource() override { close(); }

  bool open(const char* filename) override {
    close();
    if (!Storage.openFileForRead("MP3", filename, file)) return false;
    cache = static_cast<uint8_t*>(heap_caps_malloc(AUDIO_READ_CACHE_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
    logicalPosition = 0;
    return true;
  }
  uint32_t read(void* data, uint32_t len) override {
    auto* output = static_cast<uint8_t*>(data);
    uint32_t copied = 0;
    while (copied < len) {
      if (cachePosition >= cacheValid) {
        cachePosition = 0;
        const int count = cache ? file.read(cache, AUDIO_READ_CACHE_BYTES) : 0;
        cacheValid = count > 0 ? static_cast<size_t>(count) : 0;
        if (!cacheValid) {
          const int direct = file.read(output + copied, len - copied);
          if (direct > 0) {
            copied += static_cast<uint32_t>(direct);
            logicalPosition += static_cast<uint32_t>(direct);
          }
          break;
        }
      }
      const size_t available = cacheValid - cachePosition;
      const size_t amount = std::min<size_t>(available, len - copied);
      memcpy(output + copied, cache + cachePosition, amount);
      cachePosition += amount;
      copied += static_cast<uint32_t>(amount);
      logicalPosition += static_cast<uint32_t>(amount);
    }
    return copied;
  }
  bool seek(int32_t pos, int dir) override {
    int64_t target = pos;
    if (dir == SEEK_CUR) target += static_cast<int64_t>(file.position());
    if (dir == SEEK_END) target += static_cast<int64_t>(file.size());
    if (target < 0 || !file.seek(static_cast<size_t>(target))) return false;
    cachePosition = 0;
    cacheValid = 0;
    logicalPosition = static_cast<uint32_t>(target);
    return true;
  }
  bool close() override {
    if (cache) heap_caps_free(cache);
    cache = nullptr;
    cachePosition = 0;
    cacheValid = 0;
    logicalPosition = 0;
    return file.close();
  }
  bool isOpen() override { return static_cast<bool>(file); }
  uint32_t getSize() override { return static_cast<uint32_t>(file.size()); }
  uint32_t getPos() override { return logicalPosition; }

 private:
  HalFile file;
  uint8_t* cache = nullptr;
  size_t cachePosition = 0;
  size_t cacheValid = 0;
  uint32_t logicalPosition = 0;
};

class ReadPicoPwmAudioOutput final : public AudioOutput {
 public:
  bool begin() override {
    if (!ledcAttach(READPICO_BUZZER, PWM_CARRIER_HZ, PWM_BITS)) return false;
    ledcWrite(READPICO_BUZZER, 128);
    running = true;
    nextSampleUs = esp_timer_get_time();
    return true;
  }
  bool SetRate(int hz) override {
    if (hz < 8000 || hz > 48000) return false;
    hertz = hz;
    samplePeriodUs = 1000000U / static_cast<uint32_t>(hz);
    return true;
  }
  bool SetChannels(int chan) override {
    channels = chan;
    return chan == 1 || chan == 2;
  }
  bool SetGain(float value) override {
    gain = std::clamp(value, 0.0f, 1.0f);
    return AudioOutput::SetGain(value);
  }
  bool ConsumeSample(int16_t sample[2]) override {
    if (!running || hertz == 0) return false;
    int32_t mono = channels == 2 ? (static_cast<int32_t>(sample[0]) + sample[1]) / 2 : sample[0];
    mono = static_cast<int32_t>(mono * gain);
    mono = mono * PLAYBACK_PREAMP_NUMERATOR / PLAYBACK_PREAMP_DENOMINATOR;
    mono = std::clamp<int32_t>(mono, -32768, 32767);
    const uint8_t duty = static_cast<uint8_t>(std::clamp<int32_t>((mono >> 8) + 128, 0, 255));
    const int64_t now = esp_timer_get_time();
    if (nextSampleUs > now) delayMicroseconds(static_cast<uint32_t>(nextSampleUs - now));
    nextSampleUs = std::max<int64_t>(nextSampleUs + samplePeriodUs, esp_timer_get_time());
    ledcWrite(READPICO_BUZZER, duty);
    if ((++sampleCounter & 0x1fff) == 0) vTaskDelay(1);
    return true;
  }
  bool stop() override {
    if (running) {
      ledcWrite(READPICO_BUZZER, 0);
      ledcDetach(READPICO_BUZZER);
      pinMode(READPICO_BUZZER, OUTPUT);
      digitalWrite(READPICO_BUZZER, LOW);
    }
    running = false;
    return true;
  }
  ~ReadPicoPwmAudioOutput() override { stop(); }

 private:
  bool running = false;
  float gain = PLAYBACK_GAIN;
  uint32_t samplePeriodUs = 23;
  uint32_t sampleCounter = 0;
  int64_t nextSampleUs = 0;
};
}  // namespace

class MusicPlaybackEngine {
 public:
  ~MusicPlaybackEngine() { stop(); }

  bool start(const std::string& path) {
    stop();
    trackPath = path;
    stopRequested = false;
    paused = false;
    state = State::Starting;
    progress = 0;
    return xTaskCreatePinnedToCore(taskEntry, "mp3-player", 12288, this, 1, &taskHandle, 0) == pdPASS;
  }

  void stop() {
    stopRequested = true;
    for (int i = 0; taskHandle && i < 150; ++i) vTaskDelay(pdMS_TO_TICKS(10));
    if (taskHandle) {
      vTaskDelete(taskHandle);
      taskHandle = nullptr;
    }
    pinMode(READPICO_BUZZER, OUTPUT);
    digitalWrite(READPICO_BUZZER, LOW);
  }

  void togglePause() { paused = !paused.load(); }
  bool isPaused() const { return paused; }
  bool isBuffering() const { return state == State::Starting; }
  bool isFinished() const { return state == State::Finished; }
  bool hasFailed() const { return state == State::Failed; }
  uint32_t getProgress() const { return progress; }

 private:
  enum class State { Idle, Starting, Playing, Finished, Failed };

  static void taskEntry(void* arg) { static_cast<MusicPlaybackEngine*>(arg)->run(); }

  void run() {
    HalAudioFileSource source(trackPath);
    ReadPicoPwmAudioOutput output;
    AudioGeneratorMP3a decoder;
    output.SetGain(PLAYBACK_GAIN);
    if (!source.isOpen() || !decoder.begin(&source, &output)) {
      state = State::Failed;
    } else {
      state = State::Playing;
      while (!stopRequested && decoder.isRunning()) {
        if (paused) {
          ledcWrite(READPICO_BUZZER, 128);
          vTaskDelay(pdMS_TO_TICKS(20));
          continue;
        }
        if (!decoder.loop()) break;
        const uint32_t total = source.getSize();
        progress = total ? source.getPos() * 100U / total : 0;
      }
      decoder.stop();
      output.stop();
      if (!stopRequested) {
        progress = 100;
        state = State::Finished;
      }
    }
    taskHandle = nullptr;
    vTaskDelete(nullptr);
  }

  std::string trackPath;
  TaskHandle_t taskHandle = nullptr;
  std::atomic<bool> stopRequested{false};
  std::atomic<bool> paused{false};
  std::atomic<State> state{State::Idle};
  std::atomic<uint32_t> progress{0};
};

MusicPlayerActivity::MusicPlayerActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                         std::string initialPath)
    : Activity("MusicPlayer", renderer, mappedInput), initialPath(std::move(initialPath)) {}

MusicPlayerActivity::~MusicPlayerActivity() {
  stopScan();
  stopPlayback();
}

void MusicPlayerActivity::onEnter() {
  Activity::onEnter();
  engine = std::make_unique<MusicPlaybackEngine>();
  scanComplete = false;
  scanCompletionHandled = false;
  if (!startScan()) {
    scanMusic();
    scanComplete = true;
  }
  requestUpdate(true);
}

void MusicPlayerActivity::onExit() {
  stopScan();
  stopPlayback();
  Activity::onExit();
}

void MusicPlayerActivity::scanTaskEntry(void* argument) {
  auto* activity = static_cast<MusicPlayerActivity*>(argument);
  activity->scanMusic();
  if (!activity->scanStopRequested) activity->scanComplete = true;
  activity->scanTaskHandle = nullptr;
  vTaskDelete(nullptr);
}

bool MusicPlayerActivity::startScan() {
  scanStopRequested = false;
  return xTaskCreatePinnedToCore(scanTaskEntry, "music-scan", 6144, this, 1, &scanTaskHandle, 0) == pdPASS;
}

void MusicPlayerActivity::stopScan() {
  scanStopRequested = true;
  for (int i = 0; scanTaskHandle && i < 200; ++i) vTaskDelay(pdMS_TO_TICKS(10));
  if (scanTaskHandle) {
    vTaskDelete(scanTaskHandle);
    scanTaskHandle = nullptr;
  }
}

void MusicPlayerActivity::scanMusic() {
  tracks.clear();
  scanDirectory("/", 0);
  std::sort(tracks.begin(), tracks.end());
  selectedIndex = 0;
}

void MusicPlayerActivity::scanDirectory(const std::string& directory, int depth) {
  if (scanStopRequested || depth > MAX_SCAN_DEPTH || tracks.size() >= MAX_TRACKS) return;
  auto dir = Storage.open(directory.c_str());
  if (!dir || !dir.isDirectory()) return;
  dir.rewindDirectory();
  char name[500];
  for (auto entry = dir.openNextFile(); entry && !scanStopRequested && tracks.size() < MAX_TRACKS;
       entry = dir.openNextFile()) {
    if (!entry.getName(name, sizeof(name)) || name[0] == '.') continue;
    std::string path = directory;
    if (path.back() != '/') path += '/';
    path += name;
    if (entry.isDirectory()) {
      scanDirectory(path, depth + 1);
    } else if (FsHelpers::checkFileExtension(path, ".mp3")) {
      tracks.push_back(std::move(path));
    }
  }
}

void MusicPlayerActivity::openTrack(size_t index) {
  if (index >= tracks.size()) return;
  selectedIndex = index;
  shownProgress = 101;
  view = View::Player;
  engine->start(tracks[selectedIndex]);
}

void MusicPlayerActivity::stopPlayback() {
  if (engine) engine->stop();
}

void MusicPlayerActivity::selectAdjacent(int delta) {
  if (tracks.empty()) return;
  stopPlayback();
  const int count = static_cast<int>(tracks.size());
  selectedIndex = static_cast<size_t>((static_cast<int>(selectedIndex) + delta + count) % count);
  openTrack(selectedIndex);
}

void MusicPlayerActivity::loop() {
  if (scanComplete && !scanCompletionHandled) {
    scanCompletionHandled = true;
    if (!initialPath.empty()) {
      const auto found = std::find(tracks.begin(), tracks.end(), initialPath);
      if (found != tracks.end()) openTrack(static_cast<size_t>(found - tracks.begin()));
    }
    requestUpdate();
    return;
  }

  if (view == View::Library) {
    if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
      stopScan();
      activityManager.goHome();
      return;
    }
    if (!scanComplete) return;
    if (mappedInput.wasReleased(MappedInputManager::Button::Confirm) && !tracks.empty()) {
      openTrack(selectedIndex);
      requestUpdate();
      return;
    }
    const int count = static_cast<int>(tracks.size());
    if (mappedInput.wasReleased(MappedInputManager::Button::Left) && count) {
      selectedIndex = ButtonNavigator::previousIndex(static_cast<int>(selectedIndex), count);
      requestUpdate();
    }
    if (mappedInput.wasReleased(MappedInputManager::Button::Right) && count) {
      selectedIndex = ButtonNavigator::nextIndex(static_cast<int>(selectedIndex), count);
      requestUpdate();
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    stopPlayback();
    view = View::Library;
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    engine->togglePause();
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    selectAdjacent(-1);
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    selectAdjacent(1);
    requestUpdate();
  }

  const uint32_t progress = engine->getProgress();
  if (progress != shownProgress && (progress % 2 == 0 || progress == 100)) {
    shownProgress = progress;
    requestUpdate();
  }
}

std::string MusicPlayerActivity::displayName(const std::string& trackPath) const {
  const size_t slash = trackPath.find_last_of('/');
  std::string name = slash == std::string::npos ? trackPath : trackPath.substr(slash + 1);
  const size_t dot = name.find_last_of('.');
  if (dot != std::string::npos) name.resize(dot);
  return name;
}

void MusicPlayerActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, "本地音乐");

  if (view == View::Library) {
    const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    const int contentHeight = height - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
    if (!scanComplete) {
      renderer.drawCenteredText(UI_10_FONT_ID, height / 2, "正在扫描音乐...");
    } else if (tracks.empty()) {
      renderer.drawCenteredText(UI_10_FONT_ID, height / 2, "未扫描到 MP3 文件");
    } else {
      GUI.drawList(renderer, Rect{0, contentTop, width, contentHeight}, static_cast<int>(tracks.size()),
                   static_cast<int>(selectedIndex),
                   [this](int index) { return displayName(tracks[static_cast<size_t>(index)]); }, nullptr,
                   [](int) { return UIIcon::File; }, [](int) { return std::string("MP3"); }, false);
    }
    const bool hasTracks = scanComplete && !tracks.empty();
    const auto labels = mappedInput.mapLabels("首页", hasTracks ? "播放" : "", hasTracks ? "上一首" : "",
                                              hasTracks ? "下一首" : "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else {
    renderer.drawCenteredText(UI_12_FONT_ID, height / 2 - 100, displayName(tracks[selectedIndex]).c_str(), true,
                              EpdFontFamily::BOLD);
    const char* state = engine->hasFailed()   ? "播放失败"
                        : engine->isFinished() ? "播放完毕"
                        : engine->isPaused()   ? "已暂停"
                        : engine->isBuffering() ? "正在缓存"
                                               : "正在播放";
    renderer.drawCenteredText(UI_10_FONT_ID, height / 2 - 35, state);
    const uint32_t progress = engine->getProgress();
    GUI.drawProgressBar(renderer, Rect{width / 6, height / 2 + 25, width * 2 / 3, 18}, progress, 100);
    const std::string progressText = std::to_string(progress) + "%";
    renderer.drawCenteredText(SMALL_FONT_ID, height / 2 + 75, progressText.c_str());
    const auto labels = mappedInput.mapLabels("列表", engine->isPaused() ? "播放" : "暂停", "上一首", "下一首");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}

#endif
