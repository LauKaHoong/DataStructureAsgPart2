#include "ResourceModule.hpp"
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include "Validator.hpp"
#include "../Helper/DatabaseHelper.hpp"

using namespace std;

static const char* RESOURCE_HEADER =
    "resource_id|resource_type|location|resource_status|current_request_id|transactions_handled";
static const char* TYPE_KEYS[RESOURCE_TYPE_COUNT] = {
    "COLLECTION_COUNTER", "DELIVERY_DESK", "SPECIAL_HANDLING_COUNTER", "DELIVERY_PERSONNEL"};
static const char* STATUS_KEYS[RESOURCE_STATUS_COUNT] = {"AVAILABLE", "OCCUPIED", "UNAVAILABLE",
                                                         "MAINTENANCE"};
static const char* ID_PREFIXES[RESOURCE_TYPE_COUNT] = {"CC", "DD", "SH", "DP"};

// Check whether a resource can serve this route.
static bool canHandle(ResourceType type, ParcelRoute route) {
    switch (route) {
        case ROUTE_COLLECTION:
            return type == COLLECTION_COUNTER;
        case ROUTE_DELIVERY:
            return type == DELIVERY_PERSONNEL || type == DELIVERY_DESK;
        case ROUTE_SPECIAL_HANDLING:
            return type == SPECIAL_HANDLING_COUNTER;
        case ROUTE_RETURN:
            return type == DELIVERY_DESK;
        default:
            return false;
    }
}

// Check whether the route accepts service requests.
static bool isServiceRoute(ParcelRoute route) {
    return route >= ROUTE_COLLECTION && route < ROUTE_HOLD;
}

// Find the enum position for a saved value.
static int keyIndex(const string& key, const char* const keys[], int count) {
    for (int i = 0; i < count; i++)
        if (key == keys[i])
            return i;
    return -1;
}

// Check a resource location.
static bool validLocation(const string& place) {
    return place.size() >= 2 && place.size() <= 30 && place.find_first_of("|\r\n") == string::npos;
}

// Load the saved resources.
ResourceModule::ResourceModule(IntakeModule& intakeModule)
    : filePath(intakeModule.databasePath() + "/resources.txt") {
    load();
}

// Load and validate saved resources.
void ResourceModule::load() {
    DatabaseReader reader;
    string error;
    if (!reader.open(filePath, RESOURCE_HEADER, error))
        throw runtime_error(error);

    string row[6];
    DatabaseReader::Result result;
    while ((result = reader.readRow(row, error)) == DatabaseReader::ROW) {
        const string bad = "Invalid resource record " + row[0] + " in " + filePath + ": ";
        if (resourceCount == MAX_RESOURCES)
            throw runtime_error(bad + "too many resources.");

        int type = keyIndex(row[1], TYPE_KEYS, RESOURCE_TYPE_COUNT);
        int status = keyIndex(row[3], STATUS_KEYS, RESOURCE_STATUS_COUNT);
        if (type < 0)
            throw runtime_error(bad + "unknown type.");
        if (status < 0)
            throw runtime_error(bad + "unknown status.");

        const string& id = row[0];
        bool idOk = id.size() == 6 && id.compare(0, 3, string(ID_PREFIXES[type]) + "-") == 0 &&
                    isDigit(id[3]) && isDigit(id[4]) && isDigit(id[5]);
        if (!idOk)
            throw runtime_error(bad + "the ID does not match its type.");
        if (findIndex(id) >= 0)
            throw runtime_error(bad + "duplicate resource ID.");
        if (!validLocation(row[2]))
            throw runtime_error(bad + "the location must be 2-30 characters.");
        if ((status == RES_OCCUPIED) != !row[4].empty())
            throw runtime_error(bad + "only an Occupied resource has a current request.");
        if (status == RES_OCCUPIED && findHolder(row[4], "") >= 0)
            throw runtime_error(bad + "duplicate active assignment for " + row[4]);

        bool countOk = !row[5].empty() && row[5].size() <= 9;
        for (char c : row[5])
            countOk = countOk && isDigit(c);
        if (!countOk)
            throw runtime_error(bad + "invalid transaction count.");

        int number = stoi(id.substr(3));
        if (number < 1 || number > MAX_RESOURCES_PER_TYPE)
            throw runtime_error(bad + "resource number is outside the supported range.");
        int sameType = 0;
        for (int i = 0; i < resourceCount; i++)
            if (resources[i].type == type)
                sameType++;
        if (sameType == MAX_RESOURCES_PER_TYPE)
            throw runtime_error(bad + "too many of this type.");

        Resource& r = resources[resourceCount];
        r.resourceId = id;
        r.type = static_cast<ResourceType>(type);
        r.location = row[2];
        r.status = static_cast<ResourceStatus>(status);
        r.current = Assignment();
        r.current.requestId = row[4];
        r.transactions = stoi(row[5]);
        if (r.status == RES_AVAILABLE)
            available[type].enqueue(resourceCount);
        if (number > typeCount[type])
            typeCount[type] = number;
        resourceCount++;
    }
    if (result == DatabaseReader::ERROR)
        throw runtime_error(error);
}

// Write available resources in queue order so rotation survives restart.
string ResourceModule::serialize() const {
    ostringstream out;
    out << RESOURCE_HEADER << '\n';
    auto write = [&](int index) {
        const Resource& r = resources[index];
        out << r.resourceId << '|' << TYPE_KEYS[r.type] << '|' << r.location << '|'
            << STATUS_KEYS[r.status] << '|' << r.current.requestId << '|' << r.transactions << '\n';
    };

    for (int type = 0; type < RESOURCE_TYPE_COUNT; ++type)
        available[type].forEach(write);
    for (int i = 0; i < resourceCount; ++i)
        if (resources[i].status != RES_AVAILABLE)
            write(i);
    return out.str();
}

// Save the resource table.
void ResourceModule::save() const {
    const string next = filePath + ".next";
    {
        ofstream out(next.c_str(), ios::binary | ios::trunc);
        if (!out)
            throw runtime_error("Cannot write " + next);
        out << serialize();
        out.close();
        if (!out)
            throw runtime_error("Cannot write " + next);
    }
    if (!DatabaseHelper::replaceFile(next, filePath))
        throw runtime_error("Cannot replace " + filePath + "; the new data is in " + next);
}

// Restore a saved assignment or put the request in a waiting queue.
void ResourceModule::resumeRequest(const Assignment& job) {
    int holder = findHolder(job.requestId, "");
    if (holder >= 0) {
        if (!canHandle(resources[holder].type, job.route))
            throw runtime_error("Resource " + resources[holder].resourceId +
                                " cannot handle request " + job.requestId);
        resources[holder].current = job;
        return;
    }
    if (!isServiceRoute(job.route))
        throw runtime_error("Invalid route for request " + job.requestId);
    if (!isWaiting(job.requestId, "") && !waiting[job.route].enqueue(job))
        throw runtime_error("Resource waiting line is full for request " + job.requestId);
}

// Find a resource's array position.
int ResourceModule::findIndex(const string& resourceId) const {
    for (int i = 0; i < resourceCount; i++)
        if (resources[i].resourceId == resourceId)
            return i;
    return -1;
}

// Find a resource by ID.
const Resource* ResourceModule::findResource(const string& resourceId) const {
    int index = findIndex(resourceId);
    return index < 0 ? nullptr : &resources[index];
}

// Find the resource assigned to a request.
const Resource* ResourceModule::findByRequest(const string& requestId) const {
    int index = findHolder(requestId, "");
    return index < 0 ? nullptr : &resources[index];
}

// Find the resource holding a request or parcel.
int ResourceModule::findHolder(const string& requestId, const string& parcelId) const {
    for (int i = 0; i < resourceCount; i++) {
        if (resources[i].status != RES_OCCUPIED)
            continue;
        const Assignment& job = resources[i].current;
        if (!requestId.empty() && job.requestId == requestId)
            return i;
        if (!parcelId.empty() && job.parcelId == parcelId)
            return i;
    }
    return -1;
}

// Check whether a request or parcel awaits a resource.
bool ResourceModule::isWaiting(const string& requestId, const string& parcelId) const {
    bool found = false;
    for (int r = 0; r < PARCEL_ROUTE_COUNT; r++)
        waiting[r].forEach([&](const Assignment& job) {
            if ((!requestId.empty() && job.requestId == requestId) ||
                (!parcelId.empty() && job.parcelId == parcelId))
                found = true;
        });
    return found;
}

// Register a resource with a unique ID.
bool ResourceModule::registerResource(ResourceType type, const string& location, string& message) {
    if (type < 0 || type >= RESOURCE_TYPE_COUNT) {
        message = "Unknown resource type.";
        return false;
    }
    string place = trim(location);
    if (place.empty() && type == DELIVERY_PERSONNEL)
        place = "Mobile";

    if (!validLocation(place)) {
        message = "Location must be 2-30 characters and cannot contain '|'.";
        return false;
    }
    if (typeCount[type] >= MAX_RESOURCES_PER_TYPE || resourceCount >= MAX_RESOURCES) {
        message = "Cannot register more than " + to_string(MAX_RESOURCES_PER_TYPE) + " of type " +
                  resourceTypeToString(type) + ".";
        return false;
    }

    char id[16];
    snprintf(id, sizeof(id), "%s-%03d", ID_PREFIXES[type], ++typeCount[type]);

    Resource& r = resources[resourceCount];
    r.resourceId = id;
    r.type = type;
    r.location = place;
    makeAvailable(resourceCount);
    resourceCount++;
    save();

    message = resourceTypeToString(type) + " " + id + " registered at " + place + ".";
    return true;
}

// Change a resource's location.
bool ResourceModule::updateLocation(const string& resourceId, const string& location,
                                    string& message) {
    int index = findIndex(resourceId);
    string place = trim(location);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (!validLocation(place)) {
        message = "Location must be 2-30 characters and cannot contain '|'.";
        return false;
    }
    resources[index].location = place;
    save();
    message = "Location of " + resourceId + " changed to " + place + ".";
    return true;
}

// Add demonstration resources to an empty system.
int ResourceModule::loadSampleResources() {
    if (resourceCount > 0)
        return 0;

    string message;
    registerResource(COLLECTION_COUNTER, "Block A, Counter 1", message);
    registerResource(COLLECTION_COUNTER, "Block A, Counter 2", message);
    registerResource(COLLECTION_COUNTER, "Block B, Counter 1", message);
    registerResource(DELIVERY_DESK, "Delivery Centre, Desk 1", message);
    registerResource(DELIVERY_DESK, "Delivery Centre, Desk 2", message);
    registerResource(SPECIAL_HANDLING_COUNTER, "Delivery Centre, Room 1", message);
    registerResource(DELIVERY_PERSONNEL, "", message);
    registerResource(DELIVERY_PERSONNEL, "", message);
    registerResource(DELIVERY_PERSONNEL, "", message);
    return resourceCount;
}

// Select the next suitable available resource.
int ResourceModule::chooseResource(ParcelRoute route, string& message) const {
    static const ResourceType order[RESOURCE_TYPE_COUNT] = {
        COLLECTION_COUNTER, SPECIAL_HANDLING_COUNTER, DELIVERY_PERSONNEL, DELIVERY_DESK};
    int index;
    for (ResourceType type : order)
        if (canHandle(type, route) && available[type].peek(index))
            return index;

    message = "No suitable resource for " + routeToString(route) + " is in service.";
    for (int i = 0; i < resourceCount; i++)
        if (resources[i].status == RES_OCCUPIED && canHandle(resources[i].type, route))
            message = "All suitable resources for " + routeToString(route) + " are occupied.";
    return -1;
}

// Check a resource selected by staff.
int ResourceModule::checkChosen(const string& resourceId, ParcelRoute route,
                                string& message) const {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return -1;
    }
    if (resources[index].status != RES_AVAILABLE) {
        message = "Resource " + resourceId + " is " +
                  resourceStatusToString(resources[index].status) + " and cannot be selected.";
        return -1;
    }
    if (!canHandle(resources[index].type, route)) {
        message = "A " + resourceTypeToString(resources[index].type) + " cannot handle " +
                  routeToString(route) + " work.";
        return -1;
    }
    return index;
}

// Mark a resource as assigned.
void ResourceModule::occupy(int index, const Assignment& job) {
    available[resources[index].type].remove(index);
    resources[index].status = RES_OCCUPIED;
    resources[index].current = job;
}

// Assign a suitable resource to a new job.
bool ResourceModule::assignRequest(const string& requestId, const string& parcelId,
                                   ParcelRoute route, string& message, bool saveImmediately) {
    if (isBlank(requestId) || isBlank(parcelId)) {
        message = "A request ID and a parcel ID are needed to assign a resource.";
        return false;
    }
    if (!isServiceRoute(route)) {
        message = "Requests on the " + routeToString(route) + " route cannot be given a resource.";
        return false;
    }
    int holder = findHolder(requestId, parcelId);
    if (holder >= 0) {
        message = "Request " + requestId + " or parcel " + parcelId + " is already assigned to " +
                  resources[holder].resourceId + ".";
        return false;
    }
    if (isWaiting(requestId, parcelId)) {
        message = "Request " + requestId + " or parcel " + parcelId +
                  " is already waiting for a resource in Task 3.";
        return false;
    }

    if (!waiting[route].isEmpty()) {
        message = to_string(waiting[route].size()) + " request(s) already in progress on the " +
                  routeToString(route) + " route are waiting for a resource. " +
                  "Assign them first in Task 3 (option 5), then start this one.";
        return false;
    }

    int index = chooseResource(route, message);
    if (index < 0)
        return false;

    Assignment job;
    job.requestId = requestId;
    job.parcelId = parcelId;
    job.route = route;
    occupy(index, job);
    if (saveImmediately)
        save();

    message = "Request " + requestId + " (parcel " + parcelId + ") assigned to " +
              resources[index].resourceId + ", " + resourceTypeToString(resources[index].type) +
              " at " + resources[index].location + ".";
    return true;
}

// Reassign a waiting request.
bool ResourceModule::assignWaiting(const string& requestId, const string& resourceId,
                                   string& message) {
    Assignment job, key;
    key.requestId = requestId;
    bool found = false;
    for (int r = 0; r < PARCEL_ROUTE_COUNT && !found; r++)
        found = waiting[r].find(key, job);

    if (!found) {
        int holder = findHolder(requestId, "");
        if (holder >= 0)
            message = "Request " + requestId + " is already assigned to " +
                      resources[holder].resourceId + ".";
        else
            message = "Request " + requestId +
                      " is not waiting for a resource. "
                      "New requests get a resource when they are started in Task 2.";
        return false;
    }

    Assignment current;
    if (processingRequest && !processingRequest(requestId, current)) {
        waiting[job.route].remove(job);
        save();
        message = "Request " + requestId +
                  " is no longer in progress, so it was removed from the waiting line.";
        return false;
    }

    int index = resourceId.empty() ? chooseResource(job.route, message)
                                   : checkChosen(resourceId, job.route, message);
    if (index < 0)
        return false;

    waiting[job.route].remove(job);
    occupy(index, job);
    save();
    message = "Request " + requestId + " (parcel " + job.parcelId + ") assigned to " +
              resources[index].resourceId + ".";
    return true;
}

// Assign the next waiting request on a route.
bool ResourceModule::assignNextWaiting(ParcelRoute route, string& message) {
    if (!isServiceRoute(route)) {
        message = "Requests on the " + routeToString(route) + " route cannot be given a resource.";
        return false;
    }
    Assignment job;
    while (waiting[route].peek(job)) {
        Assignment current;
        if (!processingRequest || processingRequest(job.requestId, current))
            return assignWaiting(job.requestId, "", message);
        waiting[route].dequeue(job);
        save();
    }
    message = "No requests on the " + routeToString(route) + " route are waiting for a resource.";
    return false;
}

// Return a resource to the back of its available queue.
void ResourceModule::makeAvailable(int index) {
    resources[index].current = Assignment();
    resources[index].status = RES_AVAILABLE;
    available[resources[index].type].enqueue(index);
}

// Keep an unfinished job in the waiting queue.
bool ResourceModule::moveJobToWaiting(int index, string& message) {
    const Assignment job = resources[index].current;
    if (!waiting[job.route].enqueue(job)) {
        message = "The waiting line for " + routeToString(job.route) + " is full, so " +
                  resources[index].resourceId + " keeps its request.";
        return false;
    }
    return true;
}

// Release a request's resource and update its count.
bool ResourceModule::finishRequest(const string& requestId, bool completed, string& message,
                                   bool saveImmediately) {
    int index = findHolder(requestId, "");
    if (index >= 0) {
        string id = resources[index].resourceId;
        if (completed && resources[index].transactions == 999999999) {
            message = "Resource transaction count limit reached.";
            return false;
        }
        if (completed)
            resources[index].transactions++;
        makeAvailable(index);
        if (saveImmediately)
            save();
        message = "Resource " + id + (completed ? " completed request " : " freed from request ") +
                  requestId + " and is available again.";
        return true;
    }

    if (completed) {
        message = "Request has no assigned resource. Reassign it in Task 3 before completing it.";
        return false;
    }
    Assignment key;
    key.requestId = requestId;
    for (int r = 0; r < PARCEL_ROUTE_COUNT; r++) {
        if (waiting[r].remove(key)) {
            message = "Request " + requestId + " removed from the resource waiting line.";
            return true;
        }
    }
    message = "Request " + requestId + " had no resource.";
    return false;
}

// Free a resource while keeping its job waiting.
bool ResourceModule::release(const string& resourceId, string& message) {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (resources[index].status != RES_OCCUPIED) {
        message = "Resource " + resourceId + " is " +
                  resourceStatusToString(resources[index].status) + " and has nothing to release.";
        return false;
    }
    if (!moveJobToWaiting(index, message))
        return false;

    message = "Resource " + resourceId + " released. Request " +
              resources[index].current.requestId + " waits to be assigned again.";
    makeAvailable(index);
    save();
    return true;
}

// Check and apply a status change.
bool ResourceModule::changeStatus(const string& resourceId, ResourceStatus newStatus,
                                  string& message) {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (newStatus < 0 || newStatus >= RESOURCE_STATUS_COUNT) {
        message = "Unknown resource status.";
        return false;
    }

    Resource& r = resources[index];
    ResourceStatus oldStatus = r.status;
    if (newStatus == oldStatus) {
        message =
            "Resource " + resourceId + " is already " + resourceStatusToString(oldStatus) + ".";
        return false;
    }
    if (newStatus == RES_OCCUPIED) {
        message = "A resource becomes Occupied only by assigning a request to it.";
        return false;
    }
    if (oldStatus == RES_OCCUPIED && newStatus == RES_AVAILABLE) {
        message =
            "Resource " + resourceId + " has a request. Finish it in Task 2 or release it instead.";
        return false;
    }

    string change = "Resource " + resourceId + " changed from " +
                    resourceStatusToString(oldStatus) + " to " + resourceStatusToString(newStatus) +
                    ".";

    if (newStatus == RES_AVAILABLE) {
        makeAvailable(index);
    } else if (oldStatus == RES_AVAILABLE) {
        available[r.type].remove(index);
        r.status = newStatus;
    } else if (oldStatus != RES_OCCUPIED) {
        r.status = newStatus;
    } else {

        if (!moveJobToWaiting(index, message))
            return false;
        ParcelRoute route = r.current.route;
        string requestId = r.current.requestId;
        r.current = Assignment();
        r.status = newStatus;
        save();

        string next;
        if (!assignNextWaiting(route, next))
            next = "Request " + requestId + " waits for a resource. " + next;
        message = change + " " + next;
        return true;
    }
    save();
    message = change;
    return true;
}

// Clear assignments whose requests are no longer processing.
int ResourceModule::sync() {
    if (!processingRequest)
        return 0;
    int freed = 0;
    bool changed = false;
    Assignment current;

    for (int i = 0; i < resourceCount; i++) {
        if (resources[i].status != RES_OCCUPIED)
            continue;
        const string requestId = resources[i].current.requestId;
        if (processingRequest(requestId, current)) {
            if (resources[i].current.parcelId.empty())
                resources[i].current = current;
            continue;
        }
        cout << "Resource " << resources[i].resourceId << " freed: request " << requestId
             << " is no longer in progress in Task 2.\n";
        makeAvailable(i);
        freed++;
        changed = true;
    }

    for (int r = 0; r < PARCEL_ROUTE_COUNT; r++) {
        int total = waiting[r].size();
        Assignment job;
        for (int k = 0; k < total; k++) {
            waiting[r].dequeue(job);
            if (processingRequest(job.requestId, current))
                waiting[r].enqueue(job);
            else
                changed = true;
        }
    }
    if (changed)
        save();
    return freed;
}

// Print the resource table headings.
static void printHeader() {
    cout << left << setw(9) << "ID" << setw(26) << "Type" << setw(31) << "Location" << setw(13)
         << "Status" << setw(17) << "Current Parcel" << setw(13) << "Request"
         << "Handled\n"
         << string(116, '-') << "\n";
}

// Print one resource row.
static void printRow(const Resource& r) {
    cout << left << setw(9) << r.resourceId << setw(26) << resourceTypeToString(r.type) << setw(31)
         << r.location << setw(13) << resourceStatusToString(r.status) << setw(17)
         << (r.current.parcelId.empty() ? "-" : r.current.parcelId) << setw(13)
         << (r.current.requestId.empty() ? "-" : r.current.requestId) << r.transactions << "\n";
}

// Display all resources and their assignments.
void ResourceModule::displayResources() const {
    cout << "\n=== Resource List (" << resourceCount << ") ===\n";
    printHeader();
    for (int i = 0; i < resourceCount; i++)
        printRow(resources[i]);
}

// Display resources and waiting requests.
void ResourceModule::displayAvailability() const {
    cout << "\n=== Current Resource Availability ===\n";
    for (int s = 0; s < RESOURCE_STATUS_COUNT; s++) {
        ResourceStatus status = static_cast<ResourceStatus>(s);
        cout << "\n" << resourceStatusToString(status) << ":\n";
        for (int i = 0; i < resourceCount; i++)
            if (resources[i].status == status)
                printRow(resources[i]);
    }

    cout << "\nRequests in progress waiting for a resource:\n";
    for (int r = 0; r < ROUTE_HOLD; r++) {
        cout << "  " << left << setw(18) << routeToString(static_cast<ParcelRoute>(r))
             << waiting[r].size();
        waiting[r].forEach([](const Assignment& job) {
            cout << "  " << job.requestId << " (" << job.parcelId << ")";
        });
        cout << "\n";
    }
}

// Display resource transaction counts.
void ResourceModule::displayUtilisation() const {
    cout << "\n=== Resource Utilisation ===\n";
    int total = 0, busiest = -1, occupied = 0, inService = 0;
    for (int i = 0; i < resourceCount; i++) {
        total += resources[i].transactions;
        if (busiest < 0 || resources[i].transactions > resources[busiest].transactions)
            busiest = i;
        if (resources[i].status == RES_OCCUPIED)
            occupied++;
        if (resources[i].status == RES_OCCUPIED || resources[i].status == RES_AVAILABLE)
            inService++;
    }

    for (int i = 0; i < resourceCount; i++) {
        double share = (total == 0) ? 0.0 : 100.0 * resources[i].transactions / total;
        cout << left << setw(9) << resources[i].resourceId << setw(26)
             << resourceTypeToString(resources[i].type) << setw(5) << resources[i].transactions
             << fixed << setprecision(1) << share << "%\n";
    }
    cout << "Completed transactions: " << total << "\n"
         << "In use right now: " << occupied << " of " << inService << " resources in service\n";
    if (total > 0)
        cout << "Busiest resource: " << resources[busiest].resourceId << "\n";
}

// Read and trim a text answer.
static bool readText(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out))
        return false;
    out = trim(out);
    return true;
}

// Ask for a number within the menu range.
static bool readNumber(const string& prompt, int max, int& out) {
    string line;
    while (readText(prompt, line)) {
        bool isNumber = (line.size() == 1 && isDigit(line[0])) ||
                        (line.size() == 2 && isDigit(line[0]) && isDigit(line[1]));
        if (isNumber && stoi(line) <= max) {
            out = stoi(line);
            return true;
        }
        cout << "Invalid choice. Please enter a number from 0 to " << max << ".\n";
    }
    return false;
}

// Run this module's menu.
void ResourceModule::runMenu() {
    while (true) {
        sync();

        cout
            << "\n===== Resource Management Module =====\n"
            << "(A request gets a resource when it is started in Task 2 > Process Service Requests.)\n"
            << "1. Register a resource\n"
            << "2. Change a resource's location\n"
            << "3. View all resources\n"
            << "4. View current availability\n"
            << "5. Assign the next waiting request on a route\n"
            << "6. Assign a waiting request to a chosen resource\n"
            << "7. Release a resource (request not finished)\n"
            << "8. Change a resource's status\n"
            << "9. Utilisation report\n"
            << "0. Back to main menu\n";

        int choice = 0, number = 0;
        string id, text, message;
        if (!readNumber("Enter choice: ", 9, choice))
            return;

        switch (choice) {
            case 0:
                return;
            case 1:
                if (!readNumber("Type (1 Counter, 2 Desk, 3 Special, 4 Personnel, 0 Cancel): ", 4,
                                number) ||
                    number == 0)
                    break;
                if (!readText("Location (personnel may leave blank): ", text))
                    return;
                registerResource(static_cast<ResourceType>(number - 1), text, message);
                cout << message << "\n";
                break;
            case 2:
                if (!readText("Resource ID: ", id) || !readText("New location: ", text))
                    return;
                updateLocation(id, text, message);
                cout << message << "\n";
                break;
            case 3:
                displayResources();
                break;
            case 4:
                displayAvailability();
                break;
            case 5:
                if (!readNumber("Route (1 Collection, 2 Delivery, 3 Special, 4 Return, 0 Cancel): ",
                                4, number) ||
                    number == 0)
                    break;
                assignNextWaiting(static_cast<ParcelRoute>(number - 1), message);
                cout << message << "\n";
                break;
            case 6:
                if (!readText("Request ID: ", text) ||
                    !readText("Resource ID (blank to let the system choose): ", id))
                    return;
                assignWaiting(text, id, message);
                cout << message << "\n";
                break;
            case 7:
                if (!readText("Resource ID: ", id))
                    return;
                release(id, message);
                cout << message << "\n";
                break;
            case 8:
                if (!readText("Resource ID: ", id))
                    return;
                if (!readNumber(
                        "Status (1 Available, 2 Occupied, 3 Unavailable, 4 Maintenance, 0 Cancel): ",
                        4, number) ||
                    number == 0)
                    break;
                if (number == 2) {
                    if (!readText("Waiting request to give it: ", text))
                        return;
                    assignWaiting(text, id, message);
                } else {
                    changeStatus(id, static_cast<ResourceStatus>(number - 1), message);
                }
                cout << message << "\n";
                break;
            case 9:
                displayUtilisation();
                break;
        }
    }
}
