#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <sstream>
#ifdef _WIN32
#include <direct.h>
#define MAKE_DIR(path) _mkdir(path)
#define REMOVE_DIR(path) _rmdir(path)
#else
#include <sys/stat.h>
#define MAKE_DIR(path) mkdir(path, 0755)
#include <unistd.h>
#define REMOVE_DIR(path) rmdir(path)
#endif
#include "DateTimeUtil.hpp"
#include "ResourceLink.hpp"

using namespace std;

static int passed = 0;
static int failed = 0;

#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (condition) {                                                                           \
            passed++;                                                                              \
        } else {                                                                                   \
            failed++;                                                                              \
            cout << "FAILED line " << __LINE__ << ": " #condition "\n";                            \
        }                                                                                          \
    } while (false)

// Check whether text contains a phrase.
static bool has(const string& text, const string& part) {
    return text.find(part) != string::npos;
}

static const char* RESOURCE_HEADER =
    "resource_id|resource_type|location|resource_status|current_request_id|transactions_handled";

// Create an empty database for a test.
static string freshDatabase() {
    static int count = 0;
    MAKE_DIR("resource_tests_db");
    string dir = "resource_tests_db/" + to_string(++count);
    MAKE_DIR(dir.c_str());
    const char* tables[][2] = {
        {"parcels.txt",
         "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested"},
        {"parcel_routes.txt", "parcel_id|route|queue_position"},
        {"service_requests.txt",
         "request_id|parcel_id|recipient_id|recipient_name|service_type|priority|request_datetime|creation_sequence|request_status|started_datetime|closed_datetime|outcome_reason"},
        {"resources.txt", RESOURCE_HEADER},
    };
    for (auto& table : tables) {
        ofstream out((dir + "/" + table[0]).c_str(), ios::trunc);
        out << table[1] << "\n";
    }
    remove((dir + "/intake.transaction").c_str());
    return dir;
}

struct System {
    IntakeModule intake;
    ServiceModule services;
    ResourceModule resources;

    // Connect the three modules for testing.
    explicit System(const string& dir) : intake(dir), services(intake), resources(intake) {
        connectServiceAndResources(services, resources);
    }
};

// Register and route a test parcel.
static void addParcel(System& s, const string& id, ParcelType type, int daysOld = 0) {
    Parcel p;
    p.parcelId = id;
    p.recipientId = "TP077828";
    p.recipientName = "Test Student";
    p.deliveryCompany = "DHL";
    p.parcelType = type;
    p.arrivalDateTime = shiftDays(currentDateTime(), -daysOld);
    string message;
    s.intake.registerParcel(p, message);
    s.intake.processNext();
}

// Create a service request for a test parcel.
static string request(System& s, ParcelRoute route) {
    string message;
    if (!s.services.createFromRoute(route, message))
        return "";
    size_t start = message.find("REQ-");
    return message.substr(start, message.find(':') - start);
}

// Start the next test request.
static bool start(System& s, string& message) {
    return s.services.startNext(true, message);
}

// Complete a test request.
static bool finish(System& s, const string& requestId, string& message) {
    return s.services.completeRequest(requestId, "TP077828", message);
}

// Get a test request's status.
static RequestStatus requestStatus(System& s, const string& requestId) {
    return s.services.findRequest(requestId)->status;
}

// Get the resource assigned to a test request.
static string holderOf(System& s, const string& requestId) {
    const Resource* r = s.resources.findByRequest(requestId);
    return r == nullptr ? "" : r->resourceId;
}

// Test queue.
static void testQueue() {
    CircularQueue<int, 3> q;
    int value = 0;
    CHECK(q.isEmpty() && !q.dequeue(value) && !q.peek(value));
    CHECK(q.enqueue(1) && q.enqueue(2) && q.enqueue(3));
    CHECK(q.isFull() && !q.enqueue(4));

    for (int i = 0; i < 10; i++) {
        CHECK(q.dequeue(value) && value == i + 1);
        CHECK(q.enqueue(i + 4));
    }
    CHECK(q.find(12, value) && value == 12 && !q.find(99, value));
    int sum = 0;
    q.forEach([&](int item) { sum += item; });
    CHECK(sum == 11 + 12 + 13 && q.size() == 3);

    CircularQueue<int, 4> r;
    r.enqueue(10);
    r.enqueue(20);
    r.enqueue(30);
    r.enqueue(40);
    CHECK(r.remove(30) && !r.remove(99) && r.remove(10));
    r.dequeue(value);
    CHECK(value == 20);
    r.dequeue(value);
    CHECK(value == 40);
    CHECK(r.isEmpty());
}

// Test register.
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

    System s(dir);
    string message;
    CHECK(s.resources.findResource("CC-001")->location == "Block C");
    CHECK(s.resources.findResource("CC-020") != nullptr);
    CHECK(!s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
    CHECK(s.resources.registerResource(DELIVERY_PERSONNEL, "", message) && has(message, "DP-002"));
}

// Test fair rotation.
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

// Test routes.
static void testRoutes() {
    System s(freshDatabase());
    string message;
    s.resources.loadSampleResources();

    addParcel(s, "PKG-2001", STANDARD_PARCEL);
    addParcel(s, "PKG-2002", LARGE_PARCEL);
    addParcel(s, "PKG-2003", FRAGILE_PARCEL);
    addParcel(s, "PKG-2004", STANDARD_PARCEL, 10);

    string collect = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, collect) == "CC-001");
    CHECK(finish(s, collect, message));
    CHECK(s.intake.findParcel("PKG-2001")->status == COLLECTED);

    string deliver = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, deliver) == "DP-001");
    CHECK(s.intake.findParcel("PKG-2002")->status == OUT_FOR_DELIVERY);
    CHECK(finish(s, deliver, message));
    CHECK(s.resources.findResource("DP-001")->transactions == 1);

    string giveBack = request(s, ROUTE_RETURN);
    CHECK(start(s, message) && holderOf(s, giveBack) == "DD-001");
    CHECK(finish(s, giveBack, message));
    CHECK(s.intake.findParcel("PKG-2004")->status == RETURNED);

    string special = request(s, ROUTE_SPECIAL_HANDLING);
    CHECK(start(s, message) && holderOf(s, special) == "SH-001");
    CHECK(finish(s, special, message));
    CHECK(s.intake.findParcel("PKG-2003")->status == READY_FOR_COLLECTION);
    string again = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, again) == "CC-002");
    CHECK(s.resources.findResource("CC-002")->current.parcelId == "PKG-2003");
}

// Test no resource.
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

    CHECK(!s.resources.assignRequest(first, "PKG-3001", ROUTE_COLLECTION, message) &&
          has(message, "already assigned"));
    CHECK(!s.resources.assignRequest("REQ-9999", "PKG-3001", ROUTE_COLLECTION, message) &&
          has(message, "already assigned"));
    CHECK(!s.resources.assignRequest("REQ-9999", "PKG-3002", ROUTE_HOLD, message) &&
          has(message, "cannot be given"));
    CHECK(!s.resources.assignRequest("", "PKG-3002", ROUTE_COLLECTION, message));
}

// Test cancel and failed delivery.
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

    string retry = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, retry) == "DP-001");
    CHECK(s.services.recordFailedDelivery(retry, "Nobody at the hostel", message));
    CHECK(s.resources.findResource("DP-001")->status == RES_AVAILABLE);
    CHECK(s.resources.findResource("DP-001")->transactions == 0);
    CHECK(s.services.createRedelivery("PKG-4001", message));
    string redelivery = s.services.peekNext()->requestId;
    CHECK(start(s, message) && holderOf(s, redelivery) == "DP-001");
    CHECK(!s.services.completeRequest(redelivery, "TP999999", message));
    CHECK(holderOf(s, redelivery) == "DP-001" &&
          s.resources.findResource("DP-001")->transactions == 0);
    CHECK(finish(s, redelivery, message));
    CHECK(s.intake.findParcel("PKG-4001")->status == COLLECTED);
    CHECK(s.resources.findResource("DP-001")->transactions == 1);
    CHECK(!finish(s, redelivery, message));
    CHECK(!s.services.cancelRequest(redelivery, "Again", message));
}

// Test release and waiting.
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
    CHECK(requestStatus(s, a) == RequestStatus::PROCESSING);

    CHECK(!s.resources.assignRequest(a, "PKG-7777", ROUTE_COLLECTION, message) &&
          has(message, "waiting"));
    CHECK(!s.resources.assignRequest("REQ-7777", "PKG-6001", ROUTE_COLLECTION, message) &&
          has(message, "waiting"));

    addParcel(s, "PKG-6003", STANDARD_PARCEL);
    string c = request(s, ROUTE_COLLECTION);
    CHECK(!start(s, message) && has(message, "Assign them first"));
    CHECK(requestStatus(s, c) == RequestStatus::PENDING);

    CHECK(!s.resources.assignWaiting(a, "CC-999", message) && has(message, "not found"));
    CHECK(!s.resources.assignWaiting(a, "CC-002", message) && has(message, "Occupied"));
    CHECK(s.resources.changeStatus("CC-001", RES_MAINTENANCE, message));
    CHECK(!s.resources.assignWaiting(a, "CC-001", message) && has(message, "Maintenance"));
    CHECK(!s.resources.assignWaiting(c, "", message) && has(message, "not waiting"));
    CHECK(!s.resources.assignWaiting(b, "", message) && has(message, "already assigned"));
    CHECK(s.resources.changeStatus("CC-001", RES_AVAILABLE, message));
    CHECK(s.resources.assignWaiting(a, "CC-001", message));
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 0);

    CHECK(s.resources.release("CC-002", message));
    CHECK(!finish(s, b, message) && has(message, "Reassign"));
    CHECK(requestStatus(s, b) == RequestStatus::PROCESSING);
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 1);
    CHECK(s.resources.findResource("CC-002")->transactions == 0);
    CHECK(s.resources.assignWaiting(b, "CC-002", message));
    CHECK(finish(s, b, message));
    CHECK(s.resources.findResource("CC-002")->transactions == 1);
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 0);
    CHECK(start(s, message) && holderOf(s, c) == "CC-002");
    CHECK(s.resources.release("CC-002", message));
    CHECK(s.services.cancelRequest(c, "Reschedule while waiting", message));
    CHECK(s.resources.waitingCount(ROUTE_COLLECTION) == 0);
    CHECK(s.resources.findResource("CC-002")->transactions == 1);
    CHECK(s.intake.laneCount(ROUTE_COLLECTION) == 1);
}

// Test failure during job.
static void testFailureDuringJob() {
    System s(freshDatabase());
    string message;
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);
    s.resources.registerResource(DELIVERY_PERSONNEL, "", message);

    addParcel(s, "PKG-5001", LARGE_PARCEL);
    string id = request(s, ROUTE_DELIVERY);
    CHECK(start(s, message) && holderOf(s, id) == "DP-001");
    CHECK(s.resources.changeStatus("DP-001", RES_UNAVAILABLE, message));
    CHECK(s.resources.findResource("DP-001")->current.requestId.empty());
    CHECK(holderOf(s, id) == "DP-002");

    CHECK(s.resources.changeStatus("DP-002", RES_MAINTENANCE, message) && has(message, "waits"));
    CHECK(s.resources.waitingCount(ROUTE_DELIVERY) == 1);
    CHECK(!finish(s, id, message) && has(message, "Reassign"));
    CHECK(requestStatus(s, id) == RequestStatus::PROCESSING);
    CHECK(s.intake.findParcel("PKG-5001")->status == OUT_FOR_DELIVERY);
    CHECK(s.resources.changeStatus("DP-002", RES_AVAILABLE, message));
    CHECK(s.resources.assignNextWaiting(ROUTE_DELIVERY, message) && holderOf(s, id) == "DP-002");
    CHECK(finish(s, id, message));
    CHECK(s.intake.findParcel("PKG-5001")->status == COLLECTED);
    CHECK(s.resources.findResource("DP-001")->transactions == 0);
    CHECK(s.resources.findResource("DP-002")->transactions == 1);
    CHECK(!s.resources.assignNextWaiting(ROUTE_DELIVERY, message) && has(message, "No requests"));
}

// Test exceptions.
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
    CHECK(!s.resources.changeStatus("CC-001", RES_AVAILABLE, message) &&
          has(message, "has a request"));
    CHECK(!s.resources.assignNextWaiting(ROUTE_HOLD, message));
}

// Test restart.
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
        CHECK(finish(s, a, message));
        b = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message) && holderOf(s, b) == "CC-002");
        c = request(s, ROUTE_DELIVERY);
        CHECK(start(s, message) && holderOf(s, c) == "DP-001");
        CHECK(s.resources.release("DP-001", message));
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

    {
        ofstream out((dir + "/resources.txt").c_str(), ios::app);
        out << "SH-002|SPECIAL_HANDLING_COUNTER|Room 2|OCCUPIED|REQ-9999|4\n";
    }
    {
        System s(dir);
        CHECK(s.resources.findResource("SH-002")->status == RES_AVAILABLE);
        CHECK(s.resources.findResource("SH-002")->transactions == 4);
    }

    {
        ofstream out((dir + "/resources.txt").c_str(), ios::app);
        out << "XX-001|COLLECTION_COUNTER|Block A|AVAILABLE||0\n";
    }
    bool threw = false;
    try {
        System s(dir);
    } catch (const runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

// Read a test file.
static string readFile(const string& path) {
    ifstream in(path.c_str(), ios::binary);
    if (!in)
        throw runtime_error("Cannot read test file: " + path);
    ostringstream text;
    text << in.rdbuf();
    return text.str();
}

// Write a test file.
static void writeFile(const string& path, const string& text) {
    ofstream out(path.c_str(), ios::binary);
    out << text;
    out.close();
    if (!out)
        throw runtime_error("Cannot write test file: " + path);
}

// Test future arrival.
static void testFutureArrival() {
    string dir = freshDatabase(), message;
    System s(dir);
    Parcel p;
    p.parcelId = "FUTURE-01";
    p.recipientId = "TP077828";
    p.recipientName = "Test Student";
    p.deliveryCompany = "DHL";
    p.arrivalDateTime = shiftDays(currentDateTime(), 1);
    string before = readFile(dir + "/parcels.txt");
    CHECK(s.intake.registerParcel(p, message) == IntakeModule::REGISTER_INVALID &&
          has(message, "future"));
    CHECK(s.intake.totalParcels() == 0 && s.intake.pendingCount() == 0);
    CHECK(readFile(dir + "/parcels.txt") == before);
    p.arrivalDateTime = currentDateTime();
    CHECK(s.intake.registerParcel(p, message) == IntakeModule::REGISTER_OK);
    before = readFile(dir + "/parcels.txt");
    p.arrivalDateTime = shiftDays(currentDateTime(), 1);
    CHECK(!s.intake.updateParcelDetails(p, message) && has(message, "future"));
    CHECK(readFile(dir + "/parcels.txt") == before);
    CHECK(!s.intake.processNext("invalid").processed);
    CHECK(!s.intake.processNext(shiftDays(currentDateTime(), -1)).processed);
    CHECK(s.intake.pendingCount() == 1 && s.intake.findParcel(p.parcelId)->status == PENDING);
    CHECK(s.intake.processNext().route == ROUTE_COLLECTION);
    CHECK(!request(s, ROUTE_COLLECTION).empty());
}

// Test rotation restart.
static void testRotationRestart() {
    string dir = freshDatabase(), message;
    {
        System s(dir);
        CHECK(s.resources.registerResource(COLLECTION_COUNTER, "Block A", message));
        CHECK(s.resources.registerResource(COLLECTION_COUNTER, "Block B", message));
        addParcel(s, "ROTATE-01", STANDARD_PARCEL);
        string id = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message) && holderOf(s, id) == "CC-001");
        CHECK(finish(s, id, message));
    }
    {
        System s(dir);
        addParcel(s, "ROTATE-02", STANDARD_PARCEL);
        string id = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message) && holderOf(s, id) == "CC-002");
        CHECK(finish(s, id, message));
    }
    System s(dir);
    addParcel(s, "ROTATE-03", STANDARD_PARCEL);
    string id = request(s, ROUTE_COLLECTION);
    CHECK(start(s, message) && holderOf(s, id) == "CC-001");
}

// Test invalid saved assignments.
static void testInvalidSavedAssignments() {
    for (int duplicate = 0; duplicate < 2; ++duplicate) {
        string dir = freshDatabase(), id, message;
        {
            System s(dir);
            s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
            addParcel(s, "ASSIGN-01", STANDARD_PARCEL);
            id = request(s, ROUTE_COLLECTION);
            CHECK(start(s, message));
        }
        string rows = duplicate
                          ? "CC-001|COLLECTION_COUNTER|Block A|OCCUPIED|" + id +
                                "|0\nCC-002|COLLECTION_COUNTER|Block B|OCCUPIED|" + id + "|0\n"
                          : "SH-001|SPECIAL_HANDLING_COUNTER|Room A|OCCUPIED|" + id + "|0\n";
        string text = string(RESOURCE_HEADER) + "\n" + rows;
        writeFile(dir + "/resources.txt", text);
        bool rejected = false;
        try {
            System s(dir);
        } catch (const runtime_error& error) {
            rejected =
                has(error.what(), duplicate ? "duplicate active assignment" : "cannot handle");
        }
        CHECK(rejected);
        CHECK(readFile(dir + "/resources.txt") == text);
    }
}

// Test resource limits.
static void testResourceLimits() {
    for (const string& id : {string("CC-000"), string("CC-021")}) {
        string dir = freshDatabase();
        writeFile(dir + "/resources.txt", string(RESOURCE_HEADER) + "\n" + id +
                                              "|COLLECTION_COUNTER|Block A|AVAILABLE||0\n");
        bool rejected = false;
        try {
            System s(dir);
        } catch (const runtime_error& error) {
            rejected = has(error.what(), "supported range");
        }
        CHECK(rejected);
    }
    string dir = freshDatabase(), id, message;
    {
        System s(dir);
        s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
        addParcel(s, "LIMIT-01", STANDARD_PARCEL);
        id = request(s, ROUTE_COLLECTION);
        CHECK(start(s, message));
    }
    writeFile(dir + "/resources.txt", string(RESOURCE_HEADER) +
                                          "\nCC-001|COLLECTION_COUNTER|Block A|OCCUPIED|" + id +
                                          "|999999999\n");
    System s(dir);
    CHECK(!finish(s, id, message) && has(message, "count limit"));
    CHECK(requestStatus(s, id) == RequestStatus::PROCESSING);
    CHECK(holderOf(s, id) == "CC-001");
    CHECK(s.resources.findResource("CC-001")->transactions == 999999999);
}

// Test service resource transactions.
static void testServiceResourceTransactions() {
    const char* files[] = {"parcels.txt", "parcel_routes.txt", "service_requests.txt",
                           "resources.txt"};

    for (int operation = 0; operation < 3; ++operation) {
        for (int preparation = 0; preparation < 2; ++preparation) {
            for (int blocked = 0; blocked < 4; ++blocked) {
                string dir = freshDatabase(), id, message, before[4];
                string obstacle = dir + "/" + files[blocked] + (preparation ? ".next" : ".commit");
                {
                    System s(dir);
                    s.resources.registerResource(COLLECTION_COUNTER, "Block A", message);
                    addParcel(s, "ATOMIC-01", STANDARD_PARCEL);
                    id = request(s, ROUTE_COLLECTION);
                    if (operation != 0)
                        CHECK(start(s, message));
                    for (int i = 0; i < 4; ++i)
                        before[i] = readFile(dir + "/" + files[i]);
                    if (preparation)
                        CHECK(remove(obstacle.c_str()) == 0);
                    CHECK(MAKE_DIR(obstacle.c_str()) == 0);
                    bool threw = false;
                    try {
                        if (operation == 0)
                            start(s, message);
                        else if (operation == 1)
                            finish(s, id, message);
                        else
                            s.services.cancelRequest(id, "Reschedule", message);
                    } catch (const runtime_error&) {
                        threw = true;
                    }
                    CHECK(threw);
                    if (preparation) {
                        for (int i = 0; i < 4; ++i)
                            CHECK(readFile(dir + "/" + files[i]) == before[i]);
                        CHECK(!ifstream((dir + "/intake.transaction").c_str()).good());
                    } else {
                        CHECK(trim(readFile(dir + "/intake.transaction")) == "with-resources");
                    }
                }
                CHECK(REMOVE_DIR(obstacle.c_str()) == 0);

                for (int restart = 0; restart < 2; ++restart) {
                    System s(dir);
                    RequestStatus expected =
                        preparation
                            ? (operation == 0 ? RequestStatus::PENDING : RequestStatus::PROCESSING)
                            : (operation == 0   ? RequestStatus::PROCESSING
                               : operation == 1 ? RequestStatus::COMPLETED
                                                : RequestStatus::CANCELLED);
                    CHECK(requestStatus(s, id) == expected);
                    CHECK((holderOf(s, id) == "CC-001") == (expected == RequestStatus::PROCESSING));
                    CHECK(s.resources.findResource("CC-001")->transactions ==
                          (!preparation && operation == 1 ? 1 : 0));
                    CHECK(
                        s.intake.findParcel("ATOMIC-01")->status ==
                        (expected == RequestStatus::COMPLETED ? COLLECTED : READY_FOR_COLLECTION));
                    CHECK(s.intake.laneCount(ROUTE_COLLECTION) ==
                          (expected == RequestStatus::CANCELLED ? 1 : 0));
                    CHECK(!ifstream((dir + "/intake.transaction").c_str()).good());
                }
            }
        }
    }
}

// Run the integration tests in temporary databases.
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
    testFutureArrival();
    testRotationRestart();
    testInvalidSavedAssignments();
    testResourceLimits();
    testServiceResourceTransactions();

    cout << "Passed: " << passed << "   Failed: " << failed << "\n";
    return failed == 0 ? 0 : 1;
}
