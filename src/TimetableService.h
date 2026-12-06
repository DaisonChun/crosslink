#pragma once

#include <cstdint>
#include <string>
#include <vector>

class TimetableService {
 public:
  struct Course {
    uint8_t weekday = 0;
    uint16_t startMinute = 0;
    uint16_t endMinute = 0;
    std::string name;
  };

  void begin();
  void update();
  const std::vector<Course>& courses() const { return courses_; }

 private:
  bool load();
  void ensureTemplate();

  std::vector<Course> courses_;
  uint32_t lastCheckMs_ = 0;
  uint32_t lastReloadCheckMs_ = 0;
  uint32_t loadedModificationTime_ = 0;
  int lastReminderKey_ = -1;
};

extern TimetableService timetableService;
