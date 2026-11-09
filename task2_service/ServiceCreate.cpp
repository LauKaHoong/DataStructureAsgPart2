#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include <iostream>

using namespace std;

// Create a request for the first parcel in a route.
bool ServiceModule::createFromRoute(ParcelRoute route, string& message, const string& now) {
    if (route < ROUTE_COLLECTION || route > ROUTE_RETURN) {
        message = "Select a service route; held parcels cannot be served.";
        return false;
    }
    string id;
    if (!intake.peekLane(route, id)) {
        message = "Selected route is empty.";
        return false;
    }
    const Parcel* parcel = intake.findParcel(id);
    if (!parcel) {
        message = "Routed parcel does not exist.";
        return false;
    }
    const ServiceType types[] = {ServiceType::RECIPIENT_COLLECTION, ServiceType::CAMPUS_DELIVERY,
                                 ServiceType::SPECIAL_HANDLING, ServiceType::RETURN_TO_SENDER};
    ServiceRequest request;
    if (!newRequest(*parcel, types[route], request, message, now))
        return false;
    return commit(request, true, parcel->status, route, PARCEL_ROUTE_COUNT, message);
}

// Ask which route needs a service request.
void ServiceModule::createMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  CREATE A SERVICE REQUEST\n"
         << "------------------------------------------------------------\n";
    intake.displayRouteQueues();
    cout << "\nSelect the route for the next parcel:\n\n"
         << "  1. Recipient Collection\n"
         << "  2. Campus Delivery\n"
         << "  3. Special Handling\n"
         << "  4. Return to Sender\n\n"
         << "  0. Back\n\nEnter choice: ";
    string choice, message;
    if (!getline(cin, choice) || trim(choice) == "0")
        return;
    choice = trim(choice);
    if (choice.size() != 1 || choice[0] < '1' || choice[0] > '4') {
        cout << "\nInvalid route. Please select 0 to 4.\n";
        return;
    }
    createFromRoute(static_cast<ParcelRoute>(choice[0] - '1'), message);
    cout << '\n' << message << '\n';
}
