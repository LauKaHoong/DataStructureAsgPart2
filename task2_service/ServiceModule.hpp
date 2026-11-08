#ifndef SERVICE_MODULE_HPP
#define SERVICE_MODULE_HPP
#include "../task1_intake/IntakeModule.hpp"

using namespace std;
#include "RequestList.hpp"
#include "RequestPriorityQueue.hpp"

class ServiceModule {
public:
    explicit ServiceModule(IntakeModule& intake);
    ~ServiceModule();
    bool createFromRoute(ParcelRoute route, string& message, const string& now = "");
    bool startNext(bool staffConfirmed, string& message, const string& now = "");
    bool completeRequest(const string& id, const string& recipientId,
                         string& message, const string& now = "");
    bool cancelRequest(const string& id, const string& reason,
                       string& message, const string& now = "");
    bool recordFailedDelivery(const string& id, const string& reason,
                              string& message, const string& now = "");
    bool createRedelivery(const string& parcelId, string& message,
                          const string& now = "");
    const ServiceRequest* findRequest(const string& id) const { return records.find(id); }
    const ServiceRequest* peekNext() const { return pending.peek(); }
    bool hasActiveRequest(const string& parcelId) const;
    bool hasRequest(const string& parcelId) const;
    void displayActive() const;
    void displayHistory() const;
    void displayAll() const;
    void displayPending() const;
    static void displayRequest(const ServiceRequest& request);
    void runMenu();

    // Task 3 connects here (see task3_resource/ResourceLink.hpp). Without these hooks,
    // requests start without a resource, as before.
    // assign: called when a request starts; returning false leaves the request Pending.
    // release: called after a Processing request is completed (true) or cancelled (false).
    using AssignHook  = function<bool(const ServiceRequest& request, string& message)>;
    using ReleaseHook = function<void(const string& requestId, bool completed, string& message)>;
    void setResourceHooks(AssignHook assign, ReleaseHook release) {
        assignResource = assign; releaseResource = release;
    }
    template<class F> void forEachRequest(F visit) const { records.forEach(visit); }
    static ParcelRoute serviceRoute(ServiceType type);

private:
    IntakeModule& intake;
    AssignHook  assignResource;
    ReleaseHook releaseResource;
    RequestList records;
    RequestPriorityQueue pending;
    void loadRequests();
    void rebuildQueue();
    bool validateRequest(const ServiceRequest& r, string& error) const;
    string serialize(const ServiceRequest& changed, bool insert) const;
    bool commit(const ServiceRequest& changed, bool insert, ParcelStatus status,
                ParcelRoute take, ParcelRoute put, string& message);
    bool newRequest(const Parcel& parcel, ServiceType type, ServiceRequest& request,
                    string& message, const string& now) const;
    bool eligible(const ServiceRequest& request, const Parcel& parcel) const;
    static bool timestamp(const string& input, string& out, string& message);
    static bool reasonValid(const string& reason);
    void createMenu();
    void viewMenu();
    void processMenu();
    void cancelMenu();
    void redeliveryMenu();
};
#endif
