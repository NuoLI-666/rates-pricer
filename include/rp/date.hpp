#pragma once

#include <string>

namespace rp {

// A calendar date stored as a day count since 1970-01-01 (proleptic Gregorian).
class Date {
public:
    Date() = default;
    Date(int year, int month, int day);

    static Date fromSerial(int serial);
    // Parses "YYYY-MM-DD".
    static Date parse(const std::string& iso);

    int serial() const { return serial_; }
    int year() const;
    int month() const;
    int day() const;
    // ISO weekday: 1 = Monday ... 7 = Sunday.
    int weekday() const;
    bool isWeekend() const { return weekday() >= 6; }
    bool isEndOfMonth() const;

    Date addDays(int n) const { return fromSerial(serial_ + n); }
    // Adds calendar months; the day is clamped to the end of the target month.
    Date addMonths(int n) const;
    Date addYears(int n) const { return addMonths(12 * n); }

    std::string iso() const;

    static bool isLeap(int year);
    static int daysInMonth(int year, int month);

    friend bool operator==(const Date& a, const Date& b) { return a.serial_ == b.serial_; }
    friend bool operator!=(const Date& a, const Date& b) { return a.serial_ != b.serial_; }
    friend bool operator<(const Date& a, const Date& b) { return a.serial_ < b.serial_; }
    friend bool operator<=(const Date& a, const Date& b) { return a.serial_ <= b.serial_; }
    friend bool operator>(const Date& a, const Date& b) { return a.serial_ > b.serial_; }
    friend bool operator>=(const Date& a, const Date& b) { return a.serial_ >= b.serial_; }
    friend int operator-(const Date& a, const Date& b) { return a.serial_ - b.serial_; }

private:
    int serial_ = 0;
};

}  // namespace rp
