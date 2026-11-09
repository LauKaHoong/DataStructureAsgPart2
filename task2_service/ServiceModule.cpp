#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include "../task1_intake/DateTimeUtil.hpp"
#include <iostream>
#include <limits>
#include <iomanip>
#include <sstream>

using namespace std;

// Load requests and connect the parcel checks.
ServiceModule::ServiceModule(IntakeModule& source) : intake(source) {
    loadRequests();
    rebuildQueue();
    intake.setServiceGuards([this](const string& id) { return hasActiveRequest(id); },
                            [this](const string& id) { return hasRequest(id); });
}

// Disconnect the parcel checks.
ServiceModule::~ServiceModule() {
    intake.setServiceGuards({}, {});
}

// Check whether a parcel already has active work.
bool ServiceModule::hasActiveRequest(const string& parcelId) const {
    bool found = false;
    records.forEach([&](const ServiceRequest& request) {
        if (request.parcelId == parcelId && isActiveRequest(request))
            found = true;
    });
    return found;
}

// Check whether a parcel has service history.
bool ServiceModule::hasRequest(const string& parcelId) const {
    bool found = false;
    records.forEach([&](const ServiceRequest& request) {
        if (request.parcelId == parcelId)
            found = true;
    });
    return found;
}

// Restore pending requests in priority order.
void ServiceModule::rebuildQueue() {
    pending.clear();
    records.forEach([&](const ServiceRequest& request) {
        if (request.status == RequestStatus::PENDING)
            pending.insert(request);
    });
}

// Read a request timestamp or use the current time.
bool ServiceModule::timestamp(const string& input, string& out, string& message) {
    out = input.empty() ? currentDateTime() : input;
    if (!isValidDateTime(out)) {
        message = "Invalid date/time.";
        return false;
    }
    if (out.size() == 16)
        out += ":00";
    return true;
}

// Check a cancellation or outcome reason.
bool ServiceModule::reasonValid(const string& reason) {
    return !isBlank(reason) && reason.size() <= 240 &&
           reason.find_first_of("|\r\n") == string::npos;
}

// Get the route used by a service.
ParcelRoute ServiceModule::serviceRoute(ServiceType type) {
    switch (type) {
        case ServiceType::RECIPIENT_COLLECTION:
            return ROUTE_COLLECTION;
        case ServiceType::CAMPUS_DELIVERY:
        case ServiceType::RE_DELIVERY:
            return ROUTE_DELIVERY;
        case ServiceType::SPECIAL_HANDLING:
            return ROUTE_SPECIAL_HANDLING;
        case ServiceType::RETURN_TO_SENDER:
            return ROUTE_RETURN;
    }
    return PARCEL_ROUTE_COUNT;
}

// Check whether a parcel matches the requested service.
bool ServiceModule::eligible(const ServiceRequest& request, const Parcel& parcel) const {
    if (request.recipientId != parcel.recipientId || request.recipientName != parcel.recipientName)
        return false;
    switch (request.serviceType) {
        case ServiceType::RECIPIENT_COLLECTION:
            return parcel.status == READY_FOR_COLLECTION;
        case ServiceType::CAMPUS_DELIVERY:
        case ServiceType::RE_DELIVERY:
            if (request.status == RequestStatus::PROCESSING)
                return parcel.status == OUT_FOR_DELIVERY;
            return parcel.status == PROCESSING || parcel.status == OUT_FOR_DELIVERY;
        case ServiceType::SPECIAL_HANDLING:
        case ServiceType::RETURN_TO_SENDER:
            return parcel.status == PROCESSING;
    }
    return false;
}

// Build and validate a new service request.
bool ServiceModule::newRequest(const Parcel& parcel, ServiceType type, ServiceRequest& request,
                               string& message, const string& now) const {
    if (hasActiveRequest(parcel.parcelId)) {
        message = "Parcel already has an active request.";
        return false;
    }
    unsigned long long maxSequence = 0;
    records.forEach([&](const ServiceRequest& old) {
        if (old.creationSequence > maxSequence)
            maxSequence = old.creationSequence;
    });
    if (maxSequence == numeric_limits<unsigned long long>::max()) {
        message = "Request sequence exhausted.";
        return false;
    }
    request.creationSequence = maxSequence + 1;
    ostringstream id;
    id << "REQ-" << setw(4) << setfill('0') << request.creationSequence;
    request.requestId = id.str();
    request.parcelId = parcel.parcelId;
    request.recipientId = parcel.recipientId;
    request.recipientName = parcel.recipientName;
    request.serviceType = type;
    request.priority = servicePriority(type);
    if (!timestamp(now, request.requestDateTime, message))
        return false;
    string arrived = parcel.arrivalDateTime;
    if (arrived.size() == 16)
        arrived += ":00";
    if (request.requestDateTime < arrived) {
        message = "Request cannot predate parcel arrival.";
        return false;
    }
    bool predatesHistory = false;
    records.forEach([&](const ServiceRequest& old) {
        if (old.parcelId == parcel.parcelId && request.requestDateTime < old.closedDateTime)
            predatesHistory = true;
    });
    if (predatesHistory) {
        message = "Request cannot predate this parcel's previous service closure.";
        return false;
    }
    if (!eligible(request, parcel)) {
        message = "Parcel status or recipient does not match this service.";
        return false;
    }
    return true;
}

// Run this module's menu.
void ServiceModule::runMenu() {
    string choice;
    while (true) {
        cout << "\n============================================================\n"
             << "       PARCEL SERVICE AND COLLECTION MANAGEMENT\n"
             << "============================================================\n\n"
             << "  1. Create a Service Request\n"
             << "  2. View and Search Service Requests\n"
             << "  3. Process Service Requests\n"
             << "  4. Cancel a Service Request\n"
             << "  5. Failed Delivery and Re-delivery\n\n"
             << "  0. Back to Main Menu\n\n"
             << "------------------------------------------------------------\n"
             << "Enter choice: ";
        if (!getline(cin, choice) || trim(choice) == "0")
            return;
        choice = trim(choice);
        if (choice == "1")
            createMenu();
        else if (choice == "2")
            viewMenu();
        else if (choice == "3")
            processMenu();
        else if (choice == "4")
            cancelMenu();
        else if (choice == "5")
            redeliveryMenu();
        else
            cout << "\nInvalid choice. Please select 0 to 5.\n";
    }
}
