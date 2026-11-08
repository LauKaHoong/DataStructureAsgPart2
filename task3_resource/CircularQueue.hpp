// CircularQueue.hpp
// Task 3 - Fixed-size circular queue, written by hand because STL queues are not allowed.
//
// The items live in a plain array. 'front' is the slot of the next item to leave, and
// the next new item goes in slot (front + count) % CAPACITY. The % wraps the index from
// the last slot back to slot 0, so freed slots are reused and nothing has to shift.
//
// 'count' tells empty (0) and full (CAPACITY) apart.
//
// Cost: enqueue, dequeue, peek, isEmpty, isFull: O(1).
//       remove: O(1) if the item is at the front, otherwise O(n).

#ifndef CIRCULAR_QUEUE_HPP
#define CIRCULAR_QUEUE_HPP

template <typename T, int CAPACITY>
class CircularQueue {
private:
    T   items[CAPACITY];
    int front = 0;
    int count = 0;

public:
    bool isEmpty() const { return count == 0; }
    bool isFull()  const { return count == CAPACITY; }
    int  size()    const { return count; }

    // Add at the rear. Returns false if the queue is full.
    bool enqueue(const T& item) {
        if (isFull()) return false;
        items[(front + count) % CAPACITY] = item;
        count++;
        return true;
    }

    // Take the front item out. Returns false if the queue is empty.
    bool dequeue(T& out) {
        if (isEmpty()) return false;
        out = items[front];
        front = (front + 1) % CAPACITY;
        count--;
        return true;
    }

    // Look at the front item without removing it. Returns false if the queue is empty.
    bool peek(T& out) const {
        if (isEmpty()) return false;
        out = items[front];
        return true;
    }

    // Look for an item without changing the queue. O(n). Copies the stored item into 'out'.
    bool find(const T& value, T& out) const {
        for (int i = 0; i < count; i++) {
            const T& item = items[(front + i) % CAPACITY];
            if (item == value) { out = item; return true; }
        }
        return false;
    }

    // Visit every item from front to rear without changing the queue.
    template <typename F>
    void forEach(F visit) const {
        for (int i = 0; i < count; i++) visit(items[(front + i) % CAPACITY]);
    }

    // Remove one item from anywhere. Every other item leaves the front and rejoins at
    // the rear, one full turn, so they keep their order. Returns false if not found.
    bool remove(const T& value) {
        T item;
        if (peek(item) && item == value) return dequeue(item);

        bool found = false;
        int  total = count;
        for (int i = 0; i < total; i++) {
            dequeue(item);
            if (!found && item == value) found = true;
            else                         enqueue(item);
        }
        return found;
    }
};

#endif
