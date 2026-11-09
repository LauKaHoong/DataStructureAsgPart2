#ifndef CIRCULAR_QUEUE_HPP
#define CIRCULAR_QUEUE_HPP

template <typename T, int CAPACITY>
class CircularQueue {
private:
    T items[CAPACITY];
    int front = 0;
    int count = 0;

public:
    // Check whether the collection is empty.
    bool isEmpty() const {
        return count == 0;
    }

    // Check whether the queue has reached its capacity.
    bool isFull() const {
        return count == CAPACITY;
    }

    // Get the number of stored items.
    int size() const {
        return count;
    }

    // Add an item at the back.
    bool enqueue(const T& item) {
        if (isFull())
            return false;
        items[(front + count) % CAPACITY] = item;
        count++;
        return true;
    }

    // Remove the item at the front.
    bool dequeue(T& out) {
        if (isEmpty())
            return false;
        out = items[front];
        front = (front + 1) % CAPACITY;
        count--;
        return true;
    }

    // Read the next item without removing it.
    bool peek(T& out) const {
        if (isEmpty())
            return false;
        out = items[front];
        return true;
    }

    // Find a stored item.
    bool find(const T& value, T& out) const {
        for (int i = 0; i < count; i++) {
            const T& item = items[(front + i) % CAPACITY];
            if (item == value) {
                out = item;
                return true;
            }
        }
        return false;
    }

    // Visit each stored item.
    template <typename F>
    void forEach(F visit) const {
        for (int i = 0; i < count; i++)
            visit(items[(front + i) % CAPACITY]);
    }

    // Remove an item from the collection.
    bool remove(const T& value) {
        T item;
        if (peek(item) && item == value)
            return dequeue(item);

        bool found = false;
        int total = count;
        for (int i = 0; i < total; i++) {
            dequeue(item);
            if (!found && item == value)
                found = true;
            else
                enqueue(item);
        }
        return found;
    }
};

#endif
