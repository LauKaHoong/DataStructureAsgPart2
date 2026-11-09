#ifndef ACTION_STACK_HPP
#define ACTION_STACK_HPP

#include <string>
#include "Parcel.hpp"

using namespace std;

enum UndoAction {
    UNDO_REGISTERED,         // a parcel was registered; undoing removes it again
    UNDO_DETAILS_UPDATED     // a parcel's details were edited; undoing restores the old ones
};

struct UndoRecord {
    UndoAction action = UNDO_REGISTERED;
    Parcel     parcel;       // UNDO_DETAILS_UPDATED: the details before the edit
                             // UNDO_REGISTERED: the parcel as registered
};

class ActionStack {
private:
    struct Node {
        UndoRecord record;
        Node*      below;                       // the node under this one
        Node(const UndoRecord& r, Node* b) : record(r), below(b) {}
    };

    Node* top;
    int   count;

public:
    ActionStack() : top(nullptr), count(0) {}
    ~ActionStack() { clear(); }

    // The stack owns its nodes, so copying is switched off (same reason as ParcelQueue).
    ActionStack(const ActionStack&) = delete;
    ActionStack& operator=(const ActionStack&) = delete;

    bool isEmpty() const { return top == nullptr; }
    int  size()    const { return count; }

    // Put a record on top. O(1)
    void push(const UndoRecord& record) {
        top = new Node(record, top);
        count++;
    }

    // Take the top record off and give it back in 'out'. O(1)
    // Returns false (and changes nothing) if the stack is empty.
    bool pop(UndoRecord& out) {
        if (top == nullptr) return false;
        Node* old = top;
        out = old->record;
        top = old->below;
        delete old;
        count--;
        return true;
    }

    // Look at the top record without removing it. O(1)
    bool peek(UndoRecord& out) const {
        if (top == nullptr) return false;
        out = top->record;
        return true;
    }

    // Remove everything.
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