#include "ServiceModule.hpp"
#include "../task1_intake/Validator.hpp"
#include <iostream>
#include <iomanip>

using namespace std;

namespace {
const int tableWidth = 103;

// Shorten text to fit a request table column.
string tableText(const string& value, size_t width) {
    return value.size() <= width ? value : value.substr(0, width - 2) + "..";
}

// Get a short service name for the table.
const char* serviceLabel(ServiceType type) {
    switch (type) {
        case ServiceType::RECIPIENT_COLLECTION:
            return "Collection";
        case ServiceType::CAMPUS_DELIVERY:
            return "Campus Delivery";
        case ServiceType::SPECIAL_HANDLING:
            return "Special Handling";
        case ServiceType::RETURN_TO_SENDER:
            return "Return to Sender";
        case ServiceType::RE_DELIVERY:
            return "Re-delivery";
    }
    return "Unknown";
}

// Print the request table headings.
void printRequestHeader() {
    cout << '\n'
         << string(tableWidth, '-') << '\n'
         << left << setw(5) << "No." << setw(13) << "Request ID" << setw(17) << "Parcel ID"
         << setw(12) << "Recipient" << setw(19) << "Service" << setw(5) << "Pri." << setw(12)
         << "Status" << "Requested" << '\n'
         << string(tableWidth, '-') << '\n';
}

// Print one request row.
void printRequestRow(int number, const ServiceRequest& request) {
    cout << left << setw(5) << number << setw(13) << tableText(request.requestId, 12) << setw(17)
         << tableText(request.parcelId, 16) << setw(12) << tableText(request.recipientId, 11)
         << setw(19) << serviceLabel(request.serviceType) << setw(5) << request.priority << setw(12)
         << requestStatusKey(request.status) << request.requestDateTime << '\n';
}

// Print the request count.
void printRequestFooter(int count) {
    if (!count)
        cout << "No requests to display.\n";
    cout << string(tableWidth, '-') << '\n'
         << "Total: " << count << " request(s).\n"
         << "Search by Request ID to view full details, dates and outcome.\n";
    cout << right;
}
}

// Display the full request details.
void ServiceModule::displayRequest(const ServiceRequest& request) {
    cout << "\n------------------------------------------------------------\n"
         << "  REQUEST DETAILS\n"
         << "------------------------------------------------------------\n"
         << "Request ID       : " << request.requestId << '\n'
         << "Parcel ID        : " << request.parcelId << '\n'
         << "Recipient ID     : " << request.recipientId << '\n'
         << "Recipient Name   : " << request.recipientName << "\n\n"
         << "Service Type     : " << serviceTypeKey(request.serviceType) << '\n'
         << "Priority         : " << request.priority << '\n'
         << "Status           : " << requestStatusKey(request.status) << "\n\n"
         << "Requested        : " << request.requestDateTime << '\n'
         << "Sequence         : " << request.creationSequence << '\n'
         << "Started          : "
         << (request.startedDateTime.empty() ? "-" : request.startedDateTime) << '\n'
         << "Closed           : " << (request.closedDateTime.empty() ? "-" : request.closedDateTime)
         << '\n'
         << "Outcome          : " << (request.outcomeReason.empty() ? "-" : request.outcomeReason)
         << "\n------------------------------------------------------------\n\n";
}

// Display pending and processing requests.
void ServiceModule::displayActive() const {
    int count = 0;
    cout << "\n--- Active Requests ---\n"
         << "Pending: priority, request time, then sequence. Processing requests follow.\n";
    printRequestHeader();
    pending.forEach([&](const ServiceRequest& request) { printRequestRow(++count, request); });
    records.forEach([&](const ServiceRequest& request) {
        if (request.status == RequestStatus::PROCESSING)
            printRequestRow(++count, request);
    });
    printRequestFooter(count);
}

// Display closed service requests.
void ServiceModule::displayHistory() const {
    int count = 0;
    cout << "\n--- Closed Request History ---\n";
    printRequestHeader();
    records.forEach([&](const ServiceRequest& request) {
        if (!isActiveRequest(request))
            printRequestRow(++count, request);
    });
    printRequestFooter(count);
}

// Display every service request.
void ServiceModule::displayAll() const {
    int count = 0;
    cout << "\n--- All Service Requests ---\n";
    printRequestHeader();
    records.forEach([&](const ServiceRequest& request) { printRequestRow(++count, request); });
    printRequestFooter(count);
}

// Display records waiting to be processed.
void ServiceModule::displayPending() const {
    int count = 0;
    cout << "\n--- Pending Requests in Processing Order ---\n"
         << "Order: priority, request time, then sequence. No. 1 will be processed next.\n";
    printRequestHeader();
    pending.forEach([&](const ServiceRequest& request) { printRequestRow(++count, request); });
    printRequestFooter(count);
}

// Show request viewing and search options.
void ServiceModule::viewMenu() {
    cout << "\n------------------------------------------------------------\n"
         << "  VIEW AND SEARCH SERVICE REQUESTS\n"
         << "------------------------------------------------------------\n\n"
         << "  1. View Active Requests\n"
         << "  2. Search by Request ID\n"
         << "  3. View Closed History\n"
         << "  4. View All Requests\n\n"
         << "  0. Back\n\nEnter choice: ";
    string choice;
    if (!getline(cin, choice))
        return;
    choice = trim(choice);
    if (choice == "1")
        displayActive();
    else if (choice == "3")
        displayHistory();
    else if (choice == "4")
        displayAll();
    else if (choice == "2") {
        cout << "\nRequest ID: ";
        string id;
        if (!getline(cin, id))
            return;
        const ServiceRequest* request = findRequest(trim(id));
        if (request)
            displayRequest(*request);
        else
            cout << "\nRequest not found.\n";
    } else if (choice != "0")
        cout << "\nInvalid choice. Please select 0 to 4.\n";
}
