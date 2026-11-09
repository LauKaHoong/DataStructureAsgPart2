#ifndef PARCEL_ROUTE_HPP
#define PARCEL_ROUTE_HPP

#include <string>

using namespace std;

enum ParcelRoute {
    ROUTE_COLLECTION = 0,
    ROUTE_DELIVERY,
    ROUTE_SPECIAL_HANDLING,
    ROUTE_RETURN,
    ROUTE_HOLD,
    PARCEL_ROUTE_COUNT
};

// Get the display name for a route.
inline string routeToString(ParcelRoute r) {
    switch (r) {
        case ROUTE_COLLECTION:
            return "Collection";
        case ROUTE_DELIVERY:
            return "Delivery";
        case ROUTE_SPECIAL_HANDLING:
            return "Special Handling";
        case ROUTE_RETURN:
            return "Return to Sender";
        case ROUTE_HOLD:
            return "Hold";
        default:
            return "Unknown";
    }
}

#endif
