// Resource.hpp
// Task 3 - The record kept for each collection counter, desk or delivery person.

#ifndef RESOURCE_HPP
#define RESOURCE_HPP

#include <string>
#include "ParcelRoute.hpp"

enum ResourceType {
    COLLECTION_COUNTER = 0,
    DELIVERY_DESK,
    SPECIAL_HANDLING_COUNTER,
    DELIVERY_PERSONNEL,
    RESOURCE_TYPE_COUNT
};

enum ResourceStatus {
    RES_AVAILABLE = 0,
    RES_OCCUPIED,
    RES_UNAVAILABLE,
    RES_MAINTENANCE,
    RESOURCE_STATUS_COUNT
};

// One piece of work: a Task 2 service request, its parcel and the route it belongs to.
struct Assignment {
    std::string requestId;
    std::string parcelId;
    ParcelRoute route = ROUTE_COLLECTION;

    bool operator==(const Assignment& other) const { return requestId == other.requestId; }
};

struct Resource {
    std::string    resourceId;
    ResourceType   type         = COLLECTION_COUNTER;
    std::string    location;
    ResourceStatus status       = RES_AVAILABLE;
    Assignment     current;                  // empty unless the status is RES_OCCUPIED
    int            transactions = 0;         // completed jobs only
};

inline std::string resourceTypeToString(ResourceType t) {
    switch (t) {
        case COLLECTION_COUNTER:       return "Collection Counter";
        case DELIVERY_DESK:            return "Delivery Desk";
        case SPECIAL_HANDLING_COUNTER: return "Special-Handling Counter";
        case DELIVERY_PERSONNEL:       return "Delivery Personnel";
        default:                       return "Unknown";
    }
}

inline std::string resourceStatusToString(ResourceStatus s) {
    switch (s) {
        case RES_AVAILABLE:   return "Available";
        case RES_OCCUPIED:    return "Occupied";
        case RES_UNAVAILABLE: return "Unavailable";
        case RES_MAINTENANCE: return "Maintenance";
        default:              return "Unknown";
    }
}

#endif
