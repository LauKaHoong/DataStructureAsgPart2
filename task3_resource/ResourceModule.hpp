// ResourceModule.hpp
// Task 3 - Collection Counter and Delivery Resource Management Module
//
// Main idea: each resource type has a CIRCULAR QUEUE of its Available resources.
//   - Assigning takes the resource at the front, which has been idle the longest.
//   - A resource that becomes free again joins at the rear.
// Work is therefore shared evenly, and choosing a resource is O(1).
//
// Parcels that lose their resource wait in a second circular queue, one per route.
// Those parcels go before any new parcel from Task 1's lane for that route.
//
// Rule kept at all times:
//   a resource is in its type's queue  <=>  its status is Available
//   a resource has a current parcel    <=>  its status is Occupied

#ifndef RESOURCE_MODULE_HPP
#define RESOURCE_MODULE_HPP

#include <string>
#include "CircularQueue.hpp"
#include "IntakeModule.hpp"
#include "Resource.hpp"

const int MAX_RESOURCES_PER_TYPE = 20;
const int MAX_RESOURCES          = MAX_RESOURCES_PER_TYPE * RESOURCE_TYPE_COUNT;
const int MAX_WAITING            = 100;

class ResourceModule {
public:
    explicit ResourceModule(IntakeModule& intakeModule) : intake(intakeModule) {}

    // Every operation below returns false and explains why in 'message' if it is refused.

    bool registerResource(ResourceType type, const std::string& location, std::string& message);
    bool updateLocation(const std::string& resourceId, const std::string& location, std::string& message);
    int  loadSampleResources();                 // returns how many were added

    // Gives a parcel to a resource. Every check is in here.
    // Leave resourceId empty to let the allocation rules choose. requestId may be empty.
    bool assign(const std::string& parcelId, const std::string& requestId, ParcelRoute route,
                const std::string& resourceId, std::string& message);

    bool assignNext(ParcelRoute route, std::string& message);    // next waiting parcel on this route
    bool assignParcel(const std::string& parcelId, const std::string& requestId,
                      const std::string& resourceId, std::string& message);   // works out the route

    bool complete(const std::string& resourceId, std::string& message);  // job finished
    bool release(const std::string& resourceId, std::string& message);   // job not finished
    bool changeStatus(const std::string& resourceId, ResourceStatus newStatus, std::string& message);

    // Frees any resource whose parcel was changed or removed by another module.
    // Returns how many were freed.
    int sync();

    const Resource* findResource(const std::string& resourceId) const;

    void displayResources() const;
    void displayAvailability() const;
    void displayUtilisation() const;
    void runMenu();

private:
    IntakeModule& intake;

    Resource resources[MAX_RESOURCES];
    int      resourceCount = 0;
    int      typeCount[RESOURCE_TYPE_COUNT] = {};

    CircularQueue<int, MAX_RESOURCES_PER_TYPE> available[RESOURCE_TYPE_COUNT];   // array indexes
    CircularQueue<Assignment, MAX_WAITING>     waiting[PARCEL_ROUTE_COUNT];

    int  findIndex(const std::string& resourceId) const;
    int  findHolder(const std::string& parcelId, const std::string& requestId) const;
    int  chooseResource(ParcelRoute route, std::string& message) const;
    int  checkChosen(const std::string& resourceId, ParcelRoute route, std::string& message) const;
    bool canStart(const std::string& parcelId, ParcelRoute route);
    bool findNextJob(ParcelRoute route, Assignment& job);
    bool moveJobToWaiting(int index, std::string& message);
    void makeAvailable(int index);
};

#endif
