#ifndef REQUEST_PRIORITY_QUEUE_HPP
#define REQUEST_PRIORITY_QUEUE_HPP
#include "../shared/Request.hpp"

using namespace std;

class RequestPriorityQueue {
    struct Node {
        const ServiceRequest* request;
        Node* next;
        explicit Node(const ServiceRequest& r) : request(&r), next(nullptr) {}
    };
    Node* head = nullptr;
public:
    RequestPriorityQueue() = default;
    RequestPriorityQueue(const RequestPriorityQueue&) = delete;
    RequestPriorityQueue& operator=(const RequestPriorityQueue&) = delete;
    ~RequestPriorityQueue() { clear(); }
    void clear() { while (head) { Node* old = head; head = head->next; delete old; } }
    void insert(const ServiceRequest& request) {
        Node** link = &head;
        while (*link && !requestBefore(request, *(*link)->request)) link = &(*link)->next;
        Node* node = new Node(request);
        node->next = *link; *link = node;
    }
    const ServiceRequest* peek() const { return head ? head->request : nullptr; }
    void remove(const string& id) {
        Node** link = &head;
        while (*link && (*link)->request->requestId != id) link = &(*link)->next;
        if (*link) { Node* old = *link; *link = old->next; delete old; }
    }
    template<class F> void forEach(F visit) const {
        for (Node* n = head; n; n = n->next) visit(*n->request);
    }
};
#endif
