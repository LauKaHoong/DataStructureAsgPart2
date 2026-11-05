#ifndef PARCEL_CLASSIFIER_HPP
#define PARCEL_CLASSIFIER_HPP

#include <string>
#include "DateTimeUtil.hpp"
#include "Parcel.hpp"
#include "ParcelRoute.hpp"
#include "Validator.hpp"

const int UNCLAIMED_LIMIT_DAYS = 7;

inline ParcelRoute classifyParcel(const Parcel& p, const std::string& now, std::string& reason) {
    // Rule 1: bad data
    std::string problem;
    if (!validateParcel(p, problem)) {
        reason = "The record failed its check (" + problem + ") so it is held for investigation.";
        return ROUTE_HOLD;
    }

    // Rule 2: waited too long
    long waited = daysBetween(p.arrivalDateTime, now);
    if (waited > UNCLAIMED_LIMIT_DAYS) {
        reason = "It has waited " + std::to_string(waited) + " days since arrival (limit is "
                 + std::to_string(UNCLAIMED_LIMIT_DAYS) + "), so it is returned to the sender.";
        return ROUTE_RETURN;
    }

    // Rule 3: needs extra care
    if (p.parcelType == FRAGILE_PARCEL) {
        reason = "Fragile parcels need special handling.";
        return ROUTE_SPECIAL_HANDLING;
    }
    if (p.parcelType == SPECIAL_HANDLING_PARCEL) {
        reason = "This parcel was marked for special handling.";
        return ROUTE_SPECIAL_HANDLING;
    }

    if (p.deliveryRequested) {
        reason = "The recipient requested campus delivery.";
        return ROUTE_DELIVERY;
    }
    if (p.parcelType == LARGE_PARCEL) {
        reason = "Large parcels are delivered because they are hard to carry from the counter.";
        return ROUTE_DELIVERY;
    }

    reason = "Standard route: the recipient collects it at the counter.";
    return ROUTE_COLLECTION;
}

#endif