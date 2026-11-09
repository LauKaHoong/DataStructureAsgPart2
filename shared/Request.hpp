#ifndef REQUEST_HPP
#define REQUEST_HPP

#include <string>

using namespace std;

enum class ServiceType {
    RECIPIENT_COLLECTION,
    CAMPUS_DELIVERY,
    SPECIAL_HANDLING,
    RETURN_TO_SENDER,
    RE_DELIVERY
};
enum class RequestStatus { PENDING, PROCESSING, COMPLETED, CANCELLED, RETURNED };

struct ServiceRequest {
    string requestId;
    string parcelId;
    string recipientId;
    string recipientName;
    ServiceType serviceType = ServiceType::RECIPIENT_COLLECTION;
    int priority = 4;
    string requestDateTime;
    unsigned long long creationSequence = 0;
    RequestStatus status = RequestStatus::PENDING;
    string startedDateTime;
    string closedDateTime;
    string outcomeReason;
};

// Get the saved name for a service type.
inline const char* serviceTypeKey(ServiceType type) {
    switch (type) {
        case ServiceType::RECIPIENT_COLLECTION:
            return "RECIPIENT_COLLECTION";
        case ServiceType::CAMPUS_DELIVERY:
            return "CAMPUS_DELIVERY";
        case ServiceType::SPECIAL_HANDLING:
            return "SPECIAL_HANDLING";
        case ServiceType::RETURN_TO_SENDER:
            return "RETURN_TO_SENDER";
        case ServiceType::RE_DELIVERY:
            return "RE_DELIVERY";
    }
    return "INVALID";
}

// Get the saved name for a request status.
inline const char* requestStatusKey(RequestStatus status) {
    switch (status) {
        case RequestStatus::PENDING:
            return "PENDING";
        case RequestStatus::PROCESSING:
            return "PROCESSING";
        case RequestStatus::COMPLETED:
            return "COMPLETED";
        case RequestStatus::CANCELLED:
            return "CANCELLED";
        case RequestStatus::RETURNED:
            return "RETURNED";
    }
    return "INVALID";
}

// Get the processing priority for a service.
inline int servicePriority(ServiceType type) {
    switch (type) {
        case ServiceType::SPECIAL_HANDLING:
            return 1;
        case ServiceType::RETURN_TO_SENDER:
            return 2;
        case ServiceType::CAMPUS_DELIVERY:
        case ServiceType::RE_DELIVERY:
            return 3;
        case ServiceType::RECIPIENT_COLLECTION:
            return 4;
    }
    return 0;
}

// Check whether a request is still open.
inline bool isActiveRequest(const ServiceRequest& request) {
    return request.status == RequestStatus::PENDING || request.status == RequestStatus::PROCESSING;
}

// Compare requests by priority, time and sequence.
inline bool requestBefore(const ServiceRequest& a, const ServiceRequest& b) {
    if (a.priority != b.priority)
        return a.priority < b.priority;
    if (a.requestDateTime != b.requestDateTime)
        return a.requestDateTime < b.requestDateTime;
    return a.creationSequence < b.creationSequence;
}

#endif
