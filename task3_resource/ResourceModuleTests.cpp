// ResourceModuleTests.cpp
// Task 3 - Automatic tests. This is a separate program with its own main().
//
// Build from the project folder:
//   g++ -std=c++11 -Wall -Wextra -Ishared -Itask1_intake -Itask3_resource
//       task3_resource/ResourceModuleTests.cpp task3_resource/ResourceModule.cpp
//       task1_intake/IntakeModule.cpp -o resource_tests
//
// Each test gets its own empty database under resource_tests_db/, so the tests
// never read or change the real Database folder.

#include <fstream>
#include <iostream>
#include <string>
#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIR(path) mkdir(path, 0755)
#endif
#include "DateTimeUtil.hpp"
#include "ResourceModule.hpp"

using namespace std;

static int passed = 0;
static int failed = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (condition) { passed++; }                                        \
        else { failed++; cout << "FAILED line " << __LINE__ << ": " #condition "\n"; } \
    } while (false)

static bool has(const string& text, const string& part) {
    return text.find(part) != string::npos;
}

// Registers a parcel, then lets Task 1 process it onto its route.
static void addParcel(IntakeModule& intake, const string& id, ParcelType type, int daysOld = 0) {
    Parcel p;
    p.parcelId        = id;
    p.recipientId     = "TP077828";
    p.recipientName   = "Test Student";
    p.deliveryCompany = "DHL";
    p.parcelType      = type;
    p.arrivalDateTime = shiftDays(currentDateTime(), -daysOld);
    string message;
    intake.registerParcel(p, message);
    intake.processNext();
}

// Creates a new database folder holding only the header line of each table.
static string freshDatabase() {
    static int count = 0;
    MAKE_DIR("resource_tests_db");
    string dir = "resource_tests_db/" + to_string(++count);
    MAKE_DIR(dir.c_str());
    const char* tables[][2] = {
        {"parcels.txt", "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested"},
        {"parcel_routes.txt", "parcel_id|route|queue_position"},
        {"service_requests.txt", "request_id|parcel_id|recipient_id|recipient_name|service_type|priority|request_datetime|creation_sequence|request_status|started_datetime|closed_datetime|outcome_reason"},
    };
    for (auto& table : tables) {
        ofstream out((dir + "/" + table[0]).c_str(), ios::trunc);
        out << table[1] << "\n";
    }
    remove((dir + "/intake.transaction").c_str());
    return dir;
}

static ParcelStatus statusOf(IntakeModule& intake, const string& id) {
    return intake.findParcel(id)->status;
}

static void testQueue() {
    CircularQueue<int, 3> q;
    int value = 0;
    CHECK(q.isEmpty() && !q.dequeue(value) && !q.peek(value));
    CHECK(q.enqueue(1) && q.enqueue(2) && q.enqueue(3));
    CHECK(q.isFull() && !q.enqueue(4));

    for (int i = 0; i < 10; i++) {              // wraps past the end of the array
        CHECK(q.dequeue(value) && value == i + 1);
        CHECK(q.enqueue(i + 4));
    }

    CircularQueue<int, 4> r;
    r.enqueue(10); r.enqueue(20); r.enqueue(30); r.enqueue(40);
    CHECK(r.remove(30) && !r.remove(99) && r.remove(10));
    r.dequeue(value); CHECK(value == 20);
    r.dequeue(value); CHECK(value == 40);
    CHECK(r.isEmpty());
}

static void testRegister() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    CHECK(module.registerResource(COLLECTION_COUNTER, "Block A", message));
    CHECK(module.findResource("CC-001") != nullptr);
    CHECK(module.registerResource(DELIVERY_PERSONNEL, "", message));
    CHECK(!module.registerResource(COLLECTION_COUNTER, "", message));
    CHECK(module.updateLocation("CC-001", "Block C", message));
    CHECK(!module.updateLocation("CC-999", "Block C", message));
    for (int i = 1; i < MAX_RESOURCES_PER_TYPE; i++)
        CHECK(module.registerResource(COLLECTION_COUNTER, "Block A", message));
    CHECK(!module.registerResource(COLLECTION_COUNTER, "Block A", message));
}

static void testFairRotation() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(COLLECTION_COUNTER, "Block A", message);

    for (int i = 0; i < 30; i++) {
        addParcel(intake, "PKG-" + to_string(1000 + i), STANDARD_PARCEL);
        CHECK(module.assignNext(ROUTE_COLLECTION, message));
        string expected = "CC-00" + to_string(i % 3 + 1);
        CHECK(has(message, expected));
        CHECK(module.complete(expected, message));
    }
    CHECK(module.findResource("CC-001")->transactions == 10);
    CHECK(module.findResource("CC-003")->transactions == 10);
}

static void testRoutes() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.loadSampleResources();

    addParcel(intake, "PKG-2001", STANDARD_PARCEL);
    addParcel(intake, "PKG-2002", LARGE_PARCEL);
    addParcel(intake, "PKG-2003", FRAGILE_PARCEL);
    addParcel(intake, "PKG-2004", STANDARD_PARCEL, 10);     // too old: returned

    CHECK(module.assignNext(ROUTE_COLLECTION, message));
    CHECK(module.complete("CC-001", message));
    CHECK(statusOf(intake, "PKG-2001") == COLLECTED);

    CHECK(module.assignNext(ROUTE_DELIVERY, message));
    CHECK(statusOf(intake, "PKG-2002") == OUT_FOR_DELIVERY);
    CHECK(module.complete("DP-001", message));
    CHECK(statusOf(intake, "PKG-2002") == COLLECTED);

    CHECK(module.assignNext(ROUTE_RETURN, message));
    CHECK(module.complete("DD-001", message));
    CHECK(statusOf(intake, "PKG-2004") == RETURNED);

    // Special handling, and then the parcel still needs a counter.
    CHECK(module.assignNext(ROUTE_SPECIAL_HANDLING, message));
    CHECK(module.complete("SH-001", message));
    CHECK(statusOf(intake, "PKG-2003") == READY_FOR_COLLECTION);
    CHECK(module.assignNext(ROUTE_COLLECTION, message) && has(message, "PKG-2003"));
    CHECK(module.findResource("CC-002")->current.parcelId == "PKG-2003");
}

static void testExceptions() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;

    CHECK(!module.assignNext(ROUTE_COLLECTION, message) && has(message, "No parcels"));

    addParcel(intake, "PKG-4001", STANDARD_PARCEL);
    CHECK(!module.assignNext(ROUTE_COLLECTION, message) && has(message, "in service"));
    CHECK(intake.laneCount(ROUTE_COLLECTION) == 1);         // not lost

    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(DELIVERY_PERSONNEL, "", message);

    CHECK(module.assignParcel("PKG-4001", "", "", message));
    CHECK(!module.assignParcel("PKG-4001", "", "", message) && has(message, "already assigned"));

    addParcel(intake, "PKG-4002", STANDARD_PARCEL);
    CHECK(!module.assignNext(ROUTE_COLLECTION, message) && has(message, "occupied"));
    CHECK(!module.assignParcel("PKG-9999", "", "", message) && has(message, "not found"));
    CHECK(!module.assignParcel("PKG-4002", "", "CC-999", message) && has(message, "not found"));
    CHECK(!module.assignParcel("PKG-4002", "", "CC-001", message) && has(message, "Occupied"));
    CHECK(!module.assignParcel("PKG-4002", "", "DP-001", message) && has(message, "cannot handle"));

    CHECK(module.changeStatus("DP-001", RES_MAINTENANCE, message));
    addParcel(intake, "PKG-4003", LARGE_PARCEL);
    CHECK(!module.assignParcel("PKG-4003", "", "DP-001", message) && has(message, "Maintenance"));
    CHECK(!module.assignNext(ROUTE_DELIVERY, message) && has(message, "in service"));

    CHECK(!module.release("CC-999", message));
    CHECK(!module.release("DP-001", message));
    CHECK(!module.complete("DP-001", message));
    CHECK(!module.changeStatus("CC-999", RES_UNAVAILABLE, message));
    CHECK(!module.changeStatus("DP-001", RES_MAINTENANCE, message));
    CHECK(!module.changeStatus("DP-001", RES_OCCUPIED, message));
    CHECK(!module.changeStatus("CC-001", RES_AVAILABLE, message));

    CHECK(!module.assign("PKG-4003", "", ROUTE_HOLD, "", message));
}

static void testFailureDuringJob() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.registerResource(DELIVERY_PERSONNEL, "", message);
    module.registerResource(DELIVERY_PERSONNEL, "", message);

    // Another courier is free: the parcel moves straight away.
    addParcel(intake, "PKG-5001", LARGE_PARCEL);
    CHECK(module.assignNext(ROUTE_DELIVERY, message));
    CHECK(module.changeStatus("DP-001", RES_UNAVAILABLE, message));
    CHECK(module.findResource("DP-001")->current.parcelId.empty());
    CHECK(module.findResource("DP-002")->current.parcelId == "PKG-5001");
    CHECK(statusOf(intake, "PKG-5001") == OUT_FOR_DELIVERY);

    // None is free: it waits, and goes before newer parcels when a courier returns.
    CHECK(module.changeStatus("DP-002", RES_MAINTENANCE, message));
    addParcel(intake, "PKG-5002", LARGE_PARCEL);
    CHECK(module.changeStatus("DP-002", RES_AVAILABLE, message));
    CHECK(module.assignNext(ROUTE_DELIVERY, message) && has(message, "PKG-5001"));
    CHECK(module.complete("DP-002", message));
    CHECK(statusOf(intake, "PKG-5001") == COLLECTED);
    CHECK(module.findResource("DP-001")->transactions == 0);
    CHECK(module.findResource("DP-002")->transactions == 1);
}

static void testReleaseAndRequests() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(COLLECTION_COUNTER, "Block A", message);

    addParcel(intake, "PKG-6001", STANDARD_PARCEL);
    addParcel(intake, "PKG-6002", STANDARD_PARCEL);

    CHECK(module.assign("PKG-6001", "REQ-1", ROUTE_COLLECTION, "", message));
    CHECK(!module.assign("PKG-6002", "REQ-1", ROUTE_COLLECTION, "", message));   // duplicate request

    CHECK(module.release("CC-001", message));
    CHECK(module.findResource("CC-001")->status == RES_AVAILABLE);
    CHECK(module.findResource("CC-001")->transactions == 0);

    // The released parcel goes first and keeps its request.
    CHECK(module.assignNext(ROUTE_COLLECTION, message) && has(message, "PKG-6001"));
    CHECK(module.findResource("CC-002")->current.requestId == "REQ-1");
}

static void testChangesFromTask1() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(COLLECTION_COUNTER, "Block A", message);

    addParcel(intake, "PKG-7001", STANDARD_PARCEL);
    addParcel(intake, "PKG-7002", STANDARD_PARCEL);
    CHECK(module.assignNext(ROUTE_COLLECTION, message));
    CHECK(module.assignNext(ROUTE_COLLECTION, message));

    CHECK(intake.updateParcelStatus("PKG-7001", MISSING, message));
    CHECK(intake.updateParcelStatus("PKG-7002", COLLECTED, message));
    CHECK(intake.removeParcel("PKG-7002", message));
    CHECK(module.sync() == 2);
    CHECK(module.sync() == 0);
    CHECK(module.findResource("CC-001")->status == RES_AVAILABLE);
    CHECK(module.findResource("CC-002")->status == RES_AVAILABLE);
    CHECK(module.findResource("CC-001")->transactions == 0);
}

static void testAssignFromMiddleOfLane() {
    IntakeModule intake(freshDatabase());
    ResourceModule module(intake);
    string message;
    module.registerResource(COLLECTION_COUNTER, "Block A", message);
    module.registerResource(COLLECTION_COUNTER, "Block A", message);

    addParcel(intake, "PKG-8001", STANDARD_PARCEL);
    addParcel(intake, "PKG-8002", STANDARD_PARCEL);
    CHECK(module.assignParcel("PKG-8002", "", "", message));
    CHECK(module.assignNext(ROUTE_COLLECTION, message) && has(message, "PKG-8001"));

    // Its old lane entry must not be handed out a second time.
    CHECK(!module.assignNext(ROUTE_COLLECTION, message) && has(message, "No parcels"));
}

int main() {
    testQueue();
    testRegister();
    testFairRotation();
    testRoutes();
    testExceptions();
    testFailureDuringJob();
    testReleaseAndRequests();
    testChangesFromTask1();
    testAssignFromMiddleOfLane();

    cout << "Passed: " << passed << "   Failed: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
