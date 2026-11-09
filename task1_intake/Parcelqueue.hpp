#ifndef PARCEL_QUEUE_HPP
#define PARCEL_QUEUE_HPP

#include <iostream>
#include <string>
#include <utility>

using namespace std;

class ParcelQueue {
private:
    struct Node {
        string parcelId;
        Node* next;

        // Create a node.
        explicit Node(const string& id) : parcelId(id), next(nullptr) {}
    };

    Node* head;
    Node* tail;
    int count;

public:
    // Exchange stored data with another collection.
    void swap(ParcelQueue& other) {
        std::swap(head, other.head);
        std::swap(tail, other.tail);
        std::swap(count, other.count);
    }

    // Start with an empty parcel queue.
    ParcelQueue() : head(nullptr), tail(nullptr), count(0) {}

    // Release the stored nodes.
    ~ParcelQueue() {
        clear();
    }

    ParcelQueue(const ParcelQueue&) = delete;
    ParcelQueue& operator=(const ParcelQueue&) = delete;

    // Check whether the collection is empty.
    bool isEmpty() const {
        return head == nullptr;
    }

    // Get the number of stored items.
    int size() const {
        return count;
    }

    // Add an item at the back.
    void enqueue(const string& parcelId) {
        Node* node = new Node(parcelId);
        if (tail == nullptr) {
            head = tail = node;
        } else {
            tail->next = node;
            tail = node;
        }
        count++;
    }

    // Remove the item at the front.
    bool dequeue(string& out) {
        if (head == nullptr)
            return false;

        Node* old = head;
        out = old->parcelId;
        head = head->next;
        if (head == nullptr)
            tail = nullptr;
        delete old;
        count--;
        return true;
    }

    // Read the next item without removing it.
    bool peek(string& out) const {
        if (head == nullptr)
            return false;
        out = head->parcelId;
        return true;
    }

    // Check whether an ID is stored.
    bool contains(const string& parcelId) const {
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            if (cur->parcelId == parcelId)
                return true;
        return false;
    }

    // Remove a parcel ID from the queue.
    bool removeId(const string& parcelId) {
        Node* prev = nullptr;
        Node* cur = head;
        while (cur != nullptr && cur->parcelId != parcelId) {
            prev = cur;
            cur = cur->next;
        }
        if (cur == nullptr)
            return false;

        if (prev == nullptr)
            head = cur->next;
        else
            prev->next = cur->next;

        if (cur == tail)
            tail = prev;

        delete cur;
        count--;
        return true;
    }

    // Visit each stored item.
    template <typename Func>
    void forEach(Func visit) const {
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            visit(cur->parcelId);
    }

    // Display the queue contents.
    void display(const string& title) const {
        cout << title << " (" << count << ")\n";
        if (head == nullptr) {
            cout << "  (empty)\n";
            return;
        }
        int position = 1;
        for (Node* cur = head; cur != nullptr; cur = cur->next)
            cout << "  " << position++ << ". " << cur->parcelId << "\n";
    }

    // Remove all stored nodes.
    void clear() {
        while (head != nullptr) {
            Node* next = head->next;
            delete head;
            head = next;
        }
        tail = nullptr;
        count = 0;
    }
};

#endif
