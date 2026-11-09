#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include <iostream>

using namespace std;

// Close a failed delivery with its reason.
bool ServiceModule::recordFailedDelivery(const string& id, const string& reason, string& message,
                                         const string& now) {
    const ServiceRequest* request = findRequest(id);
    if (!request || request->status != RequestStatus::PROCESSING ||
        (request->serviceType != ServiceType::CAMPUS_DELIVERY &&
         request->serviceType != ServiceType::RE_DELIVERY)) {
        message = "Only a Processing delivery request can record a failed attempt.";
        return false;
    }
    if (!reasonValid(reason) || reason.size() > 220) {
        message = "A valid failure reason of up to 220 characters is required.";
        return false;
    }
    return cancelRequest(id, "Delivery failed: " + reason, message, now);
}

// Create a retry after a failed delivery.
bool ServiceModule::createRedelivery(const string& parcelId, string& message, const string& now) {
    const Parcel* parcel = intake.findParcel(parcelId);
    if (!parcel) {
        message = "Parcel not found.";
        return false;
    }
    const ServiceRequest* last = nullptr;
    records.forEach([&](const ServiceRequest& request) {
        if (request.parcelId == parcelId &&
            (!last || request.creationSequence > last->creationSequence))
            last = &request;
    });
    // shortcut: the fixed TXT schema records failure in the reason; use a separate outcome field if more failure types are added.
    if (!last || last->status != RequestStatus::CANCELLED || last->startedDateTime.empty() ||
        parcel->status != OUT_FOR_DELIVERY || last->outcomeReason.find("Delivery failed: ") != 0 ||
        (last->serviceType != ServiceType::CAMPUS_DELIVERY &&
         last->serviceType != ServiceType::RE_DELIVERY)) {
        message = "Re-delivery requires the latest request to be a failed delivery attempt.";
        return false;
    }
    string front;
    if (!intake.peekLane(ROUTE_DELIVERY, front) || front != parcelId) {
        message = "Parcel must be next in the delivery route (FIFO).";
        return false;
    }
    ServiceRequest changed;
    if (!newRequest(*parcel, ServiceType::RE_DELIVERY, changed, message, now))
        return false;
    if (changed.requestDateTime < last->closedDateTime) {
        message = "Re-delivery cannot predate the failed attempt.";
        return false;
    }
    return commit(changed, true, parcel->status, ROUTE_DELIVERY, PARCEL_ROUTE_COUNT, message);
}

// Show failed-delivery and retry options.
void ServiceModule::redeliveryMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  FAILED DELIVERY AND RE-DELIVERY\n"
         << "------------------------------------------------------------\n\n"
         << "  1. Record Failed Delivery\n"
         << "  2. Create Re-delivery Request\n\n"
         << "  0. Back\n\nEnter choice: ";
    string choice, id, reason, message;
    if (!getline(cin, choice))
        return;
    choice = trim(choice);
    if (choice == "1") {
        cout << "\nRequest ID: ";
        if (!getline(cin, id))
            return;
        cout << "\nFailure reason: ";
        if (!getline(cin, reason))
            return;
        recordFailedDelivery(trim(id), trim(reason), message);
    } else if (choice == "2") {
        cout << "\nParcel ID: ";
        if (!getline(cin, id))
            return;
        createRedelivery(trim(id), message);
    } else {
        if (choice != "0")
            cout << "\nInvalid choice. Please select 0 to 2.\n";
        return;
    }
    cout << '\n' << message << '\n';
}
