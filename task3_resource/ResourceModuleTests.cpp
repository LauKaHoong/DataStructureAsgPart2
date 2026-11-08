// ResourceModuleTests.cpp
// Task 3 - Automatic tests. This is a separate program with its own main().
// The tests drive the real Task 1 and Task 2 modules, connected to Task 3 the same way
// main.cpp connects them.
//
// Build from the project folder (PowerShell):
//   $t2 = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
//   g++ -std=c++11 -Wall -Wextra -Ishared -Itask1_intake -Itask3_resource
//       task3_resource/ResourceModuleTests.cpp task3_resource/ResourceModule.cpp
//       task1_intake/IntakeModule.cpp @t2 -o resource_tests
//
// Each test gets its own empty database under resource_tests_db/, so the tests
// never read or change the real Database folder.

#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(path) _mkdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIR(path) mkdir(path, 0755)
#endif
#include "DateTimeUtil.hpp"
#include "ResourceLink.hpp"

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

static const char* RESOURCE_HEADER =
    "resource_id|resource_type|location|resource_status|current_request_id|transactions_handled";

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
        {"resources.txt", RESOURCE_HEADER},
    };
    for (auto& table : tables) {
        ofstream out((dir + "/" + table[0]).c_str(), ios::trunc);
        out << table[1] << "\n";
    }
    remove((dir + "/intake.transaction").c_str());
    return dir;
}

// The three modules, wired together as in main.cpp.
struct System {
    IntakeModule   intake;
    ServiceModule  services;
    ResourceModule resources;
    explicit System(const string& dir) : intake(dir), services(intake), resources(intake) {
        connectServiceAndResources(services, resources);
    }
};

// Registers a parcel, then lets Task 1 process it onto its route.
static void addParcel(System& s, const string& id, ParcelType type, int daysOld = 0) {
    Parcel p;
    p.parcelId        = id;
    p.recipientId     = "TP077828";
    p.recipientName   = "Test Student";
    p.deliveryCompany = "DHL";
    p.parcelType      = type;
    p.arrivalDateTime = shiftDays(currentDateTime(), -daysOld);
    string message;
    s.intake.registerParcel(p, message);
    s.intake.processNext();
}

// Task 2 creates a request for the front parcel of a route. Returns its ID, or "".
static string request(System& s, ParcelRoute route) {
    string message;
    if (!s.services.createFromRoute(route, message)) return "";
    size_t start = message.find("REQ-");
    return message.substr(start, message.find(':') - start);
}

static bool start(System& s, string& message) { return s.services.startNext(true, message); }

static bool finish(System& s, const string& requestId, string& message) {
    return s.services.completeRequest(requestId, "TP077828", message);
}

static RequestStatus requestStatus(System& s, const string& requestId) {
    return s.services.findRequest(requestId)->status;
}

static string holderOf(System& s, const string& requestId) {
    const Resource* r = s.resources.findByRequest(requestId);
    return r == nullptr ? "" : r->resourceId;
}

// ================================================================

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
    CHECK(q.find(12, value) && value == 12 && !q.find(99, value));
    int sum = 0;
    q.forEach([&](int item) { sum += item; });
    CHECK(sum == 11 + 12 + 13 && q.size() == 3);

    CircularQueue<int, 4> r;
    r.enqueue(10); r.enqueue(20); r.enqueue(30); r.enqueue(40);
    CHECK(r.remove(30) && !r.remove(99) && r.remove(10));
    r.dequeue(value); CHECK(value == 20);
    r.dequeue(value); CHECK(value == 40);
    CHECK(r.isEmpty());
}

static void testRegister() {
    string dir = freshDatabase();
    {
        System s(dir);
        string message;
        CHECK(s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
        CHECK(s.resources.findResource("CC-001") != nullptr);
        CHECK(s.resources.registerResource(DELIVERY_PERSONNEL, "", message));
        CHECK(s.resources.findResource("DP-001")->location == "Mobile");
        CHECK(!s.resources.registerResource(COLLECTION_COUNTER, "", message));
        CHECK(!s.resources.registerResource(COLLECTION_COUNTER, "A|B", message));
        CHECK(s.resources.updateLocation("CC-001", "Block C", message));
        CHECK(!s.resources.updateLocation("CC-999", "Block C", message));
        for (int i = 1; i < MAX_RESOURCES_PER_TYPE; i++)
            CHECK(s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
        CHECK(!s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
    }
    // Everything was saved, and numbering carries on after a restart.
    System s(dir);
    string message;
    CHECK(s.resources.findResource("CC-001")->location == "Block C");
    CHECK(s.resources.findResource("CC-020") != nullptr);
    CHECK(!s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
    CHECK(s.resources.registerResource(DELIVERY_PERSONNEL, "", message) && has(message, "DP-002"));
}

static void testFairRotation() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);

    for (int i = 0; i < 30; i++) {
        addParcel(s, "PKG-" + to_string(1000 + i), STANDARD_PARCEL);
        string id = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message));
        string expected = "CC-00" + to_string(i % 3 + 1);
        CHECK(has(message, expected));
        CHECK(holderOf(s, id) == expected);
        CHECK(finish(s, id, message));
        CHECK(holderOf(s, id).empty());
    }
    CHECK(s.resources.findResource("CC-001")->transactions == 10);
    CHECK(s.resources.findResource("CC-003")->transactions == 10);
}

static void testRoutes() {
    System s(freshDatabase());
    string message;
    s.resources.loadSampleResources();

    addParcel(s, "PKG-2001", STANDARD_PARCEL);
    addParcel(s, "PKG-2002", LARGE_PARCEL);
    addParcel(s, "PKG-2003", FRAGILE_PARCEL);
    addParcel(s, "PKG-2004", STANDARD_PARCEL, 10);     // too old: returned

    string collect = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, collect) == "CC-001");
    CHECK(finish(s, collect, message));
    CHECK(s.intake.findParcel("PKG-2001")->status == COLLECTED);

    // A delivery person is used before a delivery desk.
    string deliver = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, deliver) == "DP-001");
    CHECK(s.intake.findParcel("PKG-2002")->status == OUT_FOR_DELIVERY);
    CHECK(finish(s, deliver, message));
    CHECK(s.resources.findResource("DP-001")->transactions == 1);

    string giveBack = request(s, ROUTE_RETURN);
    CHECK(start(s, message) && holderOf(s, giveBack) == "DD-001");
    CHECK(finish(s, giveBack, message));
    CHECK(s.intake.findParcel("PKG-2004")->status == RETURNED);

    // Special handling, then Task 2 queues the parcel for collection; the counter that
    // has been idle longest (CC-002, since CC-001 went to the rear) serves it.
    string special = request(s, ROUTE_SPECIAL_HANDLING);
    CHECK(start(s, message) && holderOf(s, special) == "SH-001");
    CHECK(finish(s, special, message));
    CHECK(s.intake.findParcel("PKG-2003")->status == READY_FOR_COLLECTION);
    string again = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, again) == "CC-002");
    CHECK(s.resources.findResource("CC-002")->current.parcelId == "PKG-2003");
}

static void testNoResource() {
    System s(freshDatabase());
    string message;

    addParcel(s, "PKG-3001", STANDARD_PARCEL);
    string first = request(s, ROUTE_COLLECTION);
    CHECK(!start(s, message) && has(message, "in service") && has(message, "Pending"));
    CHECK(requestStatus(s, first) == RequestStatus::PENDING);

    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
    CHECK(start(s, message) && has(message, "CC-001"));
    CHECK(requestStatus(s, first) == RequestStatus::PROCESSING);

    addParcel(s, "PKG-3002", STANDARD_PARCEL);
    string second = request(s, ROUTE_COLLECTION);
    CHECK(!start(s, message) && has(message, "occupied"));
    CHECK(requestStatus(s, second) == RequestStatus::PENDING);

    // Direct calls: duplicate request, duplicate parcel, Hold route, missing IDs.
    CHECK(!s.resources.assignRequest(first, "PKG-3001", ROUTE_COLLECTION, message) && has(message, "already assigned"));
    CHECK(!s.resources.assignRequest("REQ-9999", "PKG-3001", ROUTE_COLLECTION, message) && has(message, "already assigned"));
    CHECK(!s.resources.assignRequest("REQ-9999", "PKG-3002", ROUTE_HOLD, message) && has(message, "cannot be given"));
    CHECK(!s.resources.assignRequest("", "PKG-3002", ROUTE_COLLECTION, message));
}

static void testCancelAndFailedDelivery() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);

    addParcel(s, "PKG-4001", LARGE_PARCEL);
    string id = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, id) == "DP-001");
    CHECK(s.services.cancelRequest(id, "Recipient asked to wait", message));
    CHECK(holderOf(s, id).empty());
    CHECK(s.resources.findResource("DP-001")->status == RES_AVAILABLE);
    CHECK(s.resources.findResource("DP-001")->transactions == 0);

    // The cancelled parcel is back in the delivery lane: try again and fail the delivery.
    string retry = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, retry) == "DP-001");
    CHECK(s.services.recordFailedDelivery(retry, "Nobody at the hostel", message));
    CHECK(s.resources.findResource("DP-001")->status == RES_AVAILABLE);
    CHECK(s.resources.findResource("DP-001")->transactions == 0);
}

static void testReleaseAndWaiting() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);

    addParcel(s, "PKG-6001", STANDARD_PARCEL);
    string a = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, a) == "CC-001");
    addParcel(s, "PKG-6002", STANDARD_PARCEL);
    string b = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, b) == "CC-002");

    CHECK(s.resources.release("CC-001", message));
    CHECK(s.resources.findResource("CC-001")->status == RES_AVAILABLE);
    CHECK(s.resources.findResource("CC-001")->transactions == 0);
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 1);
    CHECK(requestStatus(s, a) == RequestStatus::PROCESSING);     // still in progress

    // While it waits, its request ID and parcel cannot be handed out again.
    CHECK(!s.resources.assignRequest(a, "PKG-7777", ROUTE_COLLECTION, message) && has(message, "waiting"));
    CHECK(!s.resources.assignRequest("REQ-7777", "PKG-6001", ROUTE_COLLECTION, message) && has(message, "waiting"));

    // A new request does not jump ahead of it.
    addParcel(s, "PKG-6003", STANDARD_PARCEL);
    string c = request(s, ROUTE_COLLECTION);
    CHECK(!start(s, message) && has(message, "Assign them first"));
    CHECK(requestStatus(s, c) == RequestStatus::PENDING);

    // Staff choose the resource: bad choices are refused.
    CHECK(!s.resources.assignWaiting(a, "CC-999", message) && has(message, "not found"));
    CHECK(!s.resources.assignWaiting(a, "CC-002", message) && has(message, "Occupied"));
    CHECK(s.resources.changeStatus("CC-001", RES_MAINTENANCE, message));
    CHECK(!s.resources.assignWaiting(a, "CC-001", message) && has(message, "Maintenance"));
    CHECK(!s.resources.assignWaiting(c, "", message) && has(message, "not waiting"));
    CHECK(!s.resources.assignWaiting(b, "", message) && has(message, "already assigned"));
    CHECK(s.resources.changeStatus("CC-001", RES_AVAILABLE, message));
    CHECK(s.resources.assignWaiting(a, "CC-001", message));
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 0);

    // Completing a request that is waiting just takes it off the line.
    CHECK(s.resources.release("CC-002", message));
    CHECK(finish(s, b, message) && has(message, "waiting line"));
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 0);
    CHECK(start(s, message) && holderOf(s, c) == "CC-002");
}

static void testFailureDuringJob() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);

    // Another courier is free: the request moves straight away.
    addParcel(s, "PKG-5001", LARGE_PARCEL);
    string id = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, id) == "DP-001");
    CHECK(s.resources.changeStatus("DP-001", RES_UNAVAILABLE, message));
    CHECK(s.resources.findResource("DP-001")->current.requestId.empty());
    CHECK(holderOf(s, id) == "DP-002");

    // None is free: it waits until a courier returns.
    CHECK(s.resources.changeStatus("DP-002", RES_MAINTENANCE, message) && has(message, "waits"));
    CHECK(s.resources.waitingCount(ROUTE_DELIVERY) == 1);
    CHECK(s.resources.changeStatus("DP-002", RES_AVAILABLE, message));
    CHECK(s.resources.assignNextWaiting(ROUTE_DELIVERY, message) && holderOf(s, id) == "DP-002");
    CHECK(finish(s, id, message));
    CHECK(s.intake.findParcel("PKG-5001")->status == COLLECTED);
    CHECK(s.resources.findResource("DP-001")->transactions == 0);
    CHECK(s.resources.findResource("DP-002")->transactions == 1);
    CHECK(!s.resources.assignNextWaiting(ROUTE_DELIVERY, message) && has(message, "No requests"));
}

static void testExceptions() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);
    addParcel(s, "PKG-8001", STANDARD_PARCEL);
    request(s, ROUTE_COLLECTION);
    start(s, message);

    CHECK(!s.resources.release("CC-999", message) && has(message, "not found"));
    CHECK(!s.resources.release("DP-001", message) && has(message, "nothing to release"));
    CHECK(!s.resources.changeStatus("CC-999", RES_UNAVAILABLE, message));
    CHECK(s.resources.changeStatus("DP-001", RES_MAINTENANCE, message));
    CHECK(!s.resources.changeStatus("DP-001", RES_MAINTENANCE, message) && has(message, "already"));
    CHECK(!s.resources.changeStatus("DP-001", RES_OCCUPIED, message));
    CHECK(!s.resources.changeStatus("CC-001", RES_AVAILABLE, message) && has(message, "has a request"));
    CHECK(!s.resources.assignNextWaiting(ROUTE_HOLD, message));
}

static void testRestart() {
    string dir = freshDatabase();
    string a, b, c;
    {
        System s(dir);
        string message;
        s.resources.loadSampleResources();
        addParcel(s, "PKG-9001", STANDARD_PARCEL);
        addParcel(s, "PKG-9002", LARGE_PARCEL);
        addParcel(s, "PKG-9003", STANDARD_PARCEL);
        a = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message) && holderOf(s, a) == "CC-001");
        CHECK(finish(s, a, message));                               // CC-001 handled 1
        b = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message) && holderOf(s, b) == "CC-002");
        c = request(s, ROUTE_DELIVERY);
        CHECK(start(s, message) && holderOf(s, c) == "DP-001");
        CHECK(s.resources.release("DP-001", message));              // c waits
        CHECK(s.resources.changeStatus("CC-003", RES_MAINTENANCE, message));
    }
    {
        System s(dir);
        string message;
        CHECK(s.resources.findResource("CC-001")->transactions == 1);
        CHECK(holderOf(s, b) == "CC-002");
        CHECK(s.resources.findResource("CC-002")->current.parcelId == "PKG-9003");
        CHECK(s.resources.findResource("CC-003")->status == RES_MAINTENANCE);
        CHECK(s.resources.waitingCount(ROUTE_DELIVERY) == 1);
        CHECK(s.resources.assignNextWaiting(ROUTE_DELIVERY, message));
        CHECK(finish(s, b, message) && s.resources.findResource("CC-002")->transactions == 1);
    }

    // A saved resource whose request is no longer in progress is freed on loading.
    {
        ofstream out((dir + "/resources.txt").c_str(), ios::app);
        out << "SH-002|SPECIAL_HANDLING_COUNTER|Room 2|OCCUPIED|REQ-9999|4\n";
    }
    {
        System s(dir);
        CHECK(s.resources.findResource("SH-002")->status == RES_AVAILABLE);
        CHECK(s.resources.findResource("SH-002")->transactions == 4);
    }

    // A broken file stops loading, like Task 1's files do.
    {
        ofstream out((dir + "/resources.txt").c_str(), ios::app);
        out << "XX-001|COLLECTION_COUNTER|Block A|AVAILABLE||0\n";
    }
    bool threw = false;
    try { System s(dir); } catch (const runtime_error&) { threw = true; }
    CHECK(threw);
}

int main() {
    testQueue();
    testRegister();
    testFairRotation();
    testRoutes();
    testNoResource();
    testCancelAndFailedDelivery();
    testReleaseAndWaiting();
    testFailureDuringJob();
    testExceptions();
    testRestart();

    cout << "Passed: " << passed << "   Failed: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
