#include "ServiceModule.hpp"
#include "../Helper/DatabaseHelper.hpp"
#include "../task1_intake/Validator.hpp"
#include <sstream>
#include <limits>
#include <stdexcept>

using namespace std;

namespace {
const char* header =
    "request_id|parcel_id|recipient_id|recipient_name|service_type|priority|request_datetime|creation_sequence|request_status|started_datetime|closed_datetime|outcome_reason";

// Read a positive sequence number without overflow.
bool sequenceValue(const string& value, unsigned long long& number) {
    number = 0;
    if (value.empty())
        return false;
    for (char c : value) {
        if (!isDigit(c) || number > (numeric_limits<unsigned long long>::max() - (c - '0')) / 10)
            return false;
        number = number * 10 + (c - '0');
    }
    return number != 0;
}

// Write one request as a database row.
void writeRequest(ostream& out, const ServiceRequest& request) {
    out << request.requestId << '|' << request.parcelId << '|' << request.recipientId << '|'
        << request.recipientName << '|' << serviceTypeKey(request.serviceType) << '|'
        << request.priority << '|' << request.requestDateTime << '|' << request.creationSequence
        << '|' << requestStatusKey(request.status) << '|' << request.startedDateTime << '|'
        << request.closedDateTime << '|' << request.outcomeReason << '\n';
}
}

// Check request fields, timestamps and status.
bool ServiceModule::validateRequest(const ServiceRequest& request, string& error) const {
    // Check required fields.
    unsigned long long idSequence;
    if (request.requestId.substr(0, 4) != "REQ-" ||
        !sequenceValue(request.requestId.substr(4), idSequence) ||
        idSequence != request.creationSequence || !isValidParcelId(request.parcelId) ||
        !isValidRecipientId(request.recipientId) || !isValidName(request.recipientName) ||
        request.priority != servicePriority(request.serviceType) ||
        request.requestDateTime.size() != 19 || !isValidDateTime(request.requestDateTime)) {
        error = "Invalid request fields: " + request.requestId;
        return false;
    }
    // Check timestamp order.
    if ((!request.startedDateTime.empty() &&
         (request.startedDateTime.size() != 19 || !isValidDateTime(request.startedDateTime) ||
          request.startedDateTime < request.requestDateTime)) ||
        (!request.closedDateTime.empty() &&
         (request.closedDateTime.size() != 19 || !isValidDateTime(request.closedDateTime) ||
          request.closedDateTime < request.requestDateTime ||
          request.closedDateTime < request.startedDateTime))) {
        error = "Invalid request timestamp order: " + request.requestId;
        return false;
    }
    // Check the request lifecycle.
    if ((request.status == RequestStatus::PENDING && !request.startedDateTime.empty()) ||
        (request.status == RequestStatus::PROCESSING && request.startedDateTime.empty()) ||
        (isActiveRequest(request) &&
         (!request.closedDateTime.empty() || !request.outcomeReason.empty())) ||
        (!isActiveRequest(request) &&
         (request.closedDateTime.empty() || !reasonValid(request.outcomeReason))) ||
        ((request.status == RequestStatus::COMPLETED ||
          request.status == RequestStatus::RETURNED) &&
         request.startedDateTime.empty()) ||
        (request.status == RequestStatus::RETURNED &&
         request.serviceType != ServiceType::RETURN_TO_SENDER) ||
        (request.status == RequestStatus::COMPLETED &&
         request.serviceType == ServiceType::RETURN_TO_SENDER)) {
        error = "Invalid service lifecycle fields: " + request.requestId;
        return false;
    }
    return true;
}

// Load and validate saved service requests.
void ServiceModule::loadRequests() {
    DatabaseReader reader;
    string error;
    if (!reader.open(intake.databasePath() + "/service_requests.txt", header, error))
        throw runtime_error(error);
    string fields[12];
    DatabaseReader::Result result;
    while ((result = reader.readRow(fields, error)) == DatabaseReader::ROW) {
        ServiceRequest request;
        request.requestId = fields[0];
        request.parcelId = fields[1];
        request.recipientId = fields[2];
        request.recipientName = fields[3];
        bool typeFound = false, statusFound = false;
        for (int i = 0; i < 5; ++i) {
            if (fields[4] == serviceTypeKey(static_cast<ServiceType>(i))) {
                request.serviceType = static_cast<ServiceType>(i);
                typeFound = true;
            }
            if (fields[8] == requestStatusKey(static_cast<RequestStatus>(i))) {
                request.status = static_cast<RequestStatus>(i);
                statusFound = true;
            }
        }
        if (!typeFound || !statusFound || fields[5].size() != 1 || fields[5][0] < '1' ||
            fields[5][0] > '4' || !sequenceValue(fields[7], request.creationSequence))
            throw runtime_error("Invalid request enum/priority/sequence: " + request.requestId);
        request.priority = fields[5][0] - '0';
        request.requestDateTime = fields[6];
        request.startedDateTime = fields[9];
        request.closedDateTime = fields[10];
        request.outcomeReason = fields[11];
        if (!validateRequest(request, error))
            throw runtime_error(error);
        bool duplicateSequence = false;
        records.forEach([&](const ServiceRequest& old) {
            if (old.creationSequence == request.creationSequence)
                duplicateSequence = true;
        });
        if (records.find(request.requestId) || duplicateSequence ||
            (isActiveRequest(request) && hasActiveRequest(request.parcelId)))
            throw runtime_error("Duplicate request/sequence/active parcel: " + request.requestId);
        const Parcel* parcel = intake.findParcel(request.parcelId);
        if (!parcel || (isActiveRequest(request) &&
                        (!eligible(request, *parcel) || intake.isInRoute(request.parcelId))))
            throw runtime_error("Request has missing/incompatible parcel: " + request.requestId);
        string arrival = parcel->arrivalDateTime;
        if (arrival.size() == 16)
            arrival += ":00";
        if (request.requestDateTime < arrival)
            throw runtime_error("Request predates parcel arrival: " + request.requestId);
        records.add(request);
    }
    if (result == DatabaseReader::ERROR)
        throw runtime_error(error);
}

// Build the table text for saving.
string ServiceModule::serialize(const ServiceRequest& changed, bool insert) const {
    ostringstream text;
    text << header << '\n';
    records.forEach([&](const ServiceRequest& request) {
        writeRequest(text, request.requestId == changed.requestId ? changed : request);
    });
    if (insert)
        writeRequest(text, changed);
    return text.str();
}

// Save the request and its linked records together.
bool ServiceModule::commit(const ServiceRequest& changed, bool insert, ParcelStatus status,
                           ParcelRoute take, ParcelRoute put, string& message) {
    if (!validateRequest(changed, message))
        return false;
    string resourceNote;
    function<bool(string&, string&)> prepare;
    if (prepareResources) {
        prepare = [&](string& snapshot, string& error) {
            if (!prepareResources(changed, insert ? nullptr : findRequest(changed.requestId),
                                  snapshot, resourceNote)) {
                error = resourceNote;
                return false;
            }
            return true;
        };
    }
    if (!intake.commitServiceChange(changed.parcelId, status, take, put, serialize(changed, insert),
                                    message, prepare))
        return false;
    pending.remove(changed.requestId);
    if (insert)
        records.add(changed);
    else
        *records.find(changed.requestId) = changed;
    if (changed.status == RequestStatus::PENDING)
        pending.insert(*records.find(changed.requestId));
    message = "Request " + changed.requestId + ": " + requestStatusKey(changed.status) + ". Saved.";
    if (!resourceNote.empty())
        message += " " + resourceNote;
    return true;
}
