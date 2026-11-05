#ifndef DATE_TIME_UTIL_HPP
#define DATE_TIME_UTIL_HPP

#include <cstdio>
#include <ctime>
#include <string>
#include "Validator.hpp"

inline std::string currentDateTime() {
    std::time_t now = std::time(nullptr);
    std::tm* local = std::localtime(&now);
    if (local == nullptr) return "2000-01-01 00:00";
    char buffer[20];
    std::strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M", local);
    return buffer;
}

inline long dayNumber(int year, int month, int day) {
    long days = 0;
    for (int y = 2000; y < year; y++)
        days += isLeapYear(y) ? 366 : 365;
    for (int m = 1; m < month; m++)
        days += daysInMonth(year, m);
    return days + day;
}

inline std::string shiftDays(const std::string& dateTime, int days) {
    if (!isValidDateTime(dateTime)) return dateTime;

    int year  = std::stoi(dateTime.substr(0, 4));
    int month = std::stoi(dateTime.substr(5, 2));
    int day   = std::stoi(dateTime.substr(8, 2));

    while (days > 0) {                                  
        day++;
        if (day > daysInMonth(year, month)) {
            day = 1;
            month++;
            if (month > 12) { month = 1; year++; }
        }
        days--;
    }
    while (days < 0) {                                  
        day--;
        if (day < 1) {
            month--;
            if (month < 1) { month = 12; year--; }
            day = daysInMonth(year, month);
        }
        days++;
    }

    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d", year, month, day);
    return std::string(buffer) + dateTime.substr(10);   // keep " HH:MM"
}

inline long daysBetween(const std::string& earlier, const std::string& later) {
    if (!isValidDateTime(earlier) || !isValidDateTime(later)) return 0;

    auto dayOf = [](const std::string& s) {
        int year  = std::stoi(s.substr(0, 4));
        int month = std::stoi(s.substr(5, 2));
        int day   = std::stoi(s.substr(8, 2));
        return dayNumber(year, month, day);
    };
    return dayOf(later) - dayOf(earlier);
}

#endif