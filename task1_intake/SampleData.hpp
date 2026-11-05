#ifndef SAMPLE_DATA_HPP
#define SAMPLE_DATA_HPP

#include <cstdio>
#include <string>
#include "DateTimeUtil.hpp"
#include "IntakeModule.hpp"
#include "Parcel.hpp"

// Which delivery company sample parcel number i uses (0 to 7).
inline int sampleCompanyIndex(int i) {
    return (i * 3 + i / 8) % 8;
}

// The Parcel ID of sample parcel number i, e.g. "JNT-1104729".
inline std::string sampleParcelId(int i) {
    static const char* companyCodes[8] = {
        "JNT", "DHL", "POS", "NJV", "CLK", "FLS", "SPX", "GDX"
    };
    char id[24];
    std::snprintf(id, sizeof(id), "%s-%07d", companyCodes[sampleCompanyIndex(i)],
                  1000000 + (i * 7919 + 104729) % 9000000);
    return id;
}

// Registers 'count' sample parcels. Returns how many were actually registered
// (0 if they were already loaded, because their Parcel IDs would be duplicates).
inline int loadSampleData(IntakeModule& module, int count = 40) {
    static const char* names[10] = {
        "Lau Ka Hoong", "Nur Aisyah binti Ahmad", "Tan Wei-Ming", "Ravi a/l Kumar",
        "Siti Nurhaliza binti Razak", "Lim Jia Hui", "Muhammad Haziq", "Chong Mei Ling",
        "Arjun a/l Rajan", "Fatimah binti Yusof"
    };
    static const char* companyNames[8] = {
        "J&T Express", "DHL", "Pos Laju", "Ninja Van",
        "City-Link Express", "Flash Express", "Shopee Xpress", "GDex"
    };
    static const int oldParcelDays[3] = {12, 10, 9};

    const std::string now = currentDateTime();
    int registered = 0;

    for (int i = 0; i < count; i++) {
        Parcel p;

        p.parcelId        = sampleParcelId(i);
        p.deliveryCompany = companyNames[sampleCompanyIndex(i)];

        // Every sixth recipient is a staff member, the rest are students
        char recipient[16];
        std::snprintf(recipient, sizeof(recipient), "%s%06d",
                      (i % 6 == 5) ? "SF" : "TP", 10000 + (i * 3571) % 80000);
        p.recipientId   = recipient;
        p.recipientName = names[i % 10];

        switch (i % 8) {
            case 3:  p.parcelType = DOCUMENT;                break;
            case 4:  p.parcelType = LARGE_PARCEL;            break;
            case 5:  p.parcelType = FRAGILE_PARCEL;          break;
            case 7:  p.parcelType = SPECIAL_HANDLING_PARCEL; break;
            default: p.parcelType = STANDARD_PARCEL;         break;
        }
        p.deliveryRequested = (i % 5 == 2);

        // Oldest first, so the pending queue is in arrival order
        int daysAgo = (i < 3) ? oldParcelDays[i] : ((i < 39) ? (39 - i) / 8 : 0);
        std::string day = shiftDays(now, -daysAgo);
        char arrival[8];
        std::snprintf(arrival, sizeof(arrival), " %02d:%02d", 8 + (i % 10), (i * 13) % 60);
        p.arrivalDateTime = day.substr(0, 10) + arrival;

        std::string message;
        if (module.registerParcel(p, message) == IntakeModule::REGISTER_OK) registered++;
    }
    return registered;
}

#endif