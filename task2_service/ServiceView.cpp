#include "ServiceModule.hpp"

using namespace std;
#include "../task1_intake/Validator.hpp"
#include <iostream>
#include <iomanip>

namespace {
const int tableWidth = 103;

string tableText(const string& value, size_t width) {
    return value.size() <= width ? value : value.substr(0, width - 2) + "..";
}

const char* serviceLabel(ServiceType type) {
    switch (type) {
        case ServiceType::RECIPIENT_COLLECTION: return "Collection";
        case ServiceType::CAMPUS_DELIVERY: return "Campus Delivery";
        case ServiceType::SPECIAL_HANDLING: return "Special Handling";
        case ServiceType::RETURN_TO_SENDER: return "Return to Sender";
        case ServiceType::RE_DELIVERY: return "Re-delivery";
    }
    return "Unknown";
}

void printRequestHeader() {
    cout << '\n' << string(tableWidth, '-') << '\n'
         << left << setw(5) << "No." << setw(13) << "Request ID"
         << setw(17) << "Parcel ID" << setw(12) << "Recipient"
         << setw(19) << "Service" << setw(5) << "Pri."
         << setw(12) << "Status" << "Requested" << '\n'
         << string(tableWidth, '-') << '\n';
}

void printRequestRow(int number, const ServiceRequest& r) {
    cout << left << setw(5) << number << setw(13) << tableText(r.requestId, 12)
         << setw(17) << tableText(r.parcelId, 16)
         << setw(12) << tableText(r.recipientId, 11)
         << setw(19) << serviceLabel(r.serviceType) << setw(5) << r.priority
         << setw(12) << requestStatusKey(r.status) << r.requestDateTime << '\n';
}

void printRequestFooter(int count) {
    if (!count) cout << "No requests to display.\n";
    cout << string(tableWidth, '-') << '\n'
         << "Total: " << count << " request(s).\n"
         << "Search by Request ID to view full details, dates and outcome.\n";
    cout << right;
}
}

void ServiceModule::displayRequest(const ServiceRequest& r) {
    cout << "\n------------------------------------------------------------\n"
         << "  REQUEST DETAILS\n"
         << "------------------------------------------------------------\n"
         << "Request ID       : " << r.requestId << '\n'
         << "Parcel ID        : " << r.parcelId << '\n'
         << "Recipient ID     : " << r.recipientId << '\n'
         << "Recipient Name   : " << r.recipientName << "\n\n"
         << "Service Type     : " << serviceTypeKey(r.serviceType) << '\n'
         << "Priority         : " << r.priority << '\n'
         << "Status           : " << requestStatusKey(r.status) << "\n\n"
         << "Requested        : " << r.requestDateTime << '\n'
         << "Sequence         : " << r.creationSequence << '\n'
         << "Started          : " << (r.startedDateTime.empty() ? "-" : r.startedDateTime) << '\n'
         << "Closed           : " << (r.closedDateTime.empty() ? "-" : r.closedDateTime) << '\n'
         << "Outcome          : " << (r.outcomeReason.empty() ? "-" : r.outcomeReason)
         << "\n------------------------------------------------------------\n\n";
}
void ServiceModule::displayActive() const {
    int count = 0;
    cout << "\n--- Active Requests ---\n"
         << "Pending: priority, request time, then sequence. Processing requests follow.\n";
    printRequestHeader();
    pending.forEach([&](const ServiceRequest& r) { printRequestRow(++count, r); });
    records.forEach([&](const ServiceRequest& r) {
        if (r.status == RequestStatus::PROCESSING) printRequestRow(++count, r);
    });
    printRequestFooter(count);
}
void ServiceModule::displayHistory() const {
    int count = 0;
    cout << "\n--- Closed Request History ---\n";
    printRequestHeader();
    records.forEach([&](const ServiceRequest& r) {
        if (!isActiveRequest(r)) printRequestRow(++count, r);
    });
    printRequestFooter(count);
}
void ServiceModule::displayAll() const {
    int count = 0;
    cout << "\n--- All Service Requests ---\n";
    printRequestHeader();
    records.forEach([&](const ServiceRequest& r) { printRequestRow(++count, r); });
    printRequestFooter(count);
}
void ServiceModule::displayPending() const {
    int count = 0;
    cout << "\n--- Pending Requests in Processing Order ---\n"
         << "Order: priority, request time, then sequence. No. 1 will be processed next.\n";
    printRequestHeader();
    pending.forEach([&](const ServiceRequest& r) { printRequestRow(++count, r); });
    printRequestFooter(count);
}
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
    if (!getline(cin, choice)) return;
    choice = trim(choice);
    if (choice == "1") displayActive();
    else if (choice == "3") displayHistory();
    else if (choice == "4") displayAll();
    else if (choice == "2") {
        cout << "\nRequest ID: ";
        string id;
        if (!getline(cin, id)) return;
        const ServiceRequest* r = findRequest(trim(id));
        if (r) displayRequest(*r); else cout << "\nRequest not found.\n";
    } else if (choice != "0") cout << "\nInvalid choice. Please select 0 to 4.\n";
}
