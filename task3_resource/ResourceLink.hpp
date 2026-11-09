#ifndef RESOURCE_LINK_HPP
#define RESOURCE_LINK_HPP

#include <string>
#include "ResourceModule.hpp"
#include "../task2_service/ServiceModule.hpp"

// Connect request processing to resource allocation.
inline void connectServiceAndResources(ServiceModule& services, ResourceModule& resources) {
    resources.setRequestLookup([&services](const std::string& requestId, Assignment& job) {
        const ServiceRequest* r = services.findRequest(requestId);
        if (r == nullptr || r->status != RequestStatus::PROCESSING)
            return false;
        job.requestId = r->requestId;
        job.parcelId = r->parcelId;
        job.route = ServiceModule::serviceRoute(r->serviceType);
        return true;
    });

    services.setResourceHook([&resources](const ServiceRequest& r, const ServiceRequest* previous,
                                          std::string& snapshot, std::string& message) {
        if (r.status == RequestStatus::PROCESSING && previous &&
            previous->status == RequestStatus::PENDING) {
            if (!resources.assignRequest(r.requestId, r.parcelId,
                                         ServiceModule::serviceRoute(r.serviceType), message,
                                         false))
                return false;
        } else if (previous && previous->status == RequestStatus::PROCESSING &&
                   !isActiveRequest(r)) {
            const bool completed =
                r.status == RequestStatus::COMPLETED || r.status == RequestStatus::RETURNED;
            if (!resources.finishRequest(r.requestId, completed, message, false))
                return false;
        }
        snapshot = resources.serialize();
        return true;
    });

    services.forEachRequest([&resources](const ServiceRequest& r) {
        if (r.status != RequestStatus::PROCESSING)
            return;
        Assignment job;
        job.requestId = r.requestId;
        job.parcelId = r.parcelId;
        job.route = ServiceModule::serviceRoute(r.serviceType);
        resources.resumeRequest(job);
    });
    resources.sync();
}

#endif
