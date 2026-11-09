#ifndef STATUS_RULES_HPP
#define STATUS_RULES_HPP

#include "Parcel.hpp"

using namespace std;

// Check whether parcel processing has ended.
inline bool isTerminalStatus(ParcelStatus s) {
    return s == COLLECTED || s == RETURNED || s == CANCELLED || s == MISSING;
}

// Check whether this status allows detail changes.
inline bool isEditableStatus(ParcelStatus s) {
    return s == RECEIVED || s == PENDING || s == ON_HOLD;
}

// Check the allowed parcel status changes.
inline bool isTransitionAllowed(ParcelStatus from, ParcelStatus to) {
    switch (from) {
        case RECEIVED:
            return to == PENDING || to == CANCELLED || to == MISSING;

        case PENDING:
            return to == PROCESSING || to == ON_HOLD || to == CANCELLED || to == MISSING;

        case PROCESSING:
            return to == READY_FOR_COLLECTION || to == OUT_FOR_DELIVERY || to == RETURNED ||
                   to == ON_HOLD || to == CANCELLED || to == MISSING;

        case ON_HOLD:
            return to == PENDING || to == RETURNED || to == CANCELLED || to == MISSING;

        case READY_FOR_COLLECTION:
        case OUT_FOR_DELIVERY:
            return to == COLLECTED || to == RETURNED || to == MISSING;

        default:
            return false;
    }
}

#endif
