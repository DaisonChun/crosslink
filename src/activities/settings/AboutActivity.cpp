#include "AboutActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>

#include <cstdio>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "images/DeveloperAvatar64.h"
#include "images/Logo64.h"
#include "images/Logo96.h"

namespace {
constexpr char DEVICE_MODEL[] = "BrightWeb eBook";
constexpr char CHIP_NAME[] = "ESP32-S3";
constexpr char POWERED_BY[] = "Powered by BrightWeb Dev Team";

void drawInfoRow(const GfxRenderer& renderer, const int x, const int y, const int width, const int height,
                 const char* label, const char* value, const bool separator) {
  constexpr int sidePadding = 24;
  const int textY = y + (height - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
  renderer.drawText(UI_10_FONT_ID, x + sidePadding, textY, label, true, EpdFontFamily::BOLD);
  const std::string safeValue = renderer.truncatedText(UI_10_FONT_ID, value, width / 2 - sidePadding);
  const int valueWidth = renderer.getTextWidth(UI_10_FONT_ID, safeValue.c_str());
  renderer.drawText(UI_10_FONT_ID, x + width - sidePadding - valueWidth, textY, safeValue.c_str());
  if (separator) renderer.drawLine(x + sidePadding, y + height - 1, x + width - sidePadding, y + height - 1, true);
}

void drawCenteredInColumn(const GfxRenderer& renderer, const int centerX, const int y, const char* text) {
  const int textWidth = renderer.getTextWidth(SMALL_FONT_ID, text);
  renderer.drawText(SMALL_FONT_ID, centerX - textWidth / 2, y, text);
}

}  // namespace

void AboutActivity::onEnter() {
  Activity::onEnter();
  requestUpdate();
}

void AboutActivity::loop() {
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    finish();
  }
}

void AboutActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto contentTop = metrics.topPadding + metrics.headerHeight;
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, "关于本机");

  constexpr int cardMargin = 28;
  constexpr int rowHeight = 70;
  constexpr int rowCount = 5;
  const int logoTop = contentTop + 20;
  renderer.drawImage(Logo96, (pageWidth - 96) / 2, logoTop, 96, 96);
  renderer.drawCenteredText(UI_12_FONT_ID, logoTop + 112, DEVICE_MODEL, true, EpdFontFamily::BOLD);
  renderer.drawCenteredText(SMALL_FONT_ID, logoTop + 158, CHIP_NAME);

  const int cardTop = logoTop + 202;
  const int cardWidth = pageWidth - cardMargin * 2;
  const int cardHeight = rowHeight * rowCount;
  renderer.fillRoundedRect(cardMargin, cardTop, cardWidth, cardHeight, 28, Color::White);
  renderer.drawRoundedRect(cardMargin, cardTop, cardWidth, cardHeight, 2, 28, true);
  drawInfoRow(renderer, cardMargin, cardTop, cardWidth, rowHeight, "名称", DEVICE_MODEL, true);
  drawInfoRow(renderer, cardMargin, cardTop + rowHeight, cardWidth, rowHeight, "系统版本", CROSSPOINT_VERSION, true);
  drawInfoRow(renderer, cardMargin, cardTop + rowHeight * 2, cardWidth, rowHeight, "型号名称", DEVICE_MODEL, true);
  drawInfoRow(renderer, cardMargin, cardTop + rowHeight * 3, cardWidth, rowHeight, "芯片", CHIP_NAME, true);
  drawInfoRow(renderer, cardMargin, cardTop + rowHeight * 4, cardWidth, rowHeight, "SD 卡",
              Storage.ready() ? "已连接" : "未接入", false);

  const int avatarTop = cardTop + cardHeight + 34;
  const int developerCenter = pageWidth / 4;
  const int designerCenter = pageWidth * 3 / 4;
  renderer.drawImage(DeveloperAvatar64, developerCenter - 32, avatarTop, 64, 64);
  renderer.drawImage(Logo64, designerCenter - 32, avatarTop, 64, 64);
  drawCenteredInColumn(renderer, developerCenter, avatarTop + 76, "开发者");
  drawCenteredInColumn(renderer, developerCenter, avatarTop + 100, "大猫Leopard");
  drawCenteredInColumn(renderer, designerCenter, avatarTop + 76, "联合视觉设计");
  drawCenteredInColumn(renderer, designerCenter, avatarTop + 100, "Bright");
  renderer.drawCenteredText(SMALL_FONT_ID, avatarTop + 140, POWERED_BY);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
