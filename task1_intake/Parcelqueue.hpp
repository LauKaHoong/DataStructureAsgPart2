#ifndef PARCEL_QUEUE_HPP
#define PARCEL_QUEUE_HPP

#include <iostream>
#include <string>
#include <utility>

class ParcelQueue {
private:
    struct Node {
        std::string parcelId;
        Node*       next;
        explicit Node(const std::string& id) : parcelId(id), next(nullptr) {}
    };

    Node* head;     // front of the queue (next to leave)
    Node* tail;     // back of the queue (last to arrive)
    int   count;

public:
    void swap(ParcelQueue& other) {
        std::swap(head, other.head);
        std::swap(tail, other.tail);
        std::swap(count, other.count);
    }
    ParcelQueue() : head(nullptr), tail(nullptr), count(0) {}

    ~ParcelQueue() { clear(); }

    // A queue owns its nodes, so copying it would make two queues delete the
    // same memory. Copying is switched off on purpose.
    ParcelQueue(const ParcelQueue&) = delete;
    ParcelQueue& operator=(const ParcelQueue&) = delete;

    bool isEmpty() const { return head == nullptr; }
    int  size()    const { return count; }

    // Add a parcel ID at the back. O(1)
    void enqueue(const std::string& parcelId) {
        Node* node = new Node(parcelId);
        if (tail == nullptr) {          // queue was empty
            head = tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
        count++;
    }

    // Take the front parcel ID out and give it back in 'out'. O(1)
    // Returns false (and changes nothing) if the queue is empty.
    bool dequeue(std::string& out) {
        if (head == nullptr) return false;

        Node* old = head;
        out = old->parcelId;
        head = head->next;
        if (head == nullptr) tail = nullptr;   // queue just became empty
        delete old;
        count--;
        return true;
    }

    // Look at the front parcel ID without removing it. O(1)
    // Returns false if the queue is empty.
    bool peek(std::string& out) const {
        if (head == nullptr) return false;
        out = head->parcelId;
        return true;
    }

    // Is this ID somewhere in the queue? O(n)
    bool contains(const std::string& parcelId) const {
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            if (cur->parcelId == parcelId) return true;
        return false;
    }

    // Remove one ID from ANYWHERE in the queue (front, middle or back). O(n)
    // Needed when a pending parcel is cancelled or reported missing.
    // Returns false if the ID is not in the queue.
    bool removeId(const std::string& parcelId) {
        Node* prev = nullptr;
        Node* cur  = head;
        while (cur != nullptr && cur->parcelId != parcelId) {
            prev = cur;
            cur  = cur->next;
        }
        if (cur == nullptr) return false;       // not found

        if (prev == nullptr) head = cur->next;  // removing the front
        else                 prev->next = cur->next;

        if (cur == tail) tail = prev;           // removing the back: move tail

        delete cur;
        count--;
        return true;
    }

    // Visit every ID from front to back WITHOUT removing anything.
    // Example:  q.forEach([](const std::string& id) { std::cout << id << "\n"; });
    template <typename Func>
    void forEach(Func visit) const {
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            visit(cur->parcelId);
    }

    // Quick list of IDs (Part 5 prints full parcel details using forEach instead).
    void display(const std::string& title) const {
        std::cout << title << " (" << count << ")\n";
        if (head == nullptr) {
            std::cout << "  (empty)\n";
            return;
        }
        int position = 1;
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            std::cout << "  " << position++ << ". " << cur->parcelId << "\n";
    }

    // Remove everything.
    void clear() {
        while (head != nullptr) {
            Node* next = head->next;
            delete head;
            head = next;
        }
        tail  = nullptr;
        count = 0;
    }
};

#endif
