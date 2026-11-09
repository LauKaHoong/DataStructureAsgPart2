#ifndef ACTION_STACK_HPP
#define ACTION_STACK_HPP

#include <string>
#include "Parcel.hpp"

using namespace std;

enum UndoAction { UNDO_REGISTERED, UNDO_DETAILS_UPDATED };

struct UndoRecord {
    UndoAction action = UNDO_REGISTERED;
    Parcel parcel;
};

class ActionStack {
private:
    struct Node {
        UndoRecord record;
        Node* below;

        // Create a node.
        Node(const UndoRecord& r, Node* b) : record(r), below(b) {}
    };

    Node* top;
    int count;

public:
    // Start with an empty undo stack.
    ActionStack() : top(nullptr), count(0) {}

    // Release the stored nodes.
    ~ActionStack() {
        clear();
    }

    ActionStack(const ActionStack&) = delete;
    ActionStack& operator=(const ActionStack&) = delete;

    // Check whether the collection is empty.
    bool isEmpty() const {
        return top == nullptr;
    }

    // Get the number of stored items.
    int size() const {
        return count;
    }

    // Save an undo record.
    void push(const UndoRecord& record) {
        top = new Node(record, top);
        count++;
    }

    // Remove the most recent undo record.
    bool pop(UndoRecord& out) {
        if (top == nullptr)
            return false;
        Node* old = top;
        out = old->record;
        top = old->below;
        delete old;
        count--;
        return true;
    }

    // Read the next item without removing it.
    bool peek(UndoRecord& out) const {
        if (top == nullptr)
            return false;
        out = top->record;
        return true;
    }

    // Remove all stored nodes.
    void clear() {
        while (top != nullptr) {
            Node* below = top->below;
            delete top;
            top = below;
        }
        count = 0;
    }
};

#endif
