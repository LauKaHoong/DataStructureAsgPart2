#ifndef INTAKE_PERSISTENCE_HPP
#define INTAKE_PERSISTENCE_HPP

#include "../Helper/DatabaseHelper.hpp"
#include <stdexcept>

using namespace std;

namespace {
const char* parcelHeader =
    "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested";
const char* routeHeader = "parcel_id|route|queue_position";
const char* typeKeys[] = {"STANDARD_PARCEL", "LARGE_PARCEL", "FRAGILE_PARCEL", "DOCUMENT",
                          "SPECIAL_HANDLING_PARCEL"};
const char* statusKeys[] = {"RECEIVED",         "PENDING",   "PROCESSING", "READY_FOR_COLLECTION",
                            "OUT_FOR_DELIVERY", "COLLECTED", "RETURNED",   "MISSING",
                            "CANCELLED",        "ON_HOLD"};
const char* routeKeys[] = {"COLLECTION", "DELIVERY", "SPECIAL_HANDLING",
                           "RETURN",     "HOLD",     "INTAKE_PENDING"};

// Find the enum position for a saved value.
template <size_t N>
int keyIndex(const string& value, const char* const (&keys)[N]) {
    for (size_t i = 0; i < N; ++i)
        if (value == keys[i])
            return static_cast<int>(i);
    throw runtime_error("Unknown database value: " + value);
}

// Copy a prepared file and check for write errors.
void checkedCopy(const string& from, const string& to) {
    ifstream input(from.c_str(), ios::binary);
    if (!input)
        throw runtime_error("Cannot read " + from);
    ofstream output(to.c_str(), ios::binary);
    if (!output)
        throw runtime_error("Cannot write " + to);
    output << input.rdbuf();
    output.close();
    if (input.bad() || !output)
        throw runtime_error("File copy failed: " + from);
}

// Finish an interrupted save using its prepared files.
void recoverIntake(const string& directory) {
    const string journal = directory + "/intake.transaction";
    ifstream marker(journal.c_str());
    if (!marker)
        return;
    string mode;
    getline(marker, mode);
    marker.close();
    const char* files[] = {"parcels.txt", "parcel_routes.txt", "service_requests.txt",
                           "resources.txt"};
    if (mode != "with-resources" && mode != "with-services" &&
        mode != "Prepared parcel and route tables")
        throw runtime_error("Invalid database transaction marker: " + journal);
    int fileCount = 2;
    if (mode == "with-resources")
        fileCount = 4;
    else if (mode == "with-services")
        fileCount = 3;
    for (int i = 0; i < fileCount; ++i) {
        const string target = directory + "/" + files[i];
        checkedCopy(target + ".next", target + ".commit");
        if (!DatabaseHelper::replaceFile(target + ".commit", target))
            throw runtime_error("Cannot commit " + target + "; restart to retry recovery.");
    }
    if (remove(journal.c_str()) != 0)
        throw runtime_error("Cannot finish database transaction: " + journal);
}
}

// Load parcels and recover any unfinished save.
IntakeModule::IntakeModule(const string& directory) : databaseDirectory(directory) {
    recoverIntake(databaseDirectory);
    loadDatabase();
}

// Load and validate parcels and route queues.
void IntakeModule::loadDatabase() {
    ParcelBST loaded;
    ParcelQueue queues[PARCEL_ROUTE_COUNT + 1];
    DatabaseReader reader;
    string error;
    if (!reader.open(databaseDirectory + "/parcels.txt", parcelHeader, error))
        throw runtime_error(error);
    string fields[8];
    DatabaseReader::Result result;
    while ((result = reader.readRow(fields, error)) == DatabaseReader::ROW) {
        Parcel p;
        p.parcelId = fields[0];
        p.recipientId = fields[1];
        p.recipientName = fields[2];
        p.deliveryCompany = fields[3];
        p.parcelType = static_cast<ParcelType>(keyIndex(fields[4], typeKeys));
        p.arrivalDateTime = fields[5];
        p.status = static_cast<ParcelStatus>(keyIndex(fields[6], statusKeys));
        if (fields[7] != "0" && fields[7] != "1")
            throw runtime_error("Invalid delivery flag for " + p.parcelId);
        p.deliveryRequested = fields[7] == "1";
        if (!validateParcel(p, error))
            throw runtime_error(p.parcelId + ": " + error);
        if (!loaded.insert(p))
            throw runtime_error("Duplicate parcel: " + p.parcelId);
    }
    if (result == DatabaseReader::ERROR)
        throw runtime_error(error);
    if (!reader.open(databaseDirectory + "/parcel_routes.txt", routeHeader, error))
        throw runtime_error(error);
    string row[3];
    while ((result = reader.readRow(row, error)) == DatabaseReader::ROW) {
        const Parcel* p = loaded.search(row[0]);
        if (!p)
            throw runtime_error("Route references missing parcel: " + row[0]);
        const int route = keyIndex(row[1], routeKeys);
        if (row[2] != to_string(queues[route].size() + 1))
            throw runtime_error("Invalid queue position for " + row[0]);
        for (int i = 0; i <= PARCEL_ROUTE_COUNT; ++i)
            if (queues[i].contains(row[0]))
                throw runtime_error("Duplicate queue entry: " + row[0]);
        if (isTerminalStatus(p->status) || (route == PARCEL_ROUTE_COUNT && p->status != PENDING) ||
            (route == ROUTE_HOLD && p->status != ON_HOLD) ||
            (route < ROUTE_HOLD && p->status != PROCESSING && p->status != READY_FOR_COLLECTION &&
             p->status != OUT_FOR_DELIVERY))
            throw runtime_error("Queue/status mismatch for " + row[0]);
        queues[route].enqueue(row[0]);
    }
    if (result == DatabaseReader::ERROR)
        throw runtime_error(error);
    loaded.forEach([&](const Parcel& p) {
        if ((p.status == PENDING && !queues[PARCEL_ROUTE_COUNT].contains(p.parcelId)) ||
            (p.status == ON_HOLD && !queues[ROUTE_HOLD].contains(p.parcelId)))
            throw runtime_error("Missing queue entry for " + p.parcelId);
    });
    registry.swap(loaded);
    pending.swap(queues[PARCEL_ROUTE_COUNT]);
    for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i)
        lanes[i].swap(queues[i]);
}

// Prepare linked tables and commit them together.
void IntakeModule::saveDatabase(const string* requests, const string* resources) const {
    // shortcut: one running application; add locking before supporting multiple writers.
    const string parcelPath = databaseDirectory + "/parcels.txt.next";
    const string routePath = databaseDirectory + "/parcel_routes.txt.next";
    ofstream parcels(parcelPath.c_str(), ios::binary);
    ofstream routes(routePath.c_str(), ios::binary);
    if (!parcels || !routes)
        throw runtime_error("Cannot prepare database save.");
    parcels << parcelHeader << '\n';
    registry.forEach([&](const Parcel& p) {
        parcels << p.parcelId << '|' << p.recipientId << '|' << p.recipientName << '|'
                << p.deliveryCompany << '|' << typeKeys[p.parcelType] << '|' << p.arrivalDateTime
                << (p.arrivalDateTime.size() == 16 ? ":00" : "") << '|' << statusKeys[p.status]
                << '|' << (p.deliveryRequested ? 1 : 0) << '\n';
    });
    routes << routeHeader << '\n';
    auto writeQueue = [&](const ParcelQueue& queue, const char* route) {
        int position = 0;
        queue.forEach(
            [&](const string& id) { routes << id << '|' << route << '|' << ++position << '\n'; });
    };
    writeQueue(pending, "INTAKE_PENDING");
    for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i)
        writeQueue(lanes[i], routeKeys[i]);
    parcels.close();
    routes.close();
    if (!parcels || !routes)
        throw runtime_error("Database save failed before commit.");
    if (requests) {
        ofstream services((databaseDirectory + "/service_requests.txt.next").c_str(), ios::binary);
        services << *requests;
        services.close();
        if (!services)
            throw runtime_error("Cannot prepare service records; no commit performed.");
    }
    if (resources) {
        ofstream output((databaseDirectory + "/resources.txt.next").c_str(), ios::binary);
        output << *resources;
        output.close();
        if (!output)
            throw runtime_error("Cannot prepare resource records; no commit performed.");
    }
    const string journalPath = databaseDirectory + "/intake.transaction";
    ofstream journal((journalPath + ".prepared").c_str());
    if (resources)
        journal << "with-resources\n";
    else if (requests)
        journal << "with-services\n";
    else
        journal << "Prepared parcel and route tables\n";
    journal.close();
    if (!journal)
        throw runtime_error("Cannot create database transaction marker.");
    if (!DatabaseHelper::replaceFile(journalPath + ".prepared", journalPath))
        throw runtime_error("Cannot publish database transaction marker.");
    recoverIntake(databaseDirectory);
}

// Validate and save linked parcel, request and resource changes.
bool IntakeModule::commitServiceChange(const string& id, ParcelStatus target, ParcelRoute takeRoute,
                                       ParcelRoute putRoute, const string& requests,
                                       string& message,
                                       function<bool(string&, string&)> prepareResources) {
    Parcel* p = registry.search(id);
    if (!p) {
        message = "Parcel not found: " + id;
        return false;
    }
    if (target != p->status && !checkTransition(*p, target, message))
        return false;
    if (takeRoute < 0 || takeRoute > PARCEL_ROUTE_COUNT || putRoute < 0 ||
        putRoute > PARCEL_ROUTE_COUNT) {
        message = "Invalid service route.";
        return false;
    }
    if (takeRoute != PARCEL_ROUTE_COUNT) {
        string front;
        if (!lanes[takeRoute].peek(front) || front != id) {
            message = "Parcel is not at the front of the selected route.";
            return false;
        }
    }
    if (putRoute != PARCEL_ROUTE_COUNT &&
        !((putRoute == ROUTE_COLLECTION && target == READY_FOR_COLLECTION) ||
          (putRoute == ROUTE_DELIVERY && (target == PROCESSING || target == OUT_FOR_DELIVERY)) ||
          ((putRoute == ROUTE_SPECIAL_HANDLING || putRoute == ROUTE_RETURN) &&
           target == PROCESSING))) {
        message = "Service route does not match parcel status.";
        return false;
    }
    string resources;

    if (prepareResources && !prepareResources(resources, message))
        return false;
    p->status = target;
    if (takeRoute != PARCEL_ROUTE_COUNT || putRoute != PARCEL_ROUTE_COUNT ||
        isTerminalStatus(target))
        removeFromAllLanes(id);
    if (isTerminalStatus(target))
        pending.removeId(id);
    if (putRoute != PARCEL_ROUTE_COUNT)
        lanes[putRoute].enqueue(id);
    saveDatabase(&requests, prepareResources ? &resources : nullptr);
    return true;
}

#endif
