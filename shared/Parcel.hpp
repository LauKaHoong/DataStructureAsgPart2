#ifndef PARCEL_HPP
#define PARCEL_HPP

#include <iostream>
#include <string>

using namespace std;

enum ParcelStatus {
    RECEIVED = 0,
    PENDING,
    PROCESSING,
    READY_FOR_COLLECTION,
    OUT_FOR_DELIVERY,
    COLLECTED,
    RETURNED,
    MISSING,
    CANCELLED,
    ON_HOLD,
    PARCEL_STATUS_COUNT
};

enum ParcelType {
    STANDARD_PARCEL = 0,
    LARGE_PARCEL,
    FRAGILE_PARCEL,
    DOCUMENT,
    SPECIAL_HANDLING_PARCEL,
    PARCEL_TYPE_COUNT
};

struct Parcel {
    string parcelId;
    string recipientId;
    string recipientName;
    string deliveryCompany;
    ParcelType parcelType = STANDARD_PARCEL;
    string arrivalDateTime;
    ParcelStatus status = RECEIVED;
    bool deliveryRequested = false;
};

// Get the display name for a parcel status.
inline string statusToString(ParcelStatus s) {
    switch (s) {
        case RECEIVED:
            return "Received";
        case PENDING:
            return "Pending";
        case PROCESSING:
            return "Processing";
        case READY_FOR_COLLECTION:
            return "Ready for Collection";
        case OUT_FOR_DELIVERY:
            return "Out for Delivery";
        case COLLECTED:
            return "Collected";
        case RETURNED:
            return "Returned";
        case MISSING:
            return "Missing";
        case CANCELLED:
            return "Cancelled";
        case ON_HOLD:
            return "On Hold";
        default:
            return "Unknown";
    }
}

// Get the display name for a parcel type.
inline string typeToString(ParcelType t) {
    switch (t) {
        case STANDARD_PARCEL:
            return "Standard Parcel";
        case LARGE_PARCEL:
            return "Large Parcel";
        case FRAGILE_PARCEL:
            return "Fragile Parcel";
        case DOCUMENT:
            return "Document";
        case SPECIAL_HANDLING_PARCEL:
            return "Special-Handling Parcel";
        default:
            return "Unknown";
    }
}

// Display one parcel's details.
inline void printParcel(const Parcel& p) {
    cout << "----------------------------------------\n"
         << "Parcel ID        : " << p.parcelId << "\n"
         << "Recipient ID     : " << p.recipientId << "\n"
         << "Recipient Name   : " << p.recipientName << "\n"
         << "Delivery Company : " << p.deliveryCompany << "\n"
         << "Parcel Type      : " << typeToString(p.parcelType) << "\n"
         << "Arrival          : " << p.arrivalDateTime << "\n"
         << "Delivery Request : " << (p.deliveryRequested ? "Yes" : "No") << "\n"
         << "Status           : " << statusToString(p.status) << "\n"
         << "----------------------------------------\n";
}

#endif
