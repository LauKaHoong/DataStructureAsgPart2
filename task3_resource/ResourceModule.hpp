// ResourceModule.hpp
// Task 3 - Collection Counter and Delivery Resource Management Module
//
// Main idea: each resource type has a CIRCULAR QUEUE of its Available resources.
//   - Assigning takes the resource at the front, which has been idle the longest.
//   - A resource that becomes free again joins at the rear.
// Work is therefore shared evenly, and choosing a resource is O(1).
//
// Every job is a Task 2 service request. Task 2 owns the request and the parcel status:
//   - starting a request asks this module for a resource (assignRequest), and the request
//     stays Pending in Task 2 if no suitable resource is free;
//   - completing, cancelling or failing a request frees its resource (finishRequest).
// This module never changes a parcel's status or Task 1's route queues.
//
// A request that loses its resource while in progress (released, or the resource went
// out of service) waits in a second circular queue, one per route, until staff reassign it.
// New requests on that route are refused until those waiting requests have a resource.
//
// Rule kept at all times:
//   a resource is in its type's queue  <=>  its status is Available
//   a resource has a current request   <=>  its status is Occupied
//
// Resources are saved to <database>/resources.txt after every change.

#ifndef RESOURCE_MODULE_HPP
#define RESOURCE_MODULE_HPP

#include <functional>
#include <string>
#include "CircularQueue.hpp"
#include "IntakeModule.hpp"
#include "Resource.hpp"

const int MAX_RESOURCES_PER_TYPE = 20;
const int MAX_RESOURCES          = MAX_RESOURCES_PER_TYPE * RESOURCE_TYPE_COUNT;
const int MAX_WAITING            = 100;

class ResourceModule {
public:
    // Loads <database>/resources.txt. Throws runtime_error if the file is missing or invalid,
    // like Task 1 does for its own files.
    explicit ResourceModule(IntakeModule& intakeModule);

    // Task 2 supplies this so Task 3 can check a request without depending on Task 2's code.
    // It returns true and fills in 'job' only if the request exists and is Processing.
    using RequestLookup = std::function<bool(const std::string& requestId, Assignment& job)>;
    void setRequestLookup(RequestLookup lookup) { processingRequest = lookup; }

    // Called once at start-up for every Processing request, after setRequestLookup.
    // A request already held by a saved resource gets its details back; any other
    // request waits for a resource on its route.
    void resumeRequest(const Assignment& job);

    // Every operation below returns false and explains why in 'message' if it is refused.

    bool registerResource(ResourceType type, const std::string& location, std::string& message);
    bool updateLocation(const std::string& resourceId, const std::string& location, std::string& message);
    int  loadSampleResources();                 // returns how many were added

    // Task 2 calls these.
    bool assignRequest(const std::string& requestId, const std::string& parcelId, ParcelRoute route,
                       std::string& message);   // request is starting: the longest-idle resource
    bool finishRequest(const std::string& requestId, bool completed, std::string& message);

    // Staff actions for requests that lost their resource.
    bool assignWaiting(const std::string& requestId, const std::string& resourceId, std::string& message);
    bool assignNextWaiting(ParcelRoute route, std::string& message);

    bool release(const std::string& resourceId, std::string& message);   // job not finished
    bool changeStatus(const std::string& resourceId, ResourceStatus newStatus, std::string& message);

    // Frees any resource whose request is no longer Processing in Task 2 and drops such
    // requests from the waiting lines. Returns how many resources were freed.
    int sync();

    const Resource* findResource(const std::string& resourceId) const;
    const Resource* findByRequest(const std::string& requestId) const;
    int  waitingCount(ParcelRoute route) const { return waiting[route].size(); }

    void displayResources() const;
    void displayAvailability() const;
    void displayUtilisation() const;
    void runMenu();

private:
    IntakeModule& intake;
    std::string   filePath;
    RequestLookup processingRequest;

    Resource resources[MAX_RESOURCES];
    int      resourceCount = 0;
    int      typeCount[RESOURCE_TYPE_COUNT] = {};

    CircularQueue<int, MAX_RESOURCES_PER_TYPE> available[RESOURCE_TYPE_COUNT];   // array indexes
    CircularQueue<Assignment, MAX_WAITING>     waiting[PARCEL_ROUTE_COUNT];

    int  findIndex(const std::string& resourceId) const;
    int  findHolder(const std::string& requestId, const std::string& parcelId) const;
    bool isWaiting(const std::string& requestId, const std::string& parcelId) const;
    int  chooseResource(ParcelRoute route, std::string& message) const;
    int  checkChosen(const std::string& resourceId, ParcelRoute route, std::string& message) const;
    void occupy(int index, const Assignment& job);
    bool moveJobToWaiting(int index, std::string& message);
    void makeAvailable(int index);

    void load();
    void save() const;
};

#endif
