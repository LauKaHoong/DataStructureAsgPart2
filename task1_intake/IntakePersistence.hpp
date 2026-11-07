#ifndef INTAKE_PERSISTENCE_HPP
#define INTAKE_PERSISTENCE_HPP

// Included only by IntakeModule.cpp; persistence stays behind the module API.
#include "../Helper/DatabaseHelper.hpp"
#include <stdexcept>

namespace {
const char* parcelHeader = "parcel_id|recipient_id|recipient_name|delivery_company|parcel_type|arrival_datetime|parcel_status|delivery_requested";
const char* routeHeader = "parcel_id|route|queue_position";
const char* typeKeys[] = {"STANDARD_PARCEL", "LARGE_PARCEL", "FRAGILE_PARCEL", "DOCUMENT", "SPECIAL_HANDLING_PARCEL"};
const char* statusKeys[] = {"RECEIVED", "PENDING", "PROCESSING", "READY_FOR_COLLECTION", "OUT_FOR_DELIVERY", "COLLECTED", "RETURNED", "MISSING", "CANCELLED", "ON_HOLD"};
const char* routeKeys[] = {"COLLECTION", "DELIVERY", "SPECIAL_HANDLING", "RETURN", "HOLD", "INTAKE_PENDING"};

template <std::size_t N>
int keyIndex(const std::string& value, const char* const (&keys)[N]) {
    for (std::size_t i = 0; i < N; ++i)
        if (value == keys[i]) return static_cast<int>(i);
    throw std::runtime_error("Unknown database value: " + value);
}

void checkedCopy(const std::string& from, const std::string& to) {
    std::ifstream input(from.c_str(), std::ios::binary);
    if (!input) throw std::runtime_error("Cannot read " + from);
    std::ofstream output(to.c_str(), std::ios::binary);
    if (!output) throw std::runtime_error("Cannot write " + to);
    output << input.rdbuf();
    output.close();
    if (input.bad() || !output) throw std::runtime_error("File copy failed: " + from);
}

// Replay both prepared tables; keeping .next files makes replay repeatable.
void recoverIntake(const std::string& directory) {
    const std::string journal = directory + "/intake.transaction";
    std::ifstream marker(journal.c_str());
    if (!marker) return;
    marker.close();
    const char* files[] = {"parcels.txt", "parcel_routes.txt"};
    for (const char* file : files) {
        const std::string target = directory + "/" + file;
        checkedCopy(target + ".next", target + ".commit");
        if (!DatabaseHelper::replaceFile(target + ".commit", target))
            throw std::runtime_error("Cannot commit " + target + "; restart to retry recovery.");
    }
    if (std::remove(journal.c_str()) != 0)
        throw std::runtime_error("Cannot finish database transaction: " + journal);
}
}

IntakeModule::IntakeModule(const std::string& directory) : databaseDirectory(directory) {
    recoverIntake(databaseDirectory);
    loadDatabase();
}

void IntakeModule::loadDatabase() {
    ParcelBST loaded;
    ParcelQueue queues[PARCEL_ROUTE_COUNT + 1];
    DatabaseReader reader;
    std::string error;
    if (!reader.open(databaseDirectory + "/parcels.txt", parcelHeader, error))
        throw std::runtime_error(error);
    std::string fields[8];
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
            throw std::runtime_error("Invalid delivery flag for " + p.parcelId);
        p.deliveryRequested = fields[7] == "1";
        if (!validateParcel(p, error)) throw std::runtime_error(p.parcelId + ": " + error);
        if (!loaded.insert(p)) throw std::runtime_error("Duplicate parcel: " + p.parcelId);
    }
    if (result == DatabaseReader::ERROR) throw std::runtime_error(error);
    if (!reader.open(databaseDirectory + "/parcel_routes.txt", routeHeader, error))
        throw std::runtime_error(error);
    std::string row[3];
    while ((result = reader.readRow(row, error)) == DatabaseReader::ROW) {
        const Parcel* p = loaded.search(row[0]);
        if (!p) throw std::runtime_error("Route references missing parcel: " + row[0]);
        const int route = keyIndex(row[1], routeKeys);
        if (row[2] != std::to_string(queues[route].size() + 1))
            throw std::runtime_error("Invalid queue position for " + row[0]);
        for (int i = 0; i <= PARCEL_ROUTE_COUNT; ++i)
            if (queues[i].contains(row[0])) throw std::runtime_error("Duplicate queue entry: " + row[0]);
        if (isTerminalStatus(p->status) ||
            (route == PARCEL_ROUTE_COUNT && p->status != PENDING) ||
            (route == ROUTE_HOLD && p->status != ON_HOLD) ||
            (route < ROUTE_HOLD && p->status != PROCESSING &&
             p->status != READY_FOR_COLLECTION && p->status != OUT_FOR_DELIVERY))
            throw std::runtime_error("Queue/status mismatch for " + row[0]);
        queues[route].enqueue(row[0]);
    }
    if (result == DatabaseReader::ERROR) throw std::runtime_error(error);
    loaded.forEach([&](const Parcel& p) {
        if ((p.status == PENDING && !queues[PARCEL_ROUTE_COUNT].contains(p.parcelId)) ||
            (p.status == ON_HOLD && !queues[ROUTE_HOLD].contains(p.parcelId)))
            throw std::runtime_error("Missing queue entry for " + p.parcelId);
    });
    registry.swap(loaded);
    pending.swap(queues[PARCEL_ROUTE_COUNT]);
    for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i) lanes[i].swap(queues[i]);
}

void IntakeModule::saveDatabase() const {
    // shortcut: one running application; add locking before supporting multiple writers.
    const std::string parcelPath = databaseDirectory + "/parcels.txt.next";
    const std::string routePath = databaseDirectory + "/parcel_routes.txt.next";
    std::ofstream parcels(parcelPath.c_str(), std::ios::binary);
    std::ofstream routes(routePath.c_str(), std::ios::binary);
    if (!parcels || !routes) throw std::runtime_error("Cannot prepare database save.");
    parcels << parcelHeader << '\n';
    registry.forEach([&](const Parcel& p) {
        parcels << p.parcelId << '|' << p.recipientId << '|' << p.recipientName << '|'
                << p.deliveryCompany << '|' << typeKeys[p.parcelType] << '|'
                << p.arrivalDateTime << (p.arrivalDateTime.size() == 16 ? ":00" : "")
                << '|' << statusKeys[p.status] << '|' << (p.deliveryRequested ? 1 : 0) << '\n';
    });
    routes << routeHeader << '\n';
    auto writeQueue = [&](const ParcelQueue& queue, const char* route) {
        int position = 0;
        queue.forEach([&](const std::string& id) {
            routes << id << '|' << route << '|' << ++position << '\n';
        });
    };
    writeQueue(pending, "INTAKE_PENDING");
    for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i) writeQueue(lanes[i], routeKeys[i]);
    parcels.close();
    routes.close();
    if (!parcels || !routes) throw std::runtime_error("Database save failed before commit.");
    const std::string journalPath = databaseDirectory + "/intake.transaction";
    std::ofstream journal(journalPath.c_str());
    journal << "Prepared parcel and route tables\n";
    journal.close();
    if (!journal) throw std::runtime_error("Cannot create database transaction marker.");
    recoverIntake(databaseDirectory);
}

#endif
