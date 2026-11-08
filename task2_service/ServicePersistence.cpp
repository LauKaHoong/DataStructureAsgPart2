#include "ServiceModule.hpp"

using namespace std;
#include "../Helper/DatabaseHelper.hpp"
#include "../task1_intake/Validator.hpp"
#include <sstream>
#include <limits>
#include <stdexcept>

namespace {
const char* header = "request_id|parcel_id|recipient_id|recipient_name|service_type|priority|request_datetime|creation_sequence|request_status|started_datetime|closed_datetime|outcome_reason";
bool sequenceValue(const string& value, unsigned long long& number) {
    number = 0;
    if (value.empty()) return false;
    for (char c : value) {
        if (!isDigit(c) || number > (numeric_limits<unsigned long long>::max() - (c - '0')) / 10) return false;
        number = number * 10 + (c - '0');
    }
    return number != 0;
}
void writeRequest(ostream& out, const ServiceRequest& r) {
    out << r.requestId << '|' << r.parcelId << '|' << r.recipientId << '|' << r.recipientName
        << '|' << serviceTypeKey(r.serviceType) << '|' << r.priority << '|' << r.requestDateTime
        << '|' << r.creationSequence << '|' << requestStatusKey(r.status) << '|' << r.startedDateTime
        << '|' << r.closedDateTime << '|' << r.outcomeReason << '\n';
}
}
bool ServiceModule::validateRequest(const ServiceRequest& r, string& error) const {
    unsigned long long idSequence;
    if (r.requestId.substr(0, 4) != "REQ-" || !sequenceValue(r.requestId.substr(4), idSequence) ||
        idSequence != r.creationSequence || !isValidParcelId(r.parcelId) ||
        !isValidRecipientId(r.recipientId) || !isValidName(r.recipientName) ||
        r.priority != servicePriority(r.serviceType) || r.requestDateTime.size() != 19 ||
        !isValidDateTime(r.requestDateTime)) {
        error = "Invalid request fields: " + r.requestId; return false;
    }
    if ((!r.startedDateTime.empty() && (r.startedDateTime.size() != 19 || !isValidDateTime(r.startedDateTime) ||
        r.startedDateTime < r.requestDateTime)) ||
        (!r.closedDateTime.empty() && (r.closedDateTime.size() != 19 || !isValidDateTime(r.closedDateTime) ||
        r.closedDateTime < r.requestDateTime || r.closedDateTime < r.startedDateTime))) {
        error = "Invalid request timestamp order: " + r.requestId; return false;
    }
    if ((r.status == RequestStatus::PENDING && !r.startedDateTime.empty()) ||
        (r.status == RequestStatus::PROCESSING && r.startedDateTime.empty()) ||
        (isActiveRequest(r) && (!r.closedDateTime.empty() || !r.outcomeReason.empty())) ||
        (!isActiveRequest(r) && (r.closedDateTime.empty() || !reasonValid(r.outcomeReason))) ||
        ((r.status == RequestStatus::COMPLETED || r.status == RequestStatus::RETURNED) && r.startedDateTime.empty()) ||
        (r.status == RequestStatus::RETURNED && r.serviceType != ServiceType::RETURN_TO_SENDER) ||
        (r.status == RequestStatus::COMPLETED && r.serviceType == ServiceType::RETURN_TO_SENDER)) {
        error = "Invalid service lifecycle fields: " + r.requestId; return false;
    }
    return true;
}
void ServiceModule::loadRequests() {
    DatabaseReader reader;
    string error;
    if (!reader.open(intake.databasePath() + "/service_requests.txt", header, error)) throw runtime_error(error);
    string fields[12];
    DatabaseReader::Result result;
    while ((result = reader.readRow(fields, error)) == DatabaseReader::ROW) {
        ServiceRequest r;
        r.requestId = fields[0]; r.parcelId = fields[1]; r.recipientId = fields[2]; r.recipientName = fields[3];
        bool typeFound = false, statusFound = false;
        for (int i = 0; i < 5; ++i) {
            if (fields[4] == serviceTypeKey(static_cast<ServiceType>(i))) { r.serviceType = static_cast<ServiceType>(i); typeFound = true; }
            if (fields[8] == requestStatusKey(static_cast<RequestStatus>(i))) { r.status = static_cast<RequestStatus>(i); statusFound = true; }
        }
        if (!typeFound || !statusFound || fields[5].size() != 1 || fields[5][0] < '1' || fields[5][0] > '4' ||
            !sequenceValue(fields[7], r.creationSequence)) throw runtime_error("Invalid request enum/priority/sequence: " + r.requestId);
        r.priority = fields[5][0] - '0'; r.requestDateTime = fields[6];
        r.startedDateTime = fields[9]; r.closedDateTime = fields[10]; r.outcomeReason = fields[11];
        if (!validateRequest(r, error)) throw runtime_error(error);
        bool duplicateSequence = false;
        records.forEach([&](const ServiceRequest& old) { if (old.creationSequence == r.creationSequence) duplicateSequence = true; });
        if (records.find(r.requestId) || duplicateSequence || (isActiveRequest(r) && hasActiveRequest(r.parcelId)))
            throw runtime_error("Duplicate request/sequence/active parcel: " + r.requestId);
        const Parcel* p = intake.findParcel(r.parcelId);
        if (!p || (isActiveRequest(r) && (!eligible(r, *p) || intake.isInRoute(r.parcelId))))
            throw runtime_error("Request has missing/incompatible parcel: " + r.requestId);
        string arrival = p->arrivalDateTime;
        if (arrival.size() == 16) arrival += ":00";
        if (r.requestDateTime < arrival) throw runtime_error("Request predates parcel arrival: " + r.requestId);
        records.add(r);
    }
    if (result == DatabaseReader::ERROR) throw runtime_error(error);
}
string ServiceModule::serialize(const ServiceRequest& changed, bool insert) const {
    ostringstream text;
    text << header << '\n';
    records.forEach([&](const ServiceRequest& r) { writeRequest(text, r.requestId == changed.requestId ? changed : r); });
    if (insert) writeRequest(text, changed);
    return text.str();
}
bool ServiceModule::commit(const ServiceRequest& changed, bool insert, ParcelStatus status,
    ParcelRoute take, ParcelRoute put, string& message) {
    if (!validateRequest(changed, message)) return false;
    if (!intake.commitServiceChange(changed.parcelId, status, take, put, serialize(changed, insert), message)) return false;
    pending.remove(changed.requestId);
    if (insert) records.add(changed); else *records.find(changed.requestId) = changed;
    if (changed.status == RequestStatus::PENDING) pending.insert(*records.find(changed.requestId));
    message = "Request " + changed.requestId + ": " + requestStatusKey(changed.status) + ". Saved.";
    return true;
}
