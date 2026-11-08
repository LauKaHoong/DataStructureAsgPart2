#include "ServiceModule.hpp"

using namespace std;
#include "../task1_intake/Validator.hpp"
#include "../task1_intake/DateTimeUtil.hpp"
#include <iostream>
#include <limits>
#include <iomanip>
#include <sstream>

ServiceModule::ServiceModule(IntakeModule& source) : intake(source) {
    loadRequests();
    rebuildQueue();
    intake.setServiceGuards([this](const string& id) { return hasActiveRequest(id); },
                            [this](const string& id) { return hasRequest(id); });
}
ServiceModule::~ServiceModule() { intake.setServiceGuards({}, {}); }

bool ServiceModule::hasActiveRequest(const string& parcelId) const {
    bool found = false;
    records.forEach([&](const ServiceRequest& r) { if (r.parcelId == parcelId && isActiveRequest(r)) found = true; });
    return found;
}
bool ServiceModule::hasRequest(const string& parcelId) const {
    bool found = false;
    records.forEach([&](const ServiceRequest& r) { if (r.parcelId == parcelId) found = true; });
    return found;
}
void ServiceModule::rebuildQueue() {
    pending.clear();
    records.forEach([&](const ServiceRequest& r) {
        if (r.status == RequestStatus::PENDING) pending.insert(r);
    });
}
bool ServiceModule::timestamp(const string& input, string& out, string& message) {
    out = input.empty() ? currentDateTime() : input;
    if (!isValidDateTime(out)) { message = "Invalid date/time."; return false; }
    if (out.size() == 16) out += ":00";
    return true;
}
bool ServiceModule::reasonValid(const string& reason) {
    return !isBlank(reason) && reason.size() <= 240 && reason.find_first_of("|\r\n") == string::npos;
}
ParcelRoute ServiceModule::serviceRoute(ServiceType type) {
    switch (type) {
        case ServiceType::RECIPIENT_COLLECTION: return ROUTE_COLLECTION;
        case ServiceType::CAMPUS_DELIVERY:
        case ServiceType::RE_DELIVERY: return ROUTE_DELIVERY;
        case ServiceType::SPECIAL_HANDLING: return ROUTE_SPECIAL_HANDLING;
        case ServiceType::RETURN_TO_SENDER: return ROUTE_RETURN;
    }
    return PARCEL_ROUTE_COUNT;
}
bool ServiceModule::eligible(const ServiceRequest& r, const Parcel& p) const {
    if (r.recipientId != p.recipientId || r.recipientName != p.recipientName) return false;
    switch (r.serviceType) {
        case ServiceType::RECIPIENT_COLLECTION: return p.status == READY_FOR_COLLECTION;
        case ServiceType::CAMPUS_DELIVERY:
        case ServiceType::RE_DELIVERY:
            return r.status == RequestStatus::PROCESSING ? p.status == OUT_FOR_DELIVERY
                : p.status == PROCESSING || p.status == OUT_FOR_DELIVERY;
        case ServiceType::SPECIAL_HANDLING:
        case ServiceType::RETURN_TO_SENDER: return p.status == PROCESSING;
    }
    return false;
}
bool ServiceModule::newRequest(const Parcel& p, ServiceType type, ServiceRequest& r,
    string& message, const string& now) const {
    if (hasActiveRequest(p.parcelId)) { message = "Parcel already has an active request."; return false; }
    unsigned long long maxSequence = 0;
    records.forEach([&](const ServiceRequest& old) {
        if (old.creationSequence > maxSequence) maxSequence = old.creationSequence;
    });
    if (maxSequence == numeric_limits<unsigned long long>::max()) {
        message = "Request sequence exhausted."; return false;
    }
    r.creationSequence = maxSequence + 1;
    ostringstream id;
    id << "REQ-" << setw(4) << setfill('0') << r.creationSequence;
    r.requestId = id.str();
    r.parcelId = p.parcelId; r.recipientId = p.recipientId; r.recipientName = p.recipientName;
    r.serviceType = type; r.priority = servicePriority(type);
    if (!timestamp(now, r.requestDateTime, message)) return false;
    string arrived = p.arrivalDateTime;
    if (arrived.size() == 16) arrived += ":00";
    if (r.requestDateTime < arrived) { message = "Request cannot predate parcel arrival."; return false; }
    bool predatesHistory = false;
    records.forEach([&](const ServiceRequest& old) {
        if (old.parcelId == p.parcelId && r.requestDateTime < old.closedDateTime) predatesHistory = true;
    });
    if (predatesHistory) { message = "Request cannot predate this parcel's previous service closure."; return false; }
    if (!eligible(r, p)) { message = "Parcel status or recipient does not match this service."; return false; }
    return true;
}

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
        if (!getline(cin, choice) || trim(choice) == "0") return;
        choice = trim(choice);
        if (choice == "1") createMenu();
        else if (choice == "2") viewMenu();
        else if (choice == "3") processMenu();
        else if (choice == "4") cancelMenu();
        else if (choice == "5") redeliveryMenu();
        else cout << "\nInvalid choice. Please select 0 to 5.\n";
    }
}
