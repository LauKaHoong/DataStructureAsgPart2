#include "ResourceModule.hpp"
#include <cstdio>
#include <iomanip>
#include <iostream>
#include "DateTimeUtil.hpp"
#include "ParcelClassifier.hpp"
#include "Validator.hpp"

using namespace std;

// ================================================================
// Allocation rules
// ================================================================

// Which resource types can do the work on each route.
// Special handling has no fallback: a fragile parcel must not go to an ordinary counter.
static bool canHandle(ResourceType type, ParcelRoute route) {
    switch (route) {
        case ROUTE_COLLECTION:       return type == COLLECTION_COUNTER;
        case ROUTE_DELIVERY:         return type == DELIVERY_PERSONNEL || type == DELIVERY_DESK;
        case ROUTE_SPECIAL_HANDLING: return type == SPECIAL_HANDLING_COUNTER;
        case ROUTE_RETURN:           return type == DELIVERY_DESK;
        default:                     return false;      // Hold parcels get no resource
    }
}

// Can work on this route happen while the parcel has this status?
static bool statusFitsRoute(ParcelStatus status, ParcelRoute route) {
    switch (route) {
        case ROUTE_COLLECTION:       return status == READY_FOR_COLLECTION || status == PROCESSING;
        case ROUTE_DELIVERY:         return status == OUT_FOR_DELIVERY || status == PROCESSING;
        case ROUTE_SPECIAL_HANDLING: return status == PROCESSING;
        case ROUTE_RETURN:           return status == PROCESSING || status == READY_FOR_COLLECTION
                                         || status == OUT_FOR_DELIVERY;
        default:                     return false;
    }
}

// Parcel status when the job is finished.
// There is no "Delivered" status, so a finished delivery is recorded as Collected.
static ParcelStatus statusWhenFinished(ParcelRoute route) {
    switch (route) {
        case ROUTE_SPECIAL_HANDLING: return READY_FOR_COLLECTION;
        case ROUTE_RETURN:           return RETURNED;
        default:                     return COLLECTED;
    }
}

// The route of a parcel chosen by ID, using the same rules Task 1 used to route it.
static ParcelRoute routeOfParcel(const Parcel& p) {
    if (p.status == READY_FOR_COLLECTION) return ROUTE_COLLECTION;
    if (p.status == OUT_FOR_DELIVERY)     return ROUTE_DELIVERY;
    string reason;
    return classifyParcel(p, currentDateTime(), reason);
}

// ================================================================
// Lookups
// ================================================================

int ResourceModule::findIndex(const string& resourceId) const {
    for (int i = 0; i < resourceCount; i++)
        if (resources[i].resourceId == resourceId) return i;
    return -1;
}

const Resource* ResourceModule::findResource(const string& resourceId) const {
    int index = findIndex(resourceId);
    return index < 0 ? nullptr : &resources[index];
}

// Which resource is handling this parcel or this request? Returns -1 if none.
int ResourceModule::findHolder(const string& parcelId, const string& requestId) const {
    for (int i = 0; i < resourceCount; i++) {
        const Assignment& job = resources[i].current;
        if (resources[i].status != RES_OCCUPIED) continue;
        if (job.parcelId == parcelId) return i;
        if (!requestId.empty() && job.requestId == requestId) return i;
    }
    return -1;
}

// ================================================================
// Register and maintain
// ================================================================

bool ResourceModule::registerResource(ResourceType type, const string& location, string& message) {
    string place = trim(location);
    if (place.empty() && type == DELIVERY_PERSONNEL) place = "Mobile";

    if (place.size() < 2 || place.size() > 30) {
        message = "Location must be 2-30 characters.";
        return false;
    }
    if (typeCount[type] == MAX_RESOURCES_PER_TYPE) {
        message = "Cannot register more than " + to_string(MAX_RESOURCES_PER_TYPE)
                  + " of type " + resourceTypeToString(type) + ".";
        return false;
    }

    static const char* prefixes[RESOURCE_TYPE_COUNT] = {"CC", "DD", "SH", "DP"};
    char id[16];
    snprintf(id, sizeof(id), "%s-%03d", prefixes[type], ++typeCount[type]);

    Resource& r = resources[resourceCount];
    r.resourceId = id;
    r.type       = type;
    r.location   = place;
    makeAvailable(resourceCount);
    resourceCount++;

    message = resourceTypeToString(type) + " " + id + " registered at " + place + ".";
    return true;
}

bool ResourceModule::updateLocation(const string& resourceId, const string& location, string& message) {
    int index = findIndex(resourceId);
    string place = trim(location);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (place.size() < 2 || place.size() > 30) {
        message = "Location must be 2-30 characters.";
        return false;
    }
    resources[index].location = place;
    message = "Location of " + resourceId + " changed to " + place + ".";
    return true;
}

int ResourceModule::loadSampleResources() {
    if (resourceCount > 0) return 0;

    string message;
    registerResource(COLLECTION_COUNTER,       "Block A, Counter 1", message);
    registerResource(COLLECTION_COUNTER,       "Block A, Counter 2", message);
    registerResource(COLLECTION_COUNTER,       "Block B, Counter 1", message);
    registerResource(DELIVERY_DESK,            "Delivery Centre, Desk 1", message);
    registerResource(DELIVERY_DESK,            "Delivery Centre, Desk 2", message);
    registerResource(SPECIAL_HANDLING_COUNTER, "Delivery Centre, Room 1", message);
    registerResource(DELIVERY_PERSONNEL,       "", message);
    registerResource(DELIVERY_PERSONNEL,       "", message);
    registerResource(DELIVERY_PERSONNEL,       "", message);
    return resourceCount;
}

// ================================================================
// Assign
// ================================================================

// Picks the longest-idle resource. Delivery Personnel comes before Delivery Desk in this
// list, so a delivery only uses a desk when no delivery person is free.
int ResourceModule::chooseResource(ParcelRoute route, string& message) const {
    static const ResourceType order[RESOURCE_TYPE_COUNT] = {
        COLLECTION_COUNTER, SPECIAL_HANDLING_COUNTER, DELIVERY_PERSONNEL, DELIVERY_DESK
    };
    int index;
    for (ResourceType type : order)
        if (canHandle(type, route) && available[type].peek(index)) return index;

    // None is free. Are the suitable ones busy, or simply not in service?
    message = "No suitable resource for " + routeToString(route) + " is in service.";
    for (int i = 0; i < resourceCount; i++)
        if (resources[i].status == RES_OCCUPIED && canHandle(resources[i].type, route))
            message = "All suitable resources for " + routeToString(route) + " are occupied.";
    return -1;
}

// Checks a resource chosen by staff. Returns its index, or -1 if it cannot be used.
int ResourceModule::checkChosen(const string& resourceId, ParcelRoute route, string& message) const {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return -1;
    }
    if (resources[index].status != RES_AVAILABLE) {
        message = "Resource " + resourceId + " is " + resourceStatusToString(resources[index].status)
                  + " and cannot be selected.";
        return -1;
    }
    if (!canHandle(resources[index].type, route)) {
        message = "A " + resourceTypeToString(resources[index].type) + " cannot handle "
                  + routeToString(route) + " work.";
        return -1;
    }
    return index;
}

bool ResourceModule::assign(const string& parcelId, const string& requestId, ParcelRoute route,
                            const string& resourceId, string& message) {
    Parcel* p = intake.findParcel(parcelId);
    if (p == nullptr) {
        message = "Parcel " + parcelId + " not found.";
        return false;
    }

    int holder = findHolder(parcelId, requestId);
    if (holder >= 0) {
        message = "This parcel or request is already assigned to " + resources[holder].resourceId + ".";
        return false;
    }

    if (!statusFitsRoute(p->status, route)) {
        message = "Parcel " + parcelId + " is " + statusToString(p->status)
                  + ", so it cannot be assigned to " + routeToString(route) + ".";
        return false;
    }

    int index = resourceId.empty() ? chooseResource(route, message)
                                   : checkChosen(resourceId, route, message);
    if (index < 0) return false;

    // Starting a delivery or a collection updates the parcel. If Task 1's rules refuse,
    // nothing else has been changed yet.
    ParcelStatus next = p->status;
    if (route == ROUTE_DELIVERY)   next = OUT_FOR_DELIVERY;
    if (route == ROUTE_COLLECTION) next = READY_FOR_COLLECTION;
    if (next != p->status && !intake.updateParcelStatus(parcelId, next, message)) return false;

    Assignment job;
    job.parcelId  = parcelId;
    job.requestId = requestId;
    job.route     = route;

    // The parcel leaves any line it was in.
    waiting[route].remove(job);
    string front;
    if (intake.peekLane(route, front) && front == parcelId) intake.takeFromLane(route);

    available[resources[index].type].remove(index);
    resources[index].status  = RES_OCCUPIED;
    resources[index].current = job;

    message = "Parcel " + parcelId + " assigned to " + resources[index].resourceId
              + ". Parcel status: " + statusToString(p->status) + ".";
    return true;
}

// Is this parcel still able to start work on this route?
bool ResourceModule::canStart(const string& parcelId, ParcelRoute route) {
    Parcel* p = intake.findParcel(parcelId);
    return p != nullptr && findHolder(parcelId, "") < 0 && statusFitsRoute(p->status, route);
}

// Finds the next parcel for this route without removing it: waiting parcels first, then
// the lane. Entries that can no longer start are thrown away. Task 1's lanes can only be
// changed from the front, so a parcel assigned by ID stays in its lane until this removes it.
bool ResourceModule::findNextJob(ParcelRoute route, Assignment& job) {
    while (waiting[route].peek(job)) {
        if (canStart(job.parcelId, route)) return true;
        waiting[route].dequeue(job);
    }

    string id;
    while (intake.peekLane(route, id)) {
        if (canStart(id, route)) {
            job = Assignment();
            job.parcelId = id;
            job.route    = route;
            return true;
        }
        intake.takeFromLane(route);
    }
    return false;
}

bool ResourceModule::assignNext(ParcelRoute route, string& message) {
    Assignment job;
    if (!findNextJob(route, job)) {
        message = "No parcels are waiting on the " + routeToString(route) + " route.";
        return false;
    }
    return assign(job.parcelId, job.requestId, route, "", message);
}

bool ResourceModule::assignParcel(const string& parcelId, const string& requestId,
                                  const string& resourceId, string& message) {
    Parcel* p = intake.findParcel(parcelId);
    if (p == nullptr) {
        message = "Parcel " + parcelId + " not found.";
        return false;
    }
    return assign(parcelId, requestId, routeOfParcel(*p), resourceId, message);
}

// ================================================================
// Update status
// ================================================================

// Joins the rear of its type's queue, so it is the last of its type to be used again.
void ResourceModule::makeAvailable(int index) {
    resources[index].current = Assignment();
    resources[index].status  = RES_AVAILABLE;
    available[resources[index].type].enqueue(index);
}

// Takes the job off a resource. The parcel keeps its status, because Task 1's rules do
// not allow going backwards, and it waits to be assigned again.
bool ResourceModule::moveJobToWaiting(int index, string& message) {
    const Assignment job = resources[index].current;
    if (!waiting[job.route].enqueue(job)) {
        message = "The waiting line for " + routeToString(job.route) + " is full, so "
                  + resources[index].resourceId + " keeps its parcel.";
        return false;
    }
    return true;
}

bool ResourceModule::complete(const string& resourceId, string& message) {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (resources[index].status != RES_OCCUPIED) {
        message = "Resource " + resourceId + " has no job to complete.";
        return false;
    }

    Assignment job = resources[index].current;
    bool needsCounter = job.route == ROUTE_SPECIAL_HANDLING;
    if (needsCounter && waiting[ROUTE_COLLECTION].isFull()) {
        message = "The waiting line for Collection is full, so the job stays open.";
        return false;
    }

    ParcelStatus finalStatus = statusWhenFinished(job.route);
    if (!intake.updateParcelStatus(job.parcelId, finalStatus, message)) return false;

    resources[index].transactions++;
    makeAvailable(index);
    message = "Resource " + resourceId + " completed parcel " + job.parcelId
              + ". Parcel status: " + statusToString(finalStatus) + ".";

    if (needsCounter) {                 // after special handling it still needs a counter
        job.route = ROUTE_COLLECTION;
        waiting[ROUTE_COLLECTION].enqueue(job);
        message += " It now waits for a collection counter.";
    }
    return true;
}

bool ResourceModule::release(const string& resourceId, string& message) {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }
    if (resources[index].status != RES_OCCUPIED) {
        message = "Resource " + resourceId + " has nothing to release.";
        return false;
    }
    if (!moveJobToWaiting(index, message)) return false;

    message = "Resource " + resourceId + " released. Parcel " + resources[index].current.parcelId
              + " waits to be assigned again.";
    makeAvailable(index);
    return true;
}

bool ResourceModule::changeStatus(const string& resourceId, ResourceStatus newStatus, string& message) {
    int index = findIndex(resourceId);
    if (index < 0) {
        message = "Resource " + resourceId + " not found.";
        return false;
    }

    Resource& r = resources[index];
    ResourceStatus oldStatus = r.status;
    if (newStatus == oldStatus) {
        message = "Resource " + resourceId + " is already " + resourceStatusToString(oldStatus) + ".";
        return false;
    }
    if (newStatus == RES_OCCUPIED) {
        message = "A resource becomes Occupied only by assigning a parcel to it.";
        return false;
    }
    if (oldStatus == RES_OCCUPIED && newStatus == RES_AVAILABLE) {
        message = "Resource " + resourceId + " has a parcel. Complete or release it instead.";
        return false;
    }

    string change = "Resource " + resourceId + " changed from " + resourceStatusToString(oldStatus)
                    + " to " + resourceStatusToString(newStatus) + ".";

    if (newStatus == RES_AVAILABLE) {           // back in service
        makeAvailable(index);
        message = change;
        return true;
    }

    if (oldStatus == RES_AVAILABLE) {           // simply leaves the available queue
        available[r.type].remove(index);
        r.status = newStatus;
        message = change;
        return true;
    }

    if (oldStatus != RES_OCCUPIED) {            // Unavailable <-> Maintenance
        r.status = newStatus;
        message = change;
        return true;
    }

    // It goes out of service in the middle of a job: the parcel must not be lost.
    if (!moveJobToWaiting(index, message)) return false;
    ParcelRoute route = r.current.route;
    r.current = Assignment();
    r.status  = newStatus;

    string next;
    assignNext(route, next);                    // try to move a waiting parcel straight away
    message = change + " " + next;
    return true;
}

int ResourceModule::sync() {
    int freed = 0;
    for (int i = 0; i < resourceCount; i++) {
        if (resources[i].status != RES_OCCUPIED) continue;

        const Assignment& job = resources[i].current;
        Parcel* p = intake.findParcel(job.parcelId);
        if (p != nullptr && statusFitsRoute(p->status, job.route)) continue;     // still fine

        // Collected or returned elsewhere: this resource did do the job, so it counts.
        if (p != nullptr && (p->status == COLLECTED || p->status == RETURNED))
            resources[i].transactions++;

        cout << "Resource " << resources[i].resourceId << " freed: parcel " << job.parcelId
             << " was changed or removed by another module.\n";
        makeAvailable(i);
        freed++;
    }
    return freed;
}

// ================================================================
// Display
// ================================================================

static void printHeader() {
    cout << left << setw(9) << "ID" << setw(26) << "Type" << setw(31) << "Location"
         << setw(13) << "Status" << setw(17) << "Current Parcel" << setw(13) << "Request"
         << "Handled\n" << string(116, '-') << "\n";
}

static void printRow(const Resource& r) {
    cout << left << setw(9) << r.resourceId << setw(26) << resourceTypeToString(r.type)
         << setw(31) << r.location << setw(13) << resourceStatusToString(r.status)
         << setw(17) << (r.current.parcelId.empty() ? "-" : r.current.parcelId)
         << setw(13) << (r.current.requestId.empty() ? "-" : r.current.requestId)
         << r.transactions << "\n";
}

void ResourceModule::displayResources() const {
    cout << "\n=== Resource List (" << resourceCount << ") ===\n";
    printHeader();
    for (int i = 0; i < resourceCount; i++) printRow(resources[i]);
}

void ResourceModule::displayAvailability() const {
    cout << "\n=== Current Resource Availability ===\n";
    for (int s = 0; s < RESOURCE_STATUS_COUNT; s++) {
        ResourceStatus status = static_cast<ResourceStatus>(s);
        cout << "\n" << resourceStatusToString(status) << ":\n";
        for (int i = 0; i < resourceCount; i++)
            if (resources[i].status == status) printRow(resources[i]);
    }

    cout << "\nParcels waiting for a resource:\n";
    for (int r = 0; r < ROUTE_HOLD; r++) {
        ParcelRoute route = static_cast<ParcelRoute>(r);
        cout << "  " << left << setw(18) << routeToString(route) << waiting[r].size()
             << " to reassign, " << intake.laneCount(route) << " in lane\n";
    }
}

void ResourceModule::displayUtilisation() const {
    cout << "\n=== Resource Utilisation ===\n";
    int total = 0, busiest = -1, occupied = 0, inService = 0;
    for (int i = 0; i < resourceCount; i++) {
        total += resources[i].transactions;
        if (busiest < 0 || resources[i].transactions > resources[busiest].transactions) busiest = i;
        if (resources[i].status == RES_OCCUPIED) occupied++;
        if (resources[i].status == RES_OCCUPIED || resources[i].status == RES_AVAILABLE) inService++;
    }

    for (int i = 0; i < resourceCount; i++) {
        double share = (total == 0) ? 0.0 : 100.0 * resources[i].transactions / total;
        cout << left << setw(9) << resources[i].resourceId << setw(26) << resourceTypeToString(resources[i].type)
             << setw(5) << resources[i].transactions << fixed << setprecision(1) << share << "%\n";
    }
    cout << "Completed transactions: " << total << "\n"
         << "In use right now: " << occupied << " of " << inService << " resources in service\n";
    if (total > 0) cout << "Busiest resource: " << resources[busiest].resourceId << "\n";
}

// ================================================================
// Menu
// ================================================================

static bool readText(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    out = trim(out);
    return true;
}

// Asks until the answer is a number from 0 to max. Returns false if the input ended.
static bool readNumber(const string& prompt, int max, int& out) {
    string line;
    while (readText(prompt, line)) {
        bool isNumber = (line.size() == 1 && isDigit(line[0]))
                     || (line.size() == 2 && isDigit(line[0]) && isDigit(line[1]));
        if (isNumber && stoi(line) <= max) {
            out = stoi(line);
            return true;
        }
        cout << "Invalid choice. Please enter a number from 0 to " << max << ".\n";
    }
    return false;
}

void ResourceModule::runMenu() {
    while (true) {
        sync();     // catch anything other modules changed since the last action

        cout << "\n===== Resource Management Module =====\n"
             << "1. Register a resource\n"
             << "2. Change a resource's location\n"
             << "3. View all resources\n"
             << "4. View current availability\n"
             << "5. Assign the next waiting parcel on a route\n"
             << "6. Assign a specific parcel\n"
             << "7. Complete a resource's job\n"
             << "8. Release a resource (job not finished)\n"
             << "9. Change a resource's status\n"
             << "10. Utilisation report\n"
             << "0. Back to main menu\n";

        int choice = 0, number = 0;
        string id, text, extra, message;
        if (!readNumber("Enter choice: ", 10, choice)) return;

        switch (choice) {
            case 0:
                return;
            case 1:
                if (!readNumber("Type (1 Counter, 2 Desk, 3 Special, 4 Personnel, 0 Cancel): ", 4, number)
                    || number == 0) break;
                if (!readText("Location (personnel may leave blank): ", text)) return;
                registerResource(static_cast<ResourceType>(number - 1), text, message);
                cout << message << "\n";
                break;
            case 2:
                if (!readText("Resource ID: ", id) || !readText("New location: ", text)) return;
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
                if (!readNumber("Route (1 Collection, 2 Delivery, 3 Special, 4 Return, 0 Cancel): ", 4, number)
                    || number == 0) break;
                assignNext(static_cast<ParcelRoute>(number - 1), message);
                cout << message << "\n";
                break;
            case 6:
                if (!readText("Parcel ID: ", text)
                    || !readText("Request ID (blank if none): ", extra)
                    || !readText("Resource ID (blank to let the system choose): ", id)) return;
                assignParcel(text, extra, id, message);
                cout << message << "\n";
                break;
            case 7:
                if (!readText("Resource ID: ", id)) return;
                complete(id, message);
                cout << message << "\n";
                break;
            case 8:
                if (!readText("Resource ID: ", id)) return;
                release(id, message);
                cout << message << "\n";
                break;
            case 9:
                if (!readText("Resource ID: ", id)) return;
                if (!readNumber("Status (1 Available, 2 Occupied, 3 Unavailable, 4 Maintenance, 0 Cancel): ", 4, number)
                    || number == 0) break;
                if (number == 2) {                  // Occupied always means "has a parcel"
                    if (!readText("Parcel to give it: ", text)) return;
                    assignParcel(text, "", id, message);
                } else {
                    changeStatus(id, static_cast<ResourceStatus>(number - 1), message);
                }
                cout << message << "\n";
                break;
            case 10:
                displayUtilisation();
                break;
        }
    }
}
