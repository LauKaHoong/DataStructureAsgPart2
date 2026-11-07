#include "../task2_service/ServiceModule.hpp"

using namespace std;
#include "../task1_intake/StatusRules.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <stdexcept>

const char* requestHeader = "request_id|parcel_id|recipient_id|recipient_name|service_type|priority|request_datetime|creation_sequence|request_status|started_datetime|closed_datetime|outcome_reason";
const string now = "2026-11-08 12:00:00";
void write(const string& path, const string& value) {
    ofstream out(path.c_str(), ios::binary); out << value; out.close(); assert(out);
}
void reset(const string& dir) {
    write(dir + "/parcels.txt", "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested\n");
    write(dir + "/parcel_routes.txt", "parcel_id|route|queue_position\n");
    write(dir + "/service_requests.txt", string(requestHeader) + "\n");
    write(dir + "/resources.txt", "resource_id|resource_type|location|resource_status|current_request_id|transactions_handled\n");
}
void parcel(IntakeModule& intake, const string& id, ParcelType type = STANDARD_PARCEL,
            bool delivery = false, bool old = false) {
    Parcel p; p.parcelId = id; p.recipientId = "TP123456"; p.recipientName = "Test Recipient";
    p.deliveryCompany = "DHL"; p.parcelType = type; p.deliveryRequested = delivery;
    p.arrivalDateTime = old ? "2026-10-20 09:00:00" : "2026-11-08 09:00:00";
    string message;
    assert(intake.registerParcel(p, message) == IntakeModule::REGISTER_OK);
    assert(intake.processNext(now).processed);
}
string create(ServiceModule& services, ParcelRoute route, const string& time = now) {
    string message;
    assert(services.createFromRoute(route, message, time));
    assert(services.peekNext());
    return services.peekNext()->requestId;
}
void finish(ServiceModule& services, const string& id) {
    string message;
    assert(services.startNext(true, message, now));
    assert(services.completeRequest(id, "TP123456", message, now));
}
int main(int argc, char* argv[]) {
    assert(argc == 2 || argc == 3);
    const string dir = argv[1]; // Only a new temporary directory supplied by the runner.
    reset(dir);
    string message;
    if (argc == 3) {
        bool failed = false;
        try {
            IntakeModule intake(dir); ServiceModule services(intake);
            parcel(intake, "FAIL-001");
            services.createFromRoute(ROUTE_COLLECTION, message, now);
        } catch (const runtime_error&) { failed = true; }
        assert(failed);
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(intake.laneCount(ROUTE_COLLECTION) == 1 && !services.peekNext());
        cout << "PASS: failed service preparation preserves parcel route and request table.\n";
        return 0;
    }
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(!services.peekNext());
        assert(!services.startNext(true, message, now));
        assert(!services.createFromRoute(ROUTE_HOLD, message, now));
        assert(!services.createFromRoute(ROUTE_COLLECTION, message, now));
        assert(!services.completeRequest("MISSING", "TP123456", message, now));
        assert(!services.cancelRequest("MISSING", "Reason", message, now));
        parcel(intake, "COLL-001");
        string id = create(services, ROUTE_COLLECTION);
        assert(intake.laneCount(ROUTE_COLLECTION) == 0);
        assert(!services.createFromRoute(ROUTE_COLLECTION, message, now));
        assert(!intake.updateParcelStatus("COLL-001", MISSING, message));
        Parcel edited = *intake.findParcel("COLL-001");
        assert(!intake.updateParcelDetails(edited, message));
        assert(!intake.removeParcel("COLL-001", message));
        assert(!services.startNext(false, message, now));
        assert(services.peekNext()->status == RequestStatus::PENDING);
        assert(!services.completeRequest(id, "TP123456", message, now));
        assert(services.startNext(true, message, now));
        assert(!services.completeRequest(id, "TP999999", message, now));
        assert(services.completeRequest(id, "TP123456", message, now));
        assert(intake.findParcel("COLL-001")->status == COLLECTED);
        assert(!services.completeRequest(id, "TP123456", message, now));
        assert(!services.cancelRequest(id, "Again", message, now));
        assert(!intake.removeParcel("COLL-001", message));

        parcel(intake, "DELV-001", LARGE_PARCEL);
        id = create(services, ROUTE_DELIVERY);
        assert(services.startNext(true, message, now));
        assert(intake.findParcel("DELV-001")->status == OUT_FOR_DELIVERY);
        assert(services.recordFailedDelivery(id, "Recipient unavailable", message, now));
        assert(services.findRequest(id)->status == RequestStatus::CANCELLED);
        assert(intake.laneCount(ROUTE_DELIVERY) == 1);
        assert(services.createRedelivery("DELV-001", message, now));
        id = services.peekNext()->requestId;
        assert(services.peekNext()->serviceType == ServiceType::RE_DELIVERY);
        finish(services, id);
        assert(intake.findParcel("DELV-001")->status == COLLECTED);

        parcel(intake, "SPEC-001", FRAGILE_PARCEL);
        id = create(services, ROUTE_SPECIAL_HANDLING);
        finish(services, id);
        assert(intake.findParcel("SPEC-001")->status == READY_FOR_COLLECTION);
        assert(intake.laneCount(ROUTE_COLLECTION) == 1);
        assert(!services.createFromRoute(ROUTE_COLLECTION, message, "2026-11-08 11:00:00"));
        id = create(services, ROUTE_COLLECTION);
        assert(!services.cancelRequest(id, "bad|reason", message, now));
        assert(services.cancelRequest(id, "Collect later", message, now));
        assert(intake.laneCount(ROUTE_COLLECTION) == 1);
        id = create(services, ROUTE_COLLECTION); finish(services, id);

        parcel(intake, "RETN-001", STANDARD_PARCEL, false, true);
        id = create(services, ROUTE_RETURN); finish(services, id);
        assert(services.findRequest(id)->status == RequestStatus::RETURNED);
        assert(intake.findParcel("RETN-001")->status == RETURNED);

        parcel(intake, "SPEC-002", SPECIAL_HANDLING_PARCEL, true);
        id = create(services, ROUTE_SPECIAL_HANDLING); finish(services, id);
        assert(intake.findParcel("SPEC-002")->status == PROCESSING);
        assert(intake.laneCount(ROUTE_DELIVERY) == 1);
        id = create(services, ROUTE_DELIVERY);
        assert(services.startNext(true, message, now));
        assert(services.cancelRequest(id, "Reschedule", message, now));
        assert(!services.createRedelivery("SPEC-002", message, now));
        id = create(services, ROUTE_DELIVERY); finish(services, id);
        assert(!services.peekNext());
    }
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(intake.totalParcels() == 5 && !services.peekNext());
        assert(services.findRequest("REQ-0001")->status == RequestStatus::COMPLETED);
        assert(intake.findParcel("SPEC-002")->status == COLLECTED);
    }
    // Simulate partial commit: prepared snapshots remain valid for all three files.
    write(dir + "/parcels.txt", "interrupted\n");
    write(dir + "/parcel_routes.txt", "interrupted\n");
    write(dir + "/service_requests.txt", "interrupted\n");
    write(dir + "/intake.transaction", "with-services\n");
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(intake.totalParcels() == 5 && !services.peekNext());
        assert(services.findRequest("REQ-0001")->status == RequestStatus::COMPLETED);
    }
    reset(dir);
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        parcel(intake, "TIME-001"); create(services, ROUTE_COLLECTION, "2026-11-08 11:20:00");
        parcel(intake, "TIME-002"); create(services, ROUTE_COLLECTION, "2026-11-08 11:10:00");
        parcel(intake, "TIME-003"); create(services, ROUTE_COLLECTION, "2026-11-08 11:10:00");
        assert(services.peekNext()->requestId == "REQ-0002");
        parcel(intake, "PRIO-001", FRAGILE_PARCEL);
        assert(services.createFromRoute(ROUTE_SPECIAL_HANDLING, message, now));
        assert(services.peekNext()->requestId == "REQ-0004");
        assert(!services.startNext(true, message, "2026-11-08 10:00:00"));
        assert(services.cancelRequest("REQ-0004", "Later", message, now));
        finish(services, "REQ-0002");
        assert(services.peekNext()->requestId == "REQ-0003");
    }
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(services.peekNext()->requestId == "REQ-0003");
        assert(services.startNext(true, message, now));
    }
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        assert(services.findRequest("REQ-0003")->status == RequestStatus::PROCESSING);
        assert(services.peekNext()->requestId == "REQ-0001");
    }
    // Corrupt one row and ensure startup rejects rather than overwrites it.
    write(dir + "/service_requests.txt", string(requestHeader) + "\ninvalid|row\n");
    bool rejected = false;
    try { IntakeModule intake(dir); ServiceModule services(intake); }
    catch (const runtime_error&) { rejected = true; }
    assert(rejected);
    const string valid = "REQ-0001|VALID-01|TP123456|Test Recipient|RECIPIENT_COLLECTION|4|2026-11-08 10:00:00|1|PENDING|||\n";
    const string badRows[] = {
        valid + valid,
        "REQ-0001|VALID-01|TP123456|Test Recipient|RECIPIENT_COLLECTION|1|2026-11-08 10:00:00|1|PENDING|||\n",
        "REQ-0001|VALID-01|TP123456|Test Recipient|RECIPIENT_COLLECTION|4|2026-11-08 10:00:00|1|UNKNOWN|||\n",
        "REQ-0001|VALID-01|TP123456|Test Recipient|RECIPIENT_COLLECTION|4|2026-11-08 10:00:00|1|PROCESSING|||\n",
        "REQ-0001|GONE-001|TP123456|Test Recipient|RECIPIENT_COLLECTION|4|2026-11-08 10:00:00|1|PENDING|||\n",
        valid + "REQ-0002|VALID-01|TP123456|Test Recipient|RECIPIENT_COLLECTION|4|2026-11-08 10:00:00|2|PENDING|||\n"
    };
    for (const string& rows : badRows) {
        reset(dir);
        write(dir + "/parcels.txt", "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested\nVALID-01|TP123456|Test Recipient|DHL|STANDARD_PARCEL|2026-11-08 09:00:00|READY_FOR_COLLECTION|0\n");
        write(dir + "/service_requests.txt", string(requestHeader) + "\n" + rows);
        bool invalid = false;
        try { IntakeModule intake(dir); ServiceModule services(intake); }
        catch (const runtime_error&) { invalid = true; }
        assert(invalid);
    }
    reset(dir);
    {
        IntakeModule intake(dir); ServiceModule services(intake);
        Parcel p; p.parcelId = "ROUTE-01"; p.recipientId = "TP123456";
        p.recipientName = "Test Recipient"; p.deliveryCompany = "DHL";
        p.arrivalDateTime = "2026-11-08 09:00"; p.parcelType = LARGE_PARCEL;
        assert(intake.registerParcel(p, message) == IntakeModule::REGISTER_OK);
        assert(!intake.updateParcelStatus(p.parcelId, PROCESSING, message));
        assert(intake.updateParcelStatus(p.parcelId, ON_HOLD, message));
        assert(!services.createFromRoute(ROUTE_HOLD, message, now));
        assert(intake.updateParcelStatus(p.parcelId, PENDING, message));
        assert(intake.processNext(now).route == ROUTE_DELIVERY);
        assert(intake.updateParcelStatus(p.parcelId, READY_FOR_COLLECTION, message));
        assert(intake.laneCount(ROUTE_DELIVERY) == 0 && intake.laneCount(ROUTE_COLLECTION) == 1);
        assert(intake.updateParcelStatus(p.parcelId, MISSING, message));
        assert(intake.laneCount(ROUTE_COLLECTION) == 0);
        assert(!services.createFromRoute(ROUTE_COLLECTION, message, now));
        assert(!intake.updateParcelStatus(p.parcelId, PENDING, message));
    }
    cout << "PASS: lifecycle, routing, timestamps, ties, guards, restart, recovery and malformed data.\n";
}
