#ifndef DATE_TIME_UTIL_HPP
#define DATE_TIME_UTIL_HPP

#include <cstdio>
#include <ctime>
#include <string>
#include "Validator.hpp"

using namespace std;

// Get the current local date and time.
inline string currentDateTime() {
    time_t now = time(nullptr);
    tm* local = localtime(&now);
    if (local == nullptr)
        return "2000-01-01 00:00:00";
    char buffer[20];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", local);
    return buffer;
}

// Count days from the start of 2000.
inline long dayNumber(int year, int month, int day) {
    long days = 0;
    for (int y = 2000; y < year; y++)
        days += isLeapYear(y) ? 366 : 365;
    for (int m = 1; m < month; m++)
        days += daysInMonth(year, m);
    return days + day;
}

// Move a date forwards or backwards.
inline string shiftDays(const string& dateTime, int days) {
    if (!isValidDateTime(dateTime))
        return dateTime;

    int year = stoi(dateTime.substr(0, 4));
    int month = stoi(dateTime.substr(5, 2));
    int day = stoi(dateTime.substr(8, 2));

    while (days > 0) {
        day++;
        if (day > daysInMonth(year, month)) {
            day = 1;
            month++;
            if (month > 12) {
                month = 1;
                year++;
            }
        }
        days--;
    }
    while (days < 0) {
        day--;
        if (day < 1) {
            month--;
            if (month < 1) {
                month = 12;
                year--;
            }
            day = daysInMonth(year, month);
        }
        days++;
    }

    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
    return string(buffer) + dateTime.substr(10);
}

// Find the number of days between two dates.
inline long daysBetween(const string& earlier, const string& later) {
    if (!isValidDateTime(earlier) || !isValidDateTime(later))
        return 0;

    auto dayOf = [](const string& s) {
        int year = stoi(s.substr(0, 4));
        int month = stoi(s.substr(5, 2));
        int day = stoi(s.substr(8, 2));
        return dayNumber(year, month, day);
    };
    return dayOf(later) - dayOf(earlier);
}

#endif
