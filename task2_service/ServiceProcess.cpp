#include "ServiceModule.hpp"

using namespace std;
#include "../task1_intake/Validator.hpp"
#include <iostream>

bool ServiceModule::startNext(bool staffConfirmed, string& message, const string& now) {
    const ServiceRequest* next = peekNext();
    if (!next) { message = "No pending service requests."; return false; }
    const Parcel* p = intake.findParcel(next->parcelId);
    if (!p || !eligible(*next, *p)) { message = "Parcel is missing or no longer eligible; request was not started."; return false; }
    ServiceRequest changed = *next;
    if (!timestamp(now, changed.startedDateTime, message)) return false;
    if (changed.startedDateTime < changed.requestDateTime) { message = "Start time cannot precede request time."; return false; }
    if (!staffConfirmed) { message = "Processing not confirmed; request remains Pending."; return false; }
    // Task 3 gives the request a resource first; if none is suitable and free, it stays Pending.
    string resourceNote;
    if (assignResource && !assignResource(changed, resourceNote)) {
        message = resourceNote + " Request remains Pending."; return false;
    }
    changed.status = RequestStatus::PROCESSING;
    ParcelStatus target = p->status;
    if (changed.serviceType == ServiceType::CAMPUS_DELIVERY || changed.serviceType == ServiceType::RE_DELIVERY)
        target = OUT_FOR_DELIVERY;
    if (!commit(changed, false, target, PARCEL_ROUTE_COUNT, PARCEL_ROUTE_COUNT, message)) {
        string ignored;
        if (releaseResource) releaseResource(changed.requestId, false, ignored);   // undo the assignment
        return false;
    }
    if (!resourceNote.empty()) message += " " + resourceNote;
    return true;
}
bool ServiceModule::completeRequest(const string& id, const string& recipientId,
    string& message, const string& now) {
    const ServiceRequest* r = findRequest(id);
    if (!r) { message = "Request not found."; return false; }
    if (r->status != RequestStatus::PROCESSING) { message = "Only a Processing request can be completed."; return false; }
    const Parcel* p = intake.findParcel(r->parcelId);
    if (!p || !eligible(*r, *p)) { message = "Parcel state or recipient information no longer matches the request."; return false; }
    const bool handover = r->serviceType == ServiceType::RECIPIENT_COLLECTION ||
        r->serviceType == ServiceType::CAMPUS_DELIVERY || r->serviceType == ServiceType::RE_DELIVERY;
    if (handover && recipientId != p->recipientId) { message = "Recipient ID does not match; handover refused."; return false; }
    ServiceRequest changed = *r;
    if (!timestamp(now, changed.closedDateTime, message)) return false;
    changed.status = RequestStatus::COMPLETED;
    ParcelStatus target = p->status;
    ParcelRoute put = PARCEL_ROUTE_COUNT;
    if (handover) {
        target = COLLECTED;
        changed.outcomeReason = r->serviceType == ServiceType::RECIPIENT_COLLECTION
            ? "Recipient collection verified" : "Campus delivery handover verified (parcel status Collected)";
    } else if (r->serviceType == ServiceType::RETURN_TO_SENDER) {
        target = RETURNED; changed.status = RequestStatus::RETURNED;
        changed.outcomeReason = "Return to sender dispatched";
    } else {
        const bool delivery = p->deliveryRequested || p->parcelType == LARGE_PARCEL;
        target = delivery ? PROCESSING : READY_FOR_COLLECTION;
        put = delivery ? ROUTE_DELIVERY : ROUTE_COLLECTION;
        changed.outcomeReason = delivery ? "Special handling completed; queued for delivery"
                                        : "Special handling completed; queued for collection";
    }
    if (!validateRequest(changed, message)) return false;
    if (!commit(changed, false, target, PARCEL_ROUTE_COUNT, put, message)) return false;
    // Only after the request is saved: Task 3 frees the resource and counts the transaction.
    if (releaseResource) {
        string note;
        releaseResource(changed.requestId, true, note);
        message += " " + note;
    }
    return true;
}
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
    if (!getline(cin, choice)) return;
    choice = trim(choice);
    if (choice == "1") {
        const ServiceRequest* r = peekNext();
        if (r) displayRequest(*r); else cout << "\nNo pending requests.\n";
    } else if (choice == "2") {
        const ServiceRequest* r = peekNext();
        if (!r) { cout << "\nNo pending requests.\n"; return; }
        displayRequest(*r);
        cout << "Confirm start processing this request (y/n): ";
        string confirm;
        if (!getline(cin, confirm)) return;
        startNext(trim(confirm) == "y" || trim(confirm) == "Y", message);
        cout << '\n' << message << '\n';
    } else if (choice == "3") {
        string id, recipient, confirm;
        cout << "\nRequest ID: "; if (!getline(cin, id)) return;
        const ServiceRequest* r = findRequest(trim(id));
        if (!r) { cout << "\nRequest not found.\n"; return; }
        displayRequest(*r);
        if (r->serviceType == ServiceType::RECIPIENT_COLLECTION || r->serviceType == ServiceType::CAMPUS_DELIVERY || r->serviceType == ServiceType::RE_DELIVERY) {
            cout << "Recipient ID presented at handover: ";
            if (!getline(cin, recipient)) return;
        }
        cout << "\nConfirm service actually finished (y/n): ";
        if (!getline(cin, confirm) || (trim(confirm) != "y" && trim(confirm) != "Y")) return;
        completeRequest(trim(id), trim(recipient), message);
        cout << '\n' << message << '\n';
    } else if (choice == "4") {
        displayPending();
    } else if (choice != "0") cout << "\nInvalid choice. Please select 0 to 4.\n";
}
