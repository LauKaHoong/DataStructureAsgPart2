// ResourceLink.hpp
// Connects Task 2 (service requests) and Task 3 (resources). main.cpp calls this once,
// after both modules are created. Neither module includes the other's code.
//
//   Task 2 starts a request    -> Task 3 assigns the longest-idle suitable resource
//   Task 2 completes a request -> Task 3 frees the resource and counts a transaction
//   Task 2 cancels a request   -> Task 3 frees the resource (no transaction)
//   Task 3 checks a request    -> asks Task 2 whether it is still Processing

#ifndef RESOURCE_LINK_HPP
#define RESOURCE_LINK_HPP

#include <string>
#include "ResourceModule.hpp"
#include "../task2_service/ServiceModule.hpp"

inline void connectServiceAndResources(ServiceModule& services, ResourceModule& resources) {
    resources.setRequestLookup([&services](const std::string& requestId, Assignment& job) {
        const ServiceRequest* r = services.findRequest(requestId);
        if (r == nullptr || r->status != RequestStatus::PROCESSING) return false;
        job.requestId = r->requestId;
        job.parcelId  = r->parcelId;
        job.route     = ServiceModule::serviceRoute(r->serviceType);
        return true;
    });

    services.setResourceHooks(
        [&resources](const ServiceRequest& r, std::string& message) {
            return resources.assignRequest(r.requestId, r.parcelId,
                                           ServiceModule::serviceRoute(r.serviceType), message);
        },
        [&resources](const std::string& requestId, bool completed, std::string& message) {
            resources.finishRequest(requestId, completed, message);
        });

    // After a restart: give saved resources their requests back, and put any other
    // request that is still in progress in the waiting line for its route.
    services.forEachRequest([&resources](const ServiceRequest& r) {
        if (r.status != RequestStatus::PROCESSING) return;
        Assignment job;
        job.requestId = r.requestId;
        job.parcelId  = r.parcelId;
        job.route     = ServiceModule::serviceRoute(r.serviceType);
        resources.resumeRequest(job);
    });
    resources.sync();       // frees saved resources whose request was closed
}

#endif
