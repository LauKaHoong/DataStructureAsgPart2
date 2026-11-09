#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include <iostream>

using namespace std;

// Start the next request after staff confirmation.
bool ServiceModule::startNext(bool staffConfirmed, string& message, const string& now) {
    const ServiceRequest* next = peekNext();
    if (!next) {
        message = "No pending service requests.";
        return false;
    }
    const Parcel* parcel = intake.findParcel(next->parcelId);
    if (!parcel || !eligible(*next, *parcel)) {
        message = "Parcel is missing or no longer eligible; request was not started.";
        return false;
    }
    ServiceRequest changed = *next;
    if (!timestamp(now, changed.startedDateTime, message))
        return false;
    if (changed.startedDateTime < changed.requestDateTime) {
        message = "Start time cannot precede request time.";
        return false;
    }
    if (!staffConfirmed) {
        message = "Processing not confirmed; request remains Pending.";
        return false;
    }
    changed.status = RequestStatus::PROCESSING;
    ParcelStatus target = parcel->status;
    if (changed.serviceType == ServiceType::CAMPUS_DELIVERY ||
        changed.serviceType == ServiceType::RE_DELIVERY)
        target = OUT_FOR_DELIVERY;
    if (!commit(changed, false, target, PARCEL_ROUTE_COUNT, PARCEL_ROUTE_COUNT, message)) {
        message += " Request remains Pending.";
        return false;
    }
    return true;
}

// Complete a service and update its parcel.
bool ServiceModule::completeRequest(const string& id, const string& recipientId, string& message,
                                    const string& now) {
    const ServiceRequest* request = findRequest(id);
    if (!request) {
        message = "Request not found.";
        return false;
    }
    if (request->status != RequestStatus::PROCESSING) {
        message = "Only a Processing request can be completed.";
        return false;
    }
    const Parcel* parcel = intake.findParcel(request->parcelId);
    if (!parcel || !eligible(*request, *parcel)) {
        message = "Parcel state or recipient information no longer matches the request.";
        return false;
    }
    const bool handover = request->serviceType == ServiceType::RECIPIENT_COLLECTION ||
                          request->serviceType == ServiceType::CAMPUS_DELIVERY ||
                          request->serviceType == ServiceType::RE_DELIVERY;
    if (handover && recipientId != parcel->recipientId) {
        message = "Recipient ID does not match; handover refused.";
        return false;
    }
    ServiceRequest changed = *request;
    if (!timestamp(now, changed.closedDateTime, message))
        return false;
    changed.status = RequestStatus::COMPLETED;
    ParcelStatus target = parcel->status;
    ParcelRoute put = PARCEL_ROUTE_COUNT;
    if (handover) {
        target = COLLECTED;
        changed.outcomeReason = request->serviceType == ServiceType::RECIPIENT_COLLECTION
                                    ? "Recipient collection verified"
                                    : "Campus delivery handover verified (parcel status Collected)";
    } else if (request->serviceType == ServiceType::RETURN_TO_SENDER) {
        target = RETURNED;
        changed.status = RequestStatus::RETURNED;
        changed.outcomeReason = "Return to sender dispatched";
    } else {
        const bool delivery = parcel->deliveryRequested || parcel->parcelType == LARGE_PARCEL;
        target = delivery ? PROCESSING : READY_FOR_COLLECTION;
        put = delivery ? ROUTE_DELIVERY : ROUTE_COLLECTION;
        changed.outcomeReason = delivery ? "Special handling completed; queued for delivery"
                                         : "Special handling completed; queued for collection";
    }
    return commit(changed, false, target, PARCEL_ROUTE_COUNT, put, message);
}

// Show processing options.
void ServiceModule::processMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  PROCESS SERVICE REQUESTS\n"
         << "------------------------------------------------------------\n\n"
         << "  1. Preview Next Request\n"
         << "  2. Start Next Request\n"
         << "  3. Complete a Processing Request\n"
         << "  4. View All Pending Requests\n\n"
         << "  0. Back\n\n"
         << "Selection order: priority, request time, then sequence.\n\n"
         << "Enter choice: ";
    string choice, message;
    if (!getline(cin, choice))
        return;
    choice = trim(choice);
    if (choice == "1") {
        const ServiceRequest* request = peekNext();
        if (request)
            displayRequest(*request);
        else
            cout << "\nNo pending requests.\n";
    } else if (choice == "2") {
        const ServiceRequest* request = peekNext();
        if (!request) {
            cout << "\nNo pending requests.\n";
            return;
        }
        displayRequest(*request);
        cout << "Confirm start processing this request (y/n): ";
        string confirm;
        if (!getline(cin, confirm))
            return;
        startNext(trim(confirm) == "y" || trim(confirm) == "Y", message);
        cout << '\n' << message << '\n';
    } else if (choice == "3") {
        string id, recipient, confirm;
        cout << "\nRequest ID: ";
        if (!getline(cin, id))
            return;
        const ServiceRequest* request = findRequest(trim(id));
        if (!request) {
            cout << "\nRequest not found.\n";
            return;
        }
        displayRequest(*request);
        if (request->serviceType == ServiceType::RECIPIENT_COLLECTION ||
            request->serviceType == ServiceType::CAMPUS_DELIVERY ||
            request->serviceType == ServiceType::RE_DELIVERY) {
            cout << "Recipient ID presented at handover: ";
            if (!getline(cin, recipient))
                return;
        }
        cout << "\nConfirm service actually finished (y/n): ";
        if (!getline(cin, confirm) || (trim(confirm) != "y" && trim(confirm) != "Y"))
            return;
        completeRequest(trim(id), trim(recipient), message);
        cout << '\n' << message << '\n';
    } else if (choice == "4") {
        displayPending();
    } else if (choice != "0")
        cout << "\nInvalid choice. Please select 0 to 4.\n";
}
