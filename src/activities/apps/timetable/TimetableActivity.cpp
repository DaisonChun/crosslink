#include "TimetableActivity.h"

#include <HalClock.h>
#include <I18n.h>

#include <cstdio>
#include <ctime>

#include "TimetableService.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr const char* kWeekdays[] = {"周一", "周二", "周三", "周四", "周五"};
}

void TimetableActivity::onEnter() {
  Activity::onEnter();
  struct tm local {};
  if (halClock.localTime(local)) {
    const int today = local.tm_wday == 0 ? 7 : local.tm_wday;
    if (today >= 1 && today <= 5) weekday = static_cast<uint8_t>(today);
  }
  requestUpdate();
}

void TimetableActivity::loop() {
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    activityManager.goToApps();
    return;
  }
  const bool previous = mappedInput.wasReleased(MappedInputManager::Button::Left) ||
                        mappedInput.wasReleased(MappedInputManager::Button::Up) ||
                        mappedInput.wasReleased(MappedInputManager::Button::PageBack);
  const bool next = mappedInput.wasReleased(MappedInputManager::Button::Right) ||
                    mappedInput.wasReleased(MappedInputManager::Button::Down) ||
                    mappedInput.wasReleased(MappedInputManager::Button::PageForward);
  if (previous) {
    weekday = weekday == 1 ? 5 : weekday - 1;
    requestUpdate();
  } else if (next) {
    weekday = weekday == 5 ? 1 : weekday + 1;
    requestUpdate();
  }
}

void TimetableActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int sw = renderer.getScreenWidth();
  const int sh = renderer.getScreenHeight();
  renderer.clearScreen();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, sw, metrics.headerHeight}, tr(STR_TIMETABLE));

  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  renderer.drawCenteredText(UI_12_FONT_ID, top + 24, kWeekdays[weekday - 1], true, EpdFontFamily::BOLD);
  int row = 0;
  const int rowTop = top + 72;
  const int rowHeight = std::max(58, (sh - rowTop - metrics.buttonHintsHeight - 20) / 9);
  for (const auto& course : timetableService.courses()) {
    if (course.weekday != weekday || row >= 9) continue;
    const int y = rowTop + row * rowHeight;
    char period[32];
    snprintf(period, sizeof(period), "%d  %02u:%02u-%02u:%02u", row + 1, course.startMinute / 60,
             course.startMinute % 60, course.endMinute / 60, course.endMinute % 60);
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y + 8, period);
    const int nameWidth = renderer.getTextWidth(UI_12_FONT_ID, course.name.c_str());
    renderer.drawText(UI_12_FONT_ID, sw - metrics.contentSidePadding - nameWidth, y + 8, course.name.c_str());
    renderer.drawLine(metrics.contentSidePadding, y + rowHeight - 1, sw - metrics.contentSidePadding,
                      y + rowHeight - 1, false);
    ++row;
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "上一天", "下一天");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
