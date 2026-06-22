#include "rtc_manager.h"
#include <Arduino.h>
#include <RtcDS1302.h>
#include <ThreeWire.h>
#include <time.h>
#include <string.h>

// DS1302 pins
#define RTC_CLK_PIN 32
#define RTC_DAT_PIN 33
#define RTC_RST_PIN 2   // Changed from 34 (input-only) to 2

// DS1302 connection
ThreeWire myWire(RTC_DAT_PIN, RTC_CLK_PIN, RTC_RST_PIN);
RtcDS1302<ThreeWire> Rtc(myWire);

// Return true if year is leap year
static bool isLeapYear(int year) {
  return ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
}

// Return number of days in month
static int daysInMonth(int year, int month) {
  static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

  if (month < 1 || month > 12) {
    return 0;
  }

  if (month == 2 && isLeapYear(year)) {
    return 29;
  }

  return days[month - 1];
}

// Calculate weekday from date
// Return: 0 = Sunday, 1 = Monday, ..., 6 = Saturday
static int calculateWeekday(int year, int month, int day) {
  // Sakamoto algorithm
  static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

  if (month < 3) {
    year -= 1;
  }

  return (year + year / 4 - year / 100 + year / 400 + offsets[month - 1] + day) % 7;
}

static bool isDateTimeFieldsValid(int year, int month, int day, int hour, int minute, int second) {
  if (year < 2024 || year > 2099) {
    return false;
  }

  int maxDay = daysInMonth(year, month);
  if (maxDay == 0) {
    return false;
  }

  if (day < 1 || day > maxDay) {
    return false;
  }

  if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || second < 0 || second > 59) {
    return false;
  }

  return true;
}

// Initialize DS1302 RTC module
void initRTC() {
  Serial.println("Initializing DS1302 RTC...");

  Rtc.Begin();

  // Check if RTC is write protected
  if (Rtc.GetIsWriteProtected()) {
    Serial.println("RTC was write protected, enabling writing now");
    Rtc.SetIsWriteProtected(false);
  }

  // Check if RTC is running
  if (!Rtc.GetIsRunning()) {
    Serial.println("RTC was not actively running, starting now");
    Rtc.SetIsRunning(true);
  }

  // Get current RTC time
  RtcDateTime now = Rtc.GetDateTime();

  if (!now.IsValid()) {
    Serial.println("RTC lost confidence in the DateTime!");
  } else {
    int wday = calculateWeekday(now.Year(), now.Month(), now.Day());
    Serial.printf("RTC initialized. Current time: %04d-%02d-%02d %02d:%02d:%02d, wday=%d\n",
                  now.Year(), now.Month(), now.Day(),
                  now.Hour(), now.Minute(), now.Second(),
                  wday);
  }
}

// Sync RTC time from NTP
bool syncRTCFromNTP(const struct tm& timeinfo) {
  int year = timeinfo.tm_year + 1900;
  int month = timeinfo.tm_mon + 1;
  int day = timeinfo.tm_mday;
  int hour = timeinfo.tm_hour;
  int minute = timeinfo.tm_min;
  int second = timeinfo.tm_sec;

  // Không ghi thời gian rác vào RTC
  if (!isDateTimeFieldsValid(year, month, day, hour, minute, second)) {
    Serial.printf("Refuse to sync RTC: invalid NTP time %04d-%02d-%02d %02d:%02d:%02d\n",
                  year, month, day, hour, minute, second);
    return false;
  }

  // Nếu RTC đang khóa ghi thì mở khóa
  if (Rtc.GetIsWriteProtected()) {
    Serial.println("RTC write protected, disabling write protection...");
    Rtc.SetIsWriteProtected(false);
  }

  // Nếu RTC đang dừng oscillator thì bật lại
  if (!Rtc.GetIsRunning()) {
    Serial.println("RTC was not running, starting now...");
    Rtc.SetIsRunning(true);
  }

  RtcDateTime ntpTime(year, month, day, hour, minute, second);

  Rtc.SetDateTime(ntpTime);
  delay(20);

  // Đọc lại để xác minh
  RtcDateTime verify = Rtc.GetDateTime();

  if (!verify.IsValid()) {
    Serial.println("RTC sync failed: verify time invalid");
    return false;
  }

  int verifyYear = verify.Year();
  int verifyMonth = verify.Month();
  int verifyDay = verify.Day();
  int verifyHour = verify.Hour();
  int verifyMinute = verify.Minute();
  int verifySecond = verify.Second();

  if (!isDateTimeFieldsValid(verifyYear, verifyMonth, verifyDay, verifyHour, verifyMinute, verifySecond)) {
    Serial.println("RTC sync failed: verify fields invalid");
    return false;
  }

  Serial.printf("RTC synced from NTP: %04d-%02d-%02d %02d:%02d:%02d, wday=%d\n",
                ntpTime.Year(), ntpTime.Month(), ntpTime.Day(),
                ntpTime.Hour(), ntpTime.Minute(), ntpTime.Second(),
                calculateWeekday(ntpTime.Year(), ntpTime.Month(), ntpTime.Day()));

  Serial.printf("RTC verify after sync: %04d-%02d-%02d %02d:%02d:%02d, wday=%d\n",
                verify.Year(), verify.Month(), verify.Day(),
                verify.Hour(), verify.Minute(), verify.Second(),
                calculateWeekday(verify.Year(), verify.Month(), verify.Day()));

  return true;
}

// Get time from RTC (fallback when WiFi is down)
bool getRTCTime(struct tm& timeinfo) {
  RtcDateTime now = Rtc.GetDateTime();

  if (!now.IsValid()) {
    Serial.println("RTC time invalid");
    return false;
  }

  int year = now.Year();
  int month = now.Month();
  int day = now.Day();
  int hour = now.Hour();
  int minute = now.Minute();
  int second = now.Second();

  // Chặn RTC rác, ví dụ 2000/1970/2165...
  if (!isDateTimeFieldsValid(year, month, day, hour, minute, second)) {
    Serial.printf("RTC date/time field invalid: %04d-%02d-%02d %02d:%02d:%02d\n",
                  year, month, day, hour, minute, second);
    return false;
  }

  memset(&timeinfo, 0, sizeof(struct tm));

  timeinfo.tm_year = year - 1900;
  timeinfo.tm_mon = month - 1;
  timeinfo.tm_mday = day;
  timeinfo.tm_hour = hour;
  timeinfo.tm_min = minute;
  timeinfo.tm_sec = second;

  // Quan trọng:
  // DS1302/RtcDateTime không tự điền tm_wday cho struct tm.
  // Nếu không set dòng này, tm_wday sẽ là 0 và màn hình sẽ hiện Chủ nhật.
  timeinfo.tm_wday = calculateWeekday(year, month, day);
  timeinfo.tm_isdst = 0;

  return true;
}

// Check if RTC is valid and running
bool isRTCValid() {
  RtcDateTime now = Rtc.GetDateTime();

  if (!now.IsValid() || !Rtc.GetIsRunning()) {
    return false;
  }

  return isDateTimeFieldsValid(
    now.Year(),
    now.Month(),
    now.Day(),
    now.Hour(),
    now.Minute(),
    now.Second()
  );
}
