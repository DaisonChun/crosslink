#include "AiActivity.h"

#include <ArduinoJson.h>
#include <Logging.h>
#include <SecureHttpClient.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

#include "NetworkStartup.h"
#include "WifiCredentialStore.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
#ifndef BRIGHTOS_AI_API_URL
#define BRIGHTOS_AI_API_URL "https://api.qlqq.de/v1/chat/completions"
#endif
#ifndef BRIGHTOS_AI_API_KEY
#define BRIGHTOS_AI_API_KEY ""
#endif
#ifndef BRIGHTOS_AI_MODEL
#define BRIGHTOS_AI_MODEL "gpt-5.6-sol"
#endif

constexpr char kApiUrl[] = BRIGHTOS_AI_API_URL;
constexpr char kApiKey[] = BRIGHTOS_AI_API_KEY;
constexpr char kModel[] = BRIGHTOS_AI_MODEL;
constexpr uint32_t kWifiTimeoutMs = 20000;
constexpr uint32_t kRequestTimeoutMs = 60000;
constexpr size_t kMaxMessages = 20;

std::string responseText(const JsonDocument& doc) {
  const JsonVariantConst content = doc["choices"][0]["message"]["content"];
  if (content.is<const char*>()) {
    const char* direct = content.as<const char*>();
    if (direct && direct[0]) return direct;
  }
  if (content.is<JsonArrayConst>()) {
    for (JsonObjectConst part : content.as<JsonArrayConst>()) {
      const char* text = part["text"].as<const char*>();
      if (text && text[0]) return text;
    }
  }
  return {};
}
}  // namespace

void AiActivity::onEnter() {
  Activity::onEnter();
  startSavedWifi();
  requestUpdate();
}

void AiActivity::onExit() {
  Activity::onExit();
  if (broughtWifiUp && WiFi.status() != WL_CONNECTED) WiFi.mode(WIFI_OFF);
}

void AiActivity::startSavedWifi() {
  if (WiFi.status() == WL_CONNECTED) {
    state = State::Ready;
    return;
  }
  if (WIFI_STORE.getCredentialCount() == 0) WIFI_STORE.loadFromFile();

  wifiCandidates.clear();
  wifiCandidateIndex = 0;
  const std::string last = WIFI_STORE.getLastConnectedSsid();
  if (!last.empty()) {
    const auto credential = WIFI_STORE.findCredential(last);
    if (credential) wifiCandidates.push_back(*credential);
  }
  for (size_t i = 0; i < WIFI_STORE.getCredentialCount(); ++i) {
    const auto credential = WIFI_STORE.getCredentialAt(i);
    if (credential && credential->ssid != last) wifiCandidates.push_back(*credential);
  }
  if (wifiCandidates.empty()) {
    state = State::NoSavedWifi;
    return;
  }

  WiFi.persistent(false);
  if (!NetworkStartup::setMode(renderer, WIFI_STA)) {
    state = State::ConnectFailed;
    return;
  }
  broughtWifiUp = true;
  if (!startNextWifiCandidate()) state = State::ConnectFailed;
}

bool AiActivity::startNextWifiCandidate() {
  if (wifiCandidateIndex >= wifiCandidates.size()) return false;

  const WifiCredential& credential = wifiCandidates[wifiCandidateIndex++];
  connectingSsid = credential.ssid;
  WiFi.disconnect(true, true);
  delay(100);
  if (credential.password.empty())
    WiFi.begin(credential.ssid.c_str());
  else
    WiFi.begin(credential.ssid.c_str(), credential.password.c_str());
  connectStartedMs = millis();
  state = State::Connecting;
  requestUpdate();
  return true;
}

void AiActivity::openKeyboard() {
  if (keyboardOpen || state == State::Connecting || WiFi.status() != WL_CONNECTED) return;
  keyboardOpen = startActivityForResultWith<KeyboardEntryActivity>(
      [this](const ActivityResult& result) {
        keyboardOpen = false;
        if (!result.isCancelled) {
          draft = std::get<KeyboardResult>(result.data).text;
          if (!draft.empty()) {
            pendingPrompt = draft;
            appendMessage(true, draft);
            draft.clear();
            scrollFromBottom = 0;
            submitPending = true;
          }
        }
        requestUpdate();
      },
      "Bright AI", draft, 256, InputType::ChineseText);
}

void AiActivity::appendMessage(const bool user, std::string text) {
  if (text.empty()) return;
  messages.push_back(Message{user, std::move(text)});
  while (messages.size() > kMaxMessages) messages.erase(messages.begin());
}

void AiActivity::submitPrompt() {
  submitPending = false;
  if (kApiKey[0] == '\0') {
    errorDetail = "AI API 密钥未配置";
    state = State::RequestFailed;
    requestUpdate();
    return;
  }
  state = State::Thinking;
  errorDetail.clear();
  requestUpdateAndWait();

  JsonDocument request;
  request["model"] = kModel;
  JsonArray messages = request["messages"].to<JsonArray>();
  for (const Message& item : this->messages) {
    JsonObject message = messages.add<JsonObject>();
    message["role"] = item.user ? "user" : "assistant";
    message["content"] = item.text;
  }
  request["max_tokens"] = 512;
  std::string body;
  serializeJson(request, body);

  freeink::SecureHttpClient http;
  http.setInsecure();
  http.setTimeout(kRequestTimeoutMs);
  http.setFollowRedirects(3);
  http.setUserAgent("curl/8.7.1");
  if (!http.begin(kApiUrl)) {
    errorDetail = "API 地址无效";
    state = State::RequestFailed;
    requestUpdate();
    return;
  }
  http.addHeader("Authorization", std::string("Bearer ") + kApiKey);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  LOG_INF("AI", "request start: wifi=%d rssi=%d free=%u largest=%u body=%u", static_cast<int>(WiFi.status()),
          WiFi.RSSI(), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_DEFAULT)),
          static_cast<unsigned>(body.size()));
  const int status = http.sendRequest("POST", body);
  const std::string raw = http.getString();
  const bool complete = http.responseComplete();
  LOG_INF("AI", "response: status=%d bytes=%u complete=%d free=%u largest=%u", status,
          static_cast<unsigned>(raw.size()), complete,
          static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_8BIT | MALLOC_CAP_DEFAULT)));
  if (!raw.empty()) LOG_INF("AI", "response prefix: %.320s", raw.c_str());
  http.end();

  JsonDocument response;
  const DeserializationError jsonError = deserializeJson(response, raw);
  if (status < 200 || status >= 300 || !complete || jsonError != DeserializationError::Ok) {
    const char* message = response["error"]["message"] | nullptr;
    if (message && message[0])
      errorDetail = message;
    else if (status <= 0)
      errorDetail = std::string("传输失败 ") + std::to_string(status);
    else if (!complete)
      errorDetail = std::string("HTTP ") + std::to_string(status) + " 响应不完整";
    else if (jsonError != DeserializationError::Ok)
      errorDetail = std::string("JSON: ") + jsonError.c_str() + " / " + raw.substr(0, 80);
    else
      errorDetail = std::string("HTTP ") + std::to_string(status) + " / " + raw.substr(0, 80);
    state = State::RequestFailed;
  } else {
    std::string answer = responseText(response);
    const JsonVariantConst content = response["choices"][0]["message"]["content"];
    LOG_INF("AI", "parsed content: null=%d string=%d array=%d answer=%u", content.isNull(),
            content.is<const char*>(), content.is<JsonArrayConst>(), static_cast<unsigned>(answer.size()));
    if (answer.empty()) {
      errorDetail = std::string("响应缺少正文 / ") + raw.substr(0, 80);
      state = State::RequestFailed;
    } else {
      appendMessage(false, std::move(answer));
      pendingPrompt.clear();
      scrollFromBottom = 0;
      state = State::Ready;
    }
  }
  requestUpdate();
}

void AiActivity::loop() {
  if (state == State::Connecting) {
    if (WiFi.status() == WL_CONNECTED) {
      WIFI_STORE.setLastConnectedSsid(WiFi.SSID().c_str());
      state = State::Ready;
      requestUpdate();
      openKeyboard();
    } else if (millis() - connectStartedMs >= kWifiTimeoutMs) {
      if (!startNextWifiCandidate()) {
        state = State::ConnectFailed;
        requestUpdate();
      }
    }
    return;
  }
  if (submitPending) {
    submitPrompt();
    return;
  }
  const bool backPressed = mappedInput.wasReleased(MappedInputManager::Button::Back);
  const bool confirmPressed = mappedInput.wasReleased(MappedInputManager::Button::Confirm);
  if (state == State::RequestFailed && (backPressed || confirmPressed)) {
    if (!pendingPrompt.empty()) submitPending = true;
    requestUpdate();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    finish();
    return;
  }
  if (backPressed || confirmPressed) {
    if (state == State::ConnectFailed || state == State::NoSavedWifi)
      startSavedWifi();
    else
      openKeyboard();
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Up) && !messages.empty()) {
    scrollFromBottom = std::min(scrollFromBottom + 1, static_cast<int>(messages.size()) - 1);
    requestUpdate();
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Down) && scrollFromBottom > 0) {
    --scrollFromBottom;
    requestUpdate();
  }
}

void AiActivity::render(RenderLock&&) {
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  renderer.clearScreen();
  if (state == State::Connecting) {
    renderer.drawCenteredText(UI_12_FONT_ID, height / 2 - 20, "正在连接已保存的 Wi-Fi…", true,
                              EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, height / 2 + 30, connectingSsid.c_str(), true);
  } else if (state == State::NoSavedWifi) {
    renderer.drawCenteredText(UI_12_FONT_ID, height / 2 - 20, "没有已保存的 Wi-Fi", true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, height / 2 + 30, "请先在网络设置中连接一次");
  } else if (state == State::ConnectFailed) {
    renderer.drawCenteredText(UI_12_FONT_ID, height / 2 - 20, "Wi-Fi 连接超时", true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, height / 2 + 30, "按圆形键重试");
  } else {
    constexpr int margin = 18;
    constexpr int gap = 12;
    constexpr int padding = 12;
    const int headerBottom = 84;
    const int composerHeight = 72;
    const int viewportBottom = height - composerHeight - 8;
    const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);

    renderer.drawText(UI_12_FONT_ID, margin, 28, "BrightAI", true, EpdFontFamily::BOLD);
    renderer.drawText(UI_10_FONT_ID, width - 126, 34, "Deep thinking", true);
    renderer.drawLine(margin, headerBottom, width - margin, headerBottom, 1, true);

    struct Block {
      int index;
      int height;
      std::vector<std::string> lines;
    };
    std::vector<Block> blocks;
    int used = 0;
    int end = static_cast<int>(messages.size()) - scrollFromBottom;
    for (int i = end - 1; i >= 0; --i) {
      const bool user = messages[i].user;
      const int bubbleWidth = user ? width * 4 / 5 : width - margin * 2;
      auto lines = renderer.wrappedText(UI_10_FONT_ID, messages[i].text.c_str(), bubbleWidth - padding * 2, 10);
      const int blockHeight = std::max(lineHeight + padding * 2, static_cast<int>(lines.size()) * lineHeight + padding * 2 +
                                                                    (user ? 0 : lineHeight));
      if (!blocks.empty() && used + gap + blockHeight > viewportBottom - headerBottom) break;
      used += (blocks.empty() ? 0 : gap) + blockHeight;
      blocks.push_back(Block{i, blockHeight, std::move(lines)});
    }

    int y = viewportBottom - used;
    for (auto it = blocks.rbegin(); it != blocks.rend(); ++it) {
      const Message& message = messages[it->index];
      const int bubbleWidth = message.user ? width * 4 / 5 : width - margin * 2;
      const int x = message.user ? width - margin - bubbleWidth : margin;
      if (message.user) {
        renderer.fillRoundedRect(x, y, bubbleWidth, it->height, 8, Color::White);
        renderer.drawRoundedRect(x, y, bubbleWidth, it->height, 2, 8, true);
      } else {
        renderer.drawText(UI_10_FONT_ID, x, y, "BrightAI", true, EpdFontFamily::BOLD);
      }
      int textY = y + padding + (message.user ? 0 : lineHeight);
      for (const std::string& line : it->lines) {
        renderer.drawText(UI_10_FONT_ID, x + padding, textY, line.c_str(), true);
        textY += lineHeight;
      }
      y += it->height + gap;
    }

    if (messages.empty()) {
      renderer.drawCenteredText(UI_12_FONT_ID, height / 2 - 40, "你好，我是 BrightAI", true,
                                EpdFontFamily::BOLD);
      renderer.drawCenteredText(UI_10_FONT_ID, height / 2 + 8, "有什么可以帮你？", true);
    }
    if (state == State::Thinking) {
      renderer.drawText(UI_10_FONT_ID, margin + padding, viewportBottom - lineHeight, "BrightAI  思考中…", true,
                        EpdFontFamily::BOLD);
    } else if (state == State::RequestFailed) {
      const std::string detail = renderer.truncatedText(UI_10_FONT_ID, errorDetail.c_str(), width - margin * 2 - 24);
      renderer.drawText(UI_10_FONT_ID, margin + padding, viewportBottom - lineHeight, detail.c_str(), true);
    }

    const int composerY = height - composerHeight;
    renderer.drawRoundedRect(margin, composerY + 4, width - margin * 2, 48, 2, 8, true);
    renderer.drawText(UI_10_FONT_ID, margin + 16, composerY + 17,
                      state == State::RequestFailed ? "圆形键重试" : "圆形键输入问题", true);
    renderer.drawText(UI_10_FONT_ID, width - 144, composerY + 17, "↑↓ 历史  →退出", true);
  }

  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}
