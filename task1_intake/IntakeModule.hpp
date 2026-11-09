#ifndef INTAKE_MODULE_HPP
#define INTAKE_MODULE_HPP

#include <string>

using namespace std;
#include <functional>
#include "Parcel.hpp"
#include "Parcelbst.hpp"
#include "Parcelqueue.hpp"
#include "ParcelRoute.hpp"
#include "ActionStack.hpp"

struct ProcessOutcome {
    bool         processed   = false;      
    string  message;                  
    string  parcelId;
    ParcelRoute  route       = ROUTE_COLLECTION;
    string  reason;                   
    ParcelStatus finalStatus = PENDING;    
};

class IntakeModule {
public:
    explicit IntakeModule(const string& directory = "Database");
    const string& databasePath() const { return databaseDirectory; }
    void setServiceGuards(function<bool(const string&)> active,
                          function<bool(const string&)> referenced) {
        activeService = active; referencedByService = referenced;
    }
    bool commitServiceChange(const string& id, ParcelStatus target,
        ParcelRoute takeRoute, ParcelRoute putRoute, const string& requests,
        string& message);
    enum RegisterResult {
        REGISTER_OK,
        REGISTER_INVALID,       
        REGISTER_DUPLICATE      
    };

    RegisterResult registerParcel(const Parcel& input, string& message);

    Parcel* findParcel(const string& parcelId);

    int totalParcels() const { return registry.size(); }
    int pendingCount() const { return pending.size(); }

    bool updateParcelStatus(const string& parcelId, ParcelStatus newStatus, string& message);
    bool updateParcelStatus(const string& parcelId, ParcelStatus newStatus);

    bool updateParcelDetails(const Parcel& updated, string& message);

    bool removeParcel(const string& parcelId, string& message);

    // Undo the most recent registration or details update (last in, first out).
    // Returns false, with the reason in 'message', if nothing can be undone.
    bool undoLastChange(string& message);
    int  undoCount() const { return undoStack.size(); }

    int statusCount(ParcelStatus status) const;       

    ProcessOutcome processNext(const string& now);
    ProcessOutcome processNext();                    

    Parcel* takeFromLane(ParcelRoute route);

    int  laneCount(ParcelRoute route) const;
    bool peekLane(ParcelRoute route, string& parcelId) const;
    bool isInRoute(const string& id) const {
        for (int i = 0; i < PARCEL_ROUTE_COUNT; ++i) if (lanes[i].contains(id)) return true;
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
    void saveDatabase(const string* requests = nullptr) const;
    function<bool(const string&)> activeService;
    function<bool(const string&)> referencedByService;
    ParcelBST   registry;
    ParcelQueue pending;
    ParcelQueue lanes[PARCEL_ROUTE_COUNT];
    ActionStack undoStack;      // recent registrations and detail updates, newest on top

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
