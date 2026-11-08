#include "ServiceModule.hpp"

using namespace std;
#include "../task1_intake/Validator.hpp"
#include <iostream>

bool ServiceModule::cancelRequest(const string& id, const string& reason,
    string& message, const string& now) {
    const ServiceRequest* r = findRequest(id);
    if (!r) { message = "Request not found."; return false; }
    if (!isActiveRequest(*r)) { message = "Closed requests cannot be cancelled again."; return false; }
    if (!reasonValid(reason)) { message = "A reason of 1-240 characters without pipes/newlines is required."; return false; }
    const Parcel* p = intake.findParcel(r->parcelId);
    if (!p || !eligible(*r, *p)) { message = "Parcel state is inconsistent; resolve database integrity before cancellation."; return false; }
    ServiceRequest changed = *r;
    if (!timestamp(now, changed.closedDateTime, message)) return false;
    changed.status = RequestStatus::CANCELLED; changed.outcomeReason = reason;
    if (!validateRequest(changed, message)) return false;
    const bool wasProcessing = r->status == RequestStatus::PROCESSING;
    if (!commit(changed, false, p->status, PARCEL_ROUTE_COUNT, serviceRoute(r->serviceType), message)) return false;
    // Only after the request is saved: Task 3 frees the resource without counting a transaction.
    if (wasProcessing && releaseResource) {
        string note;
        releaseResource(changed.requestId, false, note);
        message += " " + note;
    }
    return true;
}
void ServiceModule::cancelMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  CANCEL A SERVICE REQUEST\n"
         << "------------------------------------------------------------\n\n";
    string id, reason, confirm, message;
    cout << "Request ID: "; if (!getline(cin, id)) return;
    cout << "\nCancellation reason: "; if (!getline(cin, reason)) return;
    cout << "\nCancel this service and return parcel to its route (y/n): ";
    if (!getline(cin, confirm) || (trim(confirm) != "y" && trim(confirm) != "Y")) return;
    cancelRequest(trim(id), trim(reason), message);
    cout << '\n' << message << '\n';
}
