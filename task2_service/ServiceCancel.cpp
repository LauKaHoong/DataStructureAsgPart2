#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include <iostream>

using namespace std;

// Cancel a request and return its parcel to the route.
bool ServiceModule::cancelRequest(const string& id, const string& reason, string& message,
                                  const string& now) {
    const ServiceRequest* request = findRequest(id);
    if (!request) {
        message = "Request not found.";
        return false;
    }
    if (!isActiveRequest(*request)) {
        message = "Closed requests cannot be cancelled again.";
        return false;
    }
    if (!reasonValid(reason)) {
        message = "A reason of 1-240 characters without pipes/newlines is required.";
        return false;
    }
    const Parcel* parcel = intake.findParcel(request->parcelId);
    if (!parcel || !eligible(*request, *parcel)) {
        message = "Parcel state is inconsistent; resolve database integrity before cancellation.";
        return false;
    }
    ServiceRequest changed = *request;
    if (!timestamp(now, changed.closedDateTime, message))
        return false;
    changed.status = RequestStatus::CANCELLED;
    changed.outcomeReason = reason;
    return commit(changed, false, parcel->status, PARCEL_ROUTE_COUNT,
                  serviceRoute(request->serviceType), message);
}

// Ask which request to cancel.
void ServiceModule::cancelMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  CANCEL A SERVICE REQUEST\n"
         << "------------------------------------------------------------\n\n";
    string id, reason, confirm, message;
    cout << "Request ID: ";
    if (!getline(cin, id))
        return;
    cout << "\nCancellation reason: ";
    if (!getline(cin, reason))
        return;
    cout << "\nCancel this service and return parcel to its route (y/n): ";
    if (!getline(cin, confirm) || (trim(confirm) != "y" && trim(confirm) != "Y"))
        return;
    cancelRequest(trim(id), trim(reason), message);
    cout << '\n' << message << '\n';
}
