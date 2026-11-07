#ifndef INTAKE_MODULE_HPP
#define INTAKE_MODULE_HPP

#include <string>
#include "Parcel.hpp"
#include "Parcelbst.hpp"
#include "Parcelqueue.hpp"
#include "ParcelRoute.hpp"

struct ProcessOutcome {
    bool         processed   = false;      
    std::string  message;                  
    std::string  parcelId;
    ParcelRoute  route       = ROUTE_COLLECTION;
    std::string  reason;                   
    ParcelStatus finalStatus = PENDING;    
};

class IntakeModule {
public:
    explicit IntakeModule(const std::string& directory = "Database");
    enum RegisterResult {
        REGISTER_OK,
        REGISTER_INVALID,       
        REGISTER_DUPLICATE      
    };

    RegisterResult registerParcel(const Parcel& input, std::string& message);

    Parcel* findParcel(const std::string& parcelId);

    int totalParcels() const { return registry.size(); }
    int pendingCount() const { return pending.size(); }

    bool updateParcelStatus(const std::string& parcelId, ParcelStatus newStatus, std::string& message);
    bool updateParcelStatus(const std::string& parcelId, ParcelStatus newStatus);

    bool updateParcelDetails(const Parcel& updated, std::string& message);

    bool removeParcel(const std::string& parcelId, std::string& message);

    int statusCount(ParcelStatus status) const;       

    ProcessOutcome processNext(const std::string& now);
    ProcessOutcome processNext();                    

    Parcel* takeFromLane(ParcelRoute route);

    int  laneCount(ParcelRoute route) const;
    bool peekLane(ParcelRoute route, std::string& parcelId) const;

    void displayPending() const;                      
    void displayAllParcels() const;                   
    void displayRouteQueues() const;                  
    void displayByStatus(ParcelStatus status) const;  
    void showParcel(const std::string& parcelId) const;   

    void runMenu();

private:
    std::string databaseDirectory;
    void loadDatabase();
    void saveDatabase() const;
    ParcelBST   registry;
    ParcelQueue pending;
    ParcelQueue lanes[PARCEL_ROUTE_COUNT];

    bool checkTransition(const Parcel& p, ParcelStatus to, std::string& message) const;
    bool checkEditable(const Parcel& p, std::string& message) const;
    bool checkRemovable(const Parcel& p, std::string& message) const;

    bool changeStatus(Parcel& p, ParcelStatus to, std::string& message);
    void removeFromAllLanes(const std::string& parcelId);

    bool askExistingParcel(std::string& parcelId) const;
    void registerParcelInteractive();
    void processNextInteractive();
    void updateDetailsInteractive();
    void changeStatusInteractive(int forcedTarget);
    void removeInteractive();
    void statusViewInteractive();

    void maintainMenu();       
    void processMenu();        
    void updateMenu();         
    void exceptionMenu();      
};

#endif 
