#ifndef REQUEST_LIST_HPP
#define REQUEST_LIST_HPP
#include "../shared/Request.hpp"

using namespace std;

class RequestList {
    struct Node {
        ServiceRequest value;
        Node* next;

        // Create a node.
        explicit Node(const ServiceRequest& request) : value(request), next(nullptr) {}
    };

    Node* head = nullptr;
    Node* tail = nullptr;

public:
    RequestList() = default;
    RequestList(const RequestList&) = delete;
    RequestList& operator=(const RequestList&) = delete;

    // Release the stored nodes.
    ~RequestList() {
        while (head) {
            Node* old = head;
            head = head->next;
            delete old;
        }
    }

    // Find a stored item.
    ServiceRequest* find(const string& id) const {
        for (Node* n = head; n; n = n->next)
            if (n->value.requestId == id)
                return &n->value;
        return nullptr;
    }

    // Add a request to the history list.
    ServiceRequest& add(const ServiceRequest& request) {
        Node* node = new Node(request);
        if (tail)
            tail->next = node;
        else
            head = node;
        tail = node;
        return node->value;
    }

    // Visit each stored item.
    template <class F>
    void forEach(F visit) const {
        for (Node* n = head; n; n = n->next)
            visit(n->value);
    }
};
#endif
