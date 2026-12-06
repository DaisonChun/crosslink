#pragma once

#include <vector>

#include "WifiCredentialStore.h"
#include "activities/Activity.h"

class AiActivity final : public Activity {
 public:
  AiActivity(GfxRenderer& renderer, MappedInputManager& mappedInput) : Activity("BrightAI", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return true; }

 private:
  enum class State { Connecting, Ready, Thinking, NoSavedWifi, ConnectFailed, RequestFailed };

  struct Message {
    bool user = false;
    std::string text;
  };

  std::string draft;
  std::string pendingPrompt;
  std::string errorDetail;
  std::vector<Message> messages;
  int scrollFromBottom = 0;
  bool keyboardOpen = false;
  bool submitPending = false;
  bool broughtWifiUp = false;
  uint32_t connectStartedMs = 0;
  size_t wifiCandidateIndex = 0;
  std::vector<WifiCredential> wifiCandidates;
  std::string connectingSsid;
  State state = State::Connecting;

  void startSavedWifi();
  bool startNextWifiCandidate();
  void submitPrompt();
  void openKeyboard();
  void appendMessage(bool user, std::string text);
};
