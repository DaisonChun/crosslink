#pragma once

#include "activities/Activity.h"

class TimetableActivity final : public Activity {
 public:
  TimetableActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("Timetable", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  uint8_t weekday = 1;
};
