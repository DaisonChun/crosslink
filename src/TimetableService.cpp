#include "TimetableService.h"

#include <Arduino.h>
#include <HalClock.h>
#include <HalStorage.h>
#include <Logging.h>

#include <cstdio>
#include <ctime>

#include "activities/Activity.h"
#include "activities/ActivityManager.h"

namespace {
constexpr char kTimetablePath[] = "/timetable.csv";
constexpr size_t kMaxTimetableBytes = 16 * 1024;
constexpr uint32_t kCheckIntervalMs = 15 * 1000;
constexpr uint32_t kReloadIntervalMs = 60 * 1000;
constexpr char kBuiltInTimetable[] =
    "weekday,start,end,course\n"
    "1,08:00,08:40,地理\n"
    "1,08:50,09:30,英语\n"
    "1,09:40,10:20,生物\n"
    "1,10:50,11:30,数学\n"
    "1,11:40,12:20,体育\n"
    "1,14:00,14:40,自习\n"
    "1,14:50,15:30,语文\n"
    "1,15:45,16:25,英语阅读/心理\n"
    "1,16:35,17:15,班会\n"
    "2,08:00,08:40,语文\n"
    "2,08:50,09:30,信息\n"
    "2,09:40,10:20,数学\n"
    "2,10:50,11:30,数学\n"
    "2,11:40,12:20,英语\n"
    "2,14:00,14:40,复习\n"
    "2,14:50,15:30,物理\n"
    "2,15:45,16:25,活动\n"
    "2,16:35,17:15,自习\n"
    "3,08:00,08:40,语文\n"
    "3,08:50,09:30,语文\n"
    "3,09:40,10:20,数学\n"
    "3,10:50,11:30,道法\n"
    "3,11:40,12:20,物理\n"
    "3,14:00,14:40,英语\n"
    "3,14:50,15:30,历史\n"
    "3,15:45,16:25,社团\n"
    "3,16:35,17:15,劳动\n"
    "4,08:00,08:40,英语\n"
    "4,08:50,09:30,英语\n"
    "4,09:40,10:20,体育\n"
    "4,10:50,11:30,数学\n"
    "4,11:40,12:20,语文\n"
    "4,14:00,14:40,音乐\n"
    "4,14:50,15:30,地理\n"
    "4,15:45,16:25,生物\n"
    "4,16:35,17:15,自习\n"
    "5,08:00,08:40,物理\n"
    "5,08:50,09:30,历史\n"
    "5,09:40,10:20,道法\n"
    "5,10:50,11:30,数学\n"
    "5,11:40,12:20,英语\n"
    "5,14:00,14:40,体育\n"
    "5,14:50,15:30,美术\n"
    "5,15:45,16:25,语文阅读\n"
    "5,16:35,17:15,自习\n";

std::string trim(std::string value) {
  const auto first = value.find_first_not_of(" \t\r");
  if (first == std::string::npos) return {};
  const auto last = value.find_last_not_of(" \t\r");
  return value.substr(first, last - first + 1);
}

std::string expandedCourseName(const std::string& name) {
  struct CourseAlias {
    const char* shortName;
    const char* fullName;
  };
  static constexpr CourseAlias aliases[] = {
      {"地", "地理"},       {"英", "英语"},       {"语", "语文"},
      {"数", "数学"},       {"体", "体育"},       {"自", "自习"},
      {"生", "生物"},       {"英阅/心", "英语阅读/心理健康"},
      {"班", "班会"},       {"信", "信息技术"},   {"复", "复语"},
      {"物", "物理"},       {"活", "活动课"},     {"道", "道德与法治"},
      {"历", "历史"},       {"音", "音乐"},       {"美", "美术"},
      {"语阅", "语文阅读"},
  };
  for (const auto& alias : aliases) {
    if (name == alias.shortName) return alias.fullName;
  }
  return name;
}

bool parseTime(const std::string& value, uint16_t& minute) {
  int hour = -1;
  int min = -1;
  char tail = 0;
  if (sscanf(value.c_str(), "%d:%d%c", &hour, &min, &tail) != 2 || hour < 0 || hour > 23 || min < 0 || min > 59) {
    return false;
  }
  minute = static_cast<uint16_t>(hour * 60 + min);
  return true;
}

std::vector<std::string> splitCsv(const std::string& line) {
  std::vector<std::string> fields;
  std::string field;
  bool quoted = false;
  for (size_t i = 0; i < line.size(); ++i) {
    const char ch = line[i];
    if (ch == '"') {
      if (quoted && i + 1 < line.size() && line[i + 1] == '"') {
        field.push_back('"');
        ++i;
      } else {
        quoted = !quoted;
      }
    } else if (ch == ',' && !quoted) {
      fields.push_back(trim(std::move(field)));
      field.clear();
    } else {
      field.push_back(ch);
    }
  }
  fields.push_back(trim(std::move(field)));
  return fields;
}
}  // namespace

TimetableService timetableService;

void TimetableService::begin() {
  ensureTemplate();
  load();
}

void TimetableService::ensureTemplate() {
  if (!Storage.ready()) return;
  std::string current;
  if (Storage.exists(kTimetablePath) &&
      Storage.readFileToString("TABLE", kTimetablePath, kMaxTimetableBytes, current) &&
      current == kBuiltInTimetable) {
    return;
  }
  if (!Storage.writeFile(kTimetablePath, String(kBuiltInTimetable))) {
    LOG_ERR("TABLE", "Cannot install built-in timetable");
  }
}

bool TimetableService::load() {
  courses_.clear();
  if (!Storage.ready() || !Storage.exists(kTimetablePath)) return false;

  std::string content;
  HalFile source;
  if (!Storage.openFileForRead("TABLE", kTimetablePath, source)) return false;
  loadedModificationTime_ = source.modificationTime();
  source.close();
  if (!Storage.readFileToString("TABLE", kTimetablePath, kMaxTimetableBytes, content)) return false;

  size_t cursor = 0;
  int lineNumber = 0;
  while (cursor <= content.size()) {
    const size_t end = content.find('\n', cursor);
    const std::string line = content.substr(cursor, end == std::string::npos ? std::string::npos : end - cursor);
    cursor = end == std::string::npos ? content.size() + 1 : end + 1;
    ++lineNumber;
    if (line.empty() || line[0] == '#') continue;

    const auto fields = splitCsv(line);
    if (fields.size() < 4 || (lineNumber == 1 && fields[0] == "weekday")) continue;
    const int weekday = atoi(fields[0].c_str());
    Course course;
    if (weekday < 1 || weekday > 7 || !parseTime(fields[1], course.startMinute) ||
        !parseTime(fields[2], course.endMinute) || course.endMinute <= course.startMinute || fields[3].empty()) {
      LOG_ERR("TABLE", "Invalid timetable row %d", lineNumber);
      continue;
    }
    course.weekday = static_cast<uint8_t>(weekday);
    course.name = expandedCourseName(fields[3]);
    courses_.push_back(std::move(course));
  }
  LOG_INF("TABLE", "Loaded %u courses", static_cast<unsigned>(courses_.size()));
  return true;
}

void TimetableService::update() {
  if (millis() - lastReloadCheckMs_ >= kReloadIntervalMs) {
    lastReloadCheckMs_ = millis();
    HalFile source;
    if (Storage.openFileForRead("TABLE", kTimetablePath, source)) {
      const uint32_t modified = source.modificationTime();
      source.close();
      if (modified != loadedModificationTime_) load();
    }
  }
  if (millis() - lastCheckMs_ < kCheckIntervalMs) return;
  lastCheckMs_ = millis();

  struct tm local{};
  if (!halClock.localTime(local)) return;
  const int weekday = local.tm_wday == 0 ? 7 : local.tm_wday;
  const int minute = local.tm_hour * 60 + local.tm_min;
  const int dayKey = (local.tm_year + 1900) * 1000 + local.tm_yday;

  for (size_t i = 0; i < courses_.size(); ++i) {
    const Course& course = courses_[i];
    if (course.weekday != weekday || course.startMinute != minute) continue;
    const int reminderKey = dayKey * 10000 + minute * 10 + static_cast<int>(i % 10);
    if (reminderKey == lastReminderKey_) return;
    lastReminderKey_ = reminderKey;
    std::string body = course.name;
    char period[24];
    snprintf(period, sizeof(period), "\n%02u:%02u - %02u:%02u", course.startMinute / 60, course.startMinute % 60,
             course.endMinute / 60, course.endMinute % 60);
    body += period;
    activityManager.showTimetableReminder("上课提醒", std::move(body));
    return;
  }
}
