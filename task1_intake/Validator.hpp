#ifndef VALIDATOR_HPP
#define VALIDATOR_HPP

#include <cctype>
#include <cstddef>
#include <string>
#include "Parcel.hpp"

using namespace std;

// Remove leading and trailing whitespace.
inline string trim(const string& s) {
    size_t begin = 0, end = s.size();
    while (begin < end && isspace(static_cast<unsigned char>(s[begin])))
        begin++;
    while (end > begin && isspace(static_cast<unsigned char>(s[end - 1])))
        end--;
    return s.substr(begin, end - begin);
}

// Check for empty or whitespace-only text.
inline bool isBlank(const string& s) {
    return trim(s).empty();
}

// Check for a capital letter.
inline bool isUpperLetter(char c) {
    return c >= 'A' && c <= 'Z';
}

// Check for a letter.
inline bool isLetter(char c) {
    return isalpha(static_cast<unsigned char>(c)) != 0;
}

// Check for a digit.
inline bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

// Check the parcel ID format.
inline bool isValidParcelId(const string& id) {
    if (id.size() < 6 || id.size() > 15)
        return false;

    for (size_t i = 0; i < id.size(); i++) {
        char c = id[i];
        bool allowed = isUpperLetter(c) || isDigit(c) || c == '-';
        if (!allowed)
            return false;
    }
    if (id.front() == '-' || id.back() == '-')
        return false;
    return true;
}

// Check the recipient ID format.
inline bool isValidRecipientId(const string& id) {
    if (id.size() != 8)
        return false;
    if (!isUpperLetter(id[0]) || !isUpperLetter(id[1]))
        return false;
    for (size_t i = 2; i < 8; i++)
        if (!isDigit(id[i]))
            return false;
    return true;
}

// Check the recipient name.
inline bool isValidName(const string& name) {
    if (name.size() < 2 || name.size() > 60)
        return false;
    if (!isLetter(name.front()))
        return false;
    if (name.back() == ' ')
        return false;

    for (size_t i = 0; i < name.size(); i++) {
        char c = name[i];
        bool allowed = isLetter(c) || c == ' ' || c == '\'' || c == '-' || c == '.' || c == '/';
        if (!allowed)
            return false;
    }
    return true;
}

// Check the delivery company name.
inline bool isValidCompany(const string& company) {
    if (company.size() < 2 || company.size() > 40)
        return false;
    if (!isLetter(company.front()) && !isDigit(company.front()))
        return false;
    if (company.back() == ' ')
        return false;

    for (size_t i = 0; i < company.size(); i++) {
        char c = company[i];
        bool allowed = isLetter(c) || isDigit(c) || c == ' ' || c == '&' || c == '.' || c == '-';
        if (!allowed)
            return false;
    }
    return true;
}

// Check a parcel type menu choice.
inline bool isValidTypeChoice(int choice) {
    return choice >= 1 && choice <= PARCEL_TYPE_COUNT;
}

// Check whether the parcel type is supported.
inline bool isValidParcelType(ParcelType t) {
    int v = static_cast<int>(t);
    return v >= 0 && v < PARCEL_TYPE_COUNT;
}

// Check whether a year has a leap day.
inline bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

// Get the number of days in a month.
inline int daysInMonth(int year, int month) {
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month == 2 && isLeapYear(year))
        return 29;
    return days[month - 1];
}

// Check the date format and calendar values.
inline bool isValidDateTime(const string& s) {
    if (s.size() != 16 && s.size() != 19)
        return false;
    if (s.size() == 19 && (s[16] != ':' || !isDigit(s[17]) || !isDigit(s[18]) ||
                           (s[17] - '0') * 10 + s[18] - '0' > 59))
        return false;

    for (size_t i = 0; i < 16; i++) {
        if (i == 4 || i == 7) {
            if (s[i] != '-')
                return false;
        } else if (i == 10) {
            if (s[i] != ' ')
                return false;
        } else if (i == 13) {
            if (s[i] != ':')
                return false;
        } else {
            if (!isDigit(s[i]))
                return false;
        }
    }

    int year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
    int month = (s[5] - '0') * 10 + (s[6] - '0');
    int day = (s[8] - '0') * 10 + (s[9] - '0');
    int hour = (s[11] - '0') * 10 + (s[12] - '0');
    int minute = (s[14] - '0') * 10 + (s[15] - '0');

    if (year < 2000 || year > 2099)
        return false;
    if (month < 1 || month > 12)
        return false;
    if (day < 1 || day > daysInMonth(year, month))
        return false;
    if (hour > 23 || minute > 59)
        return false;
    return true;
}

// Check the required parcel fields.
inline bool validateParcel(const Parcel& p, string& error) {
    error.clear();

    if (isBlank(p.parcelId)) {
        error = "Parcel ID is required.";
        return false;
    }
    if (!isValidParcelId(p.parcelId)) {
        error =
            "Parcel ID must be 6-15 characters: capital letters, digits and hyphens (example: PKG-1001).";
        return false;
    }

    if (isBlank(p.recipientId)) {
        error = "Recipient ID is required.";
        return false;
    }
    if (!isValidRecipientId(p.recipientId)) {
        error = "Recipient ID must be 2 capital letters followed by 6 digits (example: TP077828).";
        return false;
    }

    if (isBlank(p.recipientName)) {
        error = "Recipient name is required.";
        return false;
    }
    if (!isValidName(p.recipientName)) {
        error =
            "Recipient name must be 2-60 characters, letters only (spaces and ' - . / allowed).";
        return false;
    }

    if (isBlank(p.deliveryCompany)) {
        error = "Delivery company is required.";
        return false;
    }
    if (!isValidCompany(p.deliveryCompany)) {
        error = "Delivery company must be 2-40 characters: letters, digits, spaces and & . - only.";
        return false;
    }

    if (!isValidParcelType(p.parcelType)) {
        error = "Parcel type is not valid.";
        return false;
    }

    if (isBlank(p.arrivalDateTime)) {
        error = "Arrival date and time is required.";
        return false;
    }
    if (!isValidDateTime(p.arrivalDateTime)) {
        error =
            "Arrival date and time must be a real date in the format YYYY-MM-DD HH:MM (example: 2026-11-05 09:30).";
        return false;
    }

    return true;
}

#endif
