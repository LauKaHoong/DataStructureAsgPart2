#ifndef RESOURCE_MODULE_HPP
#define RESOURCE_MODULE_HPP

#include <functional>
#include <string>
#include "CircularQueue.hpp"
#include "IntakeModule.hpp"
#include "Resource.hpp"

const int MAX_RESOURCES_PER_TYPE = 20;
const int MAX_RESOURCES = MAX_RESOURCES_PER_TYPE * RESOURCE_TYPE_COUNT;
const int MAX_WAITING = 100;

class ResourceModule {
public:
    explicit ResourceModule(IntakeModule& intakeModule);

    using RequestLookup = std::function<bool(const std::string& requestId, Assignment& job)>;

    // Connect the resource module to request lookup.
    void setRequestLookup(RequestLookup lookup) {
        processingRequest = lookup;
    }

    void resumeRequest(const Assignment& job);

    bool registerResource(ResourceType type, const std::string& location, std::string& message);
    bool updateLocation(const std::string& resourceId, const std::string& location,
                        std::string& message);
    int loadSampleResources();

    bool assignRequest(const std::string& requestId, const std::string& parcelId, ParcelRoute route,
                       std::string& message, bool saveImmediately = true);
    bool finishRequest(const std::string& requestId, bool completed, std::string& message,
                       bool saveImmediately = true);
    std::string serialize() const;

    bool assignWaiting(const std::string& requestId, const std::string& resourceId,
                       std::string& message);
    bool assignNextWaiting(ParcelRoute route, std::string& message);

    bool release(const std::string& resourceId, std::string& message);
    bool changeStatus(const std::string& resourceId, ResourceStatus newStatus,
                      std::string& message);

    int sync();

    const Resource* findResource(const std::string& resourceId) const;
    const Resource* findByRequest(const std::string& requestId) const;

    // Count requests waiting for a resource.
    int waitingCount(ParcelRoute route) const {
        return waiting[route].size();
    }

    void displayResources() const;
    void displayAvailability() const;
    void displayUtilisation() const;
    void runMenu();

private:
    std::string filePath;
    RequestLookup processingRequest;

    Resource resources[MAX_RESOURCES];
    int resourceCount = 0;
    int typeCount[RESOURCE_TYPE_COUNT] = {};

    CircularQueue<int, MAX_RESOURCES_PER_TYPE> available[RESOURCE_TYPE_COUNT];
    CircularQueue<Assignment, MAX_WAITING> waiting[PARCEL_ROUTE_COUNT];

    int findIndex(const std::string& resourceId) const;
    int findHolder(const std::string& requestId, const std::string& parcelId) const;
    bool isWaiting(const std::string& requestId, const std::string& parcelId) const;
    int chooseResource(ParcelRoute route, std::string& message) const;
    int checkChosen(const std::string& resourceId, ParcelRoute route, std::string& message) const;
    void occupy(int index, const Assignment& job);
    bool moveJobToWaiting(int index, std::string& message);
    void makeAvailable(int index);

    void load();
    void save() const;
};

#endif
