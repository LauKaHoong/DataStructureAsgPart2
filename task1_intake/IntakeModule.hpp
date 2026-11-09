#ifndef INTAKE_MODULE_HPP
#define INTAKE_MODULE_HPP

#include <string>
#include <functional>
#include "Parcel.hpp"
#include "Parcelbst.hpp"
#include "Parcelqueue.hpp"
#include "ParcelRoute.hpp"
#include "ActionStack.hpp"

using namespace std;

struct ProcessOutcome {
    bool processed = false;
    string message;
    string parcelId;
    ParcelRoute route = ROUTE_COLLECTION;
    string reason;
    ParcelStatus finalStatus = PENDING;
};

class IntakeModule {
public:
    explicit IntakeModule(const string& directory = "Database");

    // Get the database folder.
    const string& databasePath() const {
        return databaseDirectory;
    }

    // Connect parcel checks to service history.
    void setServiceGuards(function<bool(const string&)> active,
                          function<bool(const string&)> referenced) {
        activeService = active;
        referencedByService = referenced;
    }

    bool commitServiceChange(const string& id, ParcelStatus target, ParcelRoute takeRoute,
                             ParcelRoute putRoute, const string& requests, string& message,
                             function<bool(string&, string&)> prepareResources = {});

    enum RegisterResult { REGISTER_OK, REGISTER_INVALID, REGISTER_DUPLICATE };

    RegisterResult registerParcel(const Parcel& input, string& message);

    Parcel* findParcel(const string& parcelId);

    // Count all registered parcels.
    int totalParcels() const {
        return registry.size();
    }

    // Count parcels waiting for intake processing.
    int pendingCount() const {
        return pending.size();
    }

    bool updateParcelStatus(const string& parcelId, ParcelStatus newStatus, string& message);
    bool updateParcelStatus(const string& parcelId, ParcelStatus newStatus);

    bool updateParcelDetails(const Parcel& updated, string& message);

    bool removeParcel(const string& parcelId, string& message);

    bool undoLastChange(string& message);

    // Count the available undo records.
    int undoCount() const {
        return undoStack.size();
    }

    int statusCount(ParcelStatus status) const;

    ProcessOutcome processNext(const string& now);
    ProcessOutcome processNext();

    Parcel* takeFromLane(ParcelRoute route);

    int laneCount(ParcelRoute route) const;
    bool peekLane(ParcelRoute route, string& parcelId) const;

    // Check whether a parcel is waiting in a route.
    bool isInRoute(const string& id) const {
        for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i)
            if (lanes[i].contains(id))
                return true;
        return pending.contains(id);
    }

    void displayPending() const;
    void displayAllParcels() const;
    void displayRouteQueues() const;
    void displayByStatus(ParcelStatus status) const;
    void showParcel(const string& parcelId) const;

    void runMenu();

private:
    string databaseDirectory;
    void loadDatabase();
    void saveDatabase(const string* requests = nullptr, const string* resources = nullptr) const;
    function<bool(const string&)> activeService;
    function<bool(const string&)> referencedByService;
    ParcelBST registry;
    ParcelQueue pending;
    ParcelQueue lanes[PARCEL_ROUTE_COUNT];
    ActionStack undoStack;

    bool checkTransition(const Parcel& p, ParcelStatus to, string& message) const;
    bool checkEditable(const Parcel& p, string& message) const;
    bool checkRemovable(const Parcel& p, string& message) const;

    bool changeStatus(Parcel& p, ParcelStatus to, string& message);
    void removeFromAllLanes(const string& parcelId);

    bool askExistingParcel(string& parcelId) const;
    void registerParcelInteractive();
    void processNextInteractive();
    void updateDetailsInteractive();
    void changeStatusInteractive(int forcedTarget);
    void removeInteractive();
    void statusViewInteractive();
    void undoInteractive();

    void maintainMenu();
    void processMenu();
    void updateMenu();
    void exceptionMenu();
};

#endif
