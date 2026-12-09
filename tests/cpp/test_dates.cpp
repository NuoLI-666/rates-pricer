#include <gtest/gtest.h>

#include "rp/calendar.hpp"
#include "rp/daycount.hpp"
#include "rp/schedule.hpp"

using namespace rp;

TEST(Date, RoundTripAndWeekday) {
    const Date d(2026, 12, 9);
    EXPECT_EQ(d.iso(), "2026-12-09");
    EXPECT_EQ(Date::parse("2026-12-09"), d);
    EXPECT_EQ(d.weekday(), 3);  // Wednesday
    EXPECT_EQ(Date(1970, 1, 1).serial(), 0);
    EXPECT_EQ(Date(2000, 2, 29).addDays(1), Date(2000, 3, 1));
}

TEST(Date, InvalidDatesThrow) {
    EXPECT_THROW(Date(2025, 2, 29), std::invalid_argument);
    EXPECT_THROW(Date(2026, 13, 1), std::invalid_argument);
    EXPECT_THROW(Date::parse("not-a-date"), std::invalid_argument);
}

TEST(Date, AddMonthsClampsToMonthEnd) {
    EXPECT_EQ(Date(2026, 1, 31).addMonths(1), Date(2026, 2, 28));
    EXPECT_EQ(Date(2028, 1, 31).addMonths(1), Date(2028, 2, 29));
    EXPECT_EQ(Date(2026, 3, 31).addMonths(-1), Date(2026, 2, 28));
    EXPECT_EQ(Date(2026, 11, 15).addMonths(3), Date(2027, 2, 15));
    EXPECT_EQ(Date(2026, 2, 15).addMonths(-14), Date(2024, 12, 15));
    EXPECT_TRUE(Date(2024, 2, 29).isEndOfMonth());
}

TEST(DayCount, Act360AndAct365F) {
    const Date a(2026, 1, 15), b(2026, 7, 15);
    EXPECT_EQ(b - a, 181);
    EXPECT_DOUBLE_EQ(yearFraction(DayCount::Act360, a, b), 181.0 / 360.0);
    EXPECT_DOUBLE_EQ(yearFraction(DayCount::Act365F, a, b), 181.0 / 365.0);
    // Leap year: ACT/365F still divides by 365.
    EXPECT_DOUBLE_EQ(yearFraction(DayCount::Act365F, Date(2028, 1, 1), Date(2029, 1, 1)),
                     366.0 / 365.0);
}

TEST(DayCount, Thirty360BondBasisEdgeCases) {
    // D1 = 31 -> 30, then D2 = 31 -> 30.
    EXPECT_EQ(dayCount(DayCount::Thirty360, Date(2026, 1, 31), Date(2026, 3, 31)), 60);
    // D2 = 31 stays 31 when D1 < 30.
    EXPECT_EQ(dayCount(DayCount::Thirty360, Date(2026, 1, 15), Date(2026, 3, 31)), 76);
    // End of February is not adjusted under Bond Basis.
    EXPECT_EQ(dayCount(DayCount::Thirty360, Date(2026, 2, 28), Date(2026, 3, 31)), 33);
    EXPECT_DOUBLE_EQ(yearFraction(DayCount::Thirty360, Date(2026, 6, 15), Date(2027, 6, 15)), 1.0);
}

TEST(Calendar, TargetHolidays) {
    const Calendar t = Calendar::target();
    EXPECT_EQ(Calendar::easterSunday(2026), Date(2026, 4, 5));
    EXPECT_EQ(Calendar::easterSunday(2027), Date(2027, 3, 28));
    EXPECT_TRUE(t.isHoliday(Date(2026, 4, 3)));  // Good Friday
    EXPECT_TRUE(t.isHoliday(Date(2026, 4, 6)));  // Easter Monday
    EXPECT_TRUE(t.isHoliday(Date(2026, 5, 1)));  // Labour Day
    EXPECT_TRUE(t.isHoliday(Date(2026, 12, 25)));
    EXPECT_TRUE(t.isHoliday(Date(2026, 12, 26)));
    EXPECT_FALSE(t.isHoliday(Date(2026, 7, 14)));       // French holiday, not TARGET
    EXPECT_FALSE(t.isBusinessDay(Date(2026, 12, 12)));  // Saturday
    EXPECT_FALSE(Calendar::weekendsOnly().isHoliday(Date(2026, 12, 25)));
}

TEST(Calendar, ModifiedFollowingStaysInMonth) {
    const Calendar t = Calendar::target();
    // Saturday 31 Jan 2026 -> Following would give 2 Feb; Modified Following goes back to 30 Jan.
    EXPECT_EQ(t.adjust(Date(2026, 1, 31), BusinessDayConvention::Following), Date(2026, 2, 2));
    EXPECT_EQ(t.adjust(Date(2026, 1, 31), BusinessDayConvention::ModifiedFollowing),
              Date(2026, 1, 30));
    // Mid-month weekend rolls forward.
    EXPECT_EQ(t.adjust(Date(2026, 12, 12), BusinessDayConvention::ModifiedFollowing),
              Date(2026, 12, 14));
    // Fri 25 Dec 2026 (holiday) -> Monday 28 Dec.
    EXPECT_EQ(t.adjust(Date(2026, 12, 25), BusinessDayConvention::ModifiedFollowing),
              Date(2026, 12, 28));
    EXPECT_EQ(t.adjust(Date(2026, 5, 1), BusinessDayConvention::Preceding), Date(2026, 4, 30));
    EXPECT_EQ(t.adjust(Date(2026, 5, 1), BusinessDayConvention::Unadjusted), Date(2026, 5, 1));
}

TEST(Calendar, AdvanceBusinessDaysSkipsHolidays) {
    const Calendar t = Calendar::target();
    // Thu 24 Dec 2026 + 2 business days -> Tue 29 Dec (25 Fri holiday, weekend, 28 Mon).
    EXPECT_EQ(t.advanceBusinessDays(Date(2026, 12, 24), 2), Date(2026, 12, 29));
    EXPECT_EQ(t.advanceBusinessDays(Date(2026, 12, 29), -2), Date(2026, 12, 24));
}

TEST(Schedule, AnnualScheduleIsAdjusted) {
    const Calendar t = Calendar::target();
    const auto s = makeSchedule(Date(2026, 1, 30), Date(2029, 1, 30), 12, t,
                                BusinessDayConvention::ModifiedFollowing);
    ASSERT_EQ(s.size(), 4u);
    EXPECT_EQ(s[1], Date(2027, 1, 29));  // 30 Jan 2027 is a Saturday -> MF to Friday 29
    EXPECT_EQ(s[3], Date(2029, 1, 30));
}

TEST(Schedule, ShortFrontStubWhenTermIsBroken) {
    const auto s = makeSchedule(Date(2026, 3, 2), Date(2027, 1, 15), 6, Calendar::weekendsOnly(),
                                BusinessDayConvention::Unadjusted);
    ASSERT_EQ(s.size(), 3u);
    EXPECT_EQ(s[0], Date(2026, 3, 2));
    EXPECT_EQ(s[1], Date(2026, 7, 15));
    EXPECT_EQ(s[2], Date(2027, 1, 15));
}
