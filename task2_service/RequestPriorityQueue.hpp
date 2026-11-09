#ifndef REQUEST_PRIORITY_QUEUE_HPP
#define REQUEST_PRIORITY_QUEUE_HPP
#include "../shared/Request.hpp"

using namespace std;

class RequestPriorityQueue {
    struct Node {
        const ServiceRequest* request;
        Node* next;

        // Create a node.
        explicit Node(const ServiceRequest& r) : request(&r), next(nullptr) {}
    };

    Node* head = nullptr;

public:
    RequestPriorityQueue() = default;
    RequestPriorityQueue(const RequestPriorityQueue&) = delete;
    RequestPriorityQueue& operator=(const RequestPriorityQueue&) = delete;

    // Release the stored nodes.
    ~RequestPriorityQueue() {
        clear();
    }

    // Remove all stored nodes.
    void clear() {
        while (head) {
            Node* old = head;
            head = head->next;
            delete old;
        }
    }

    // Insert an item in its correct position.
    void insert(const ServiceRequest& request) {
        Node** link = &head;
        while (*link && !requestBefore(request, *(*link)->request))
            link = &(*link)->next;
        Node* node = new Node(request);
        node->next = *link;
        *link = node;
    }

    // Read the next item without removing it.
    const ServiceRequest* peek() const {
        return head ? head->request : nullptr;
    }

    // Remove an item from the collection.
    void remove(const string& id) {
        Node** link = &head;
        while (*link && (*link)->request->requestId != id)
            link = &(*link)->next;
        if (*link) {
            Node* old = *link;
            *link = old->next;
            delete old;
        }
    }

    // Visit each stored item.
    template <class F>
    void forEach(F visit) const {
        for (Node* n = head; n; n = n->next)
            visit(*n->request);
    }
};
#endif
