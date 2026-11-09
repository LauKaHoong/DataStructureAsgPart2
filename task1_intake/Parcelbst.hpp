#ifndef PARCEL_BST_HPP
#define PARCEL_BST_HPP

#include <algorithm>
#include <iostream>
#include <string>
#include "Parcel.hpp"

using namespace std;

class ParcelBST {
private:
    struct Node {
        Parcel parcel;
        Node* left;
        Node* right;

        // Create a node.
        explicit Node(const Parcel& p) : parcel(p), left(nullptr), right(nullptr) {}
    };

    Node* root;
    int count;

    // Delete a tree and its child nodes.
    static void destroy(Node* node) {
        if (node == nullptr)
            return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    // Remove a tree node without moving other parcel records.
    static Node* removeFrom(Node* node, const string& id, bool& removed) {
        if (node == nullptr)
            return nullptr;

        if (id < node->parcel.parcelId) {
            node->left = removeFrom(node->left, id, removed);
            return node;
        }
        if (id > node->parcel.parcelId) {
            node->right = removeFrom(node->right, id, removed);
            return node;
        }

        removed = true;

        if (node->left == nullptr) {
            Node* replacement = node->right;
            delete node;
            return replacement;
        }

        if (node->right == nullptr) {
            Node* replacement = node->left;
            delete node;
            return replacement;
        }

        Node* successorParent = node;
        Node* successor = node->right;
        while (successor->left != nullptr) {
            successorParent = successor;
            successor = successor->left;
        }

        if (successorParent != node) {

            successorParent->left = successor->right;
            successor->right = node->right;
        }
        successor->left = node->left;

        delete node;
        return successor;
    }

    // Visit parcels in ID order.
    template <typename Func>
    static void inOrder(const Node* node, Func& visit) {
        if (node == nullptr)
            return;
        inOrder(node->left, visit);
        visit(node->parcel);
        inOrder(node->right, visit);
    }

    // Find the height of a subtree.
    static int heightOf(const Node* node) {
        if (node == nullptr)
            return 0;
        return 1 + max(heightOf(node->left), heightOf(node->right));
    }

    // Print the tree sideways.
    static void printSideways(const Node* node, int depth) {
        if (node == nullptr)
            return;
        printSideways(node->right, depth + 1);
        cout << string(depth * 6, ' ') << node->parcel.parcelId << "\n";
        printSideways(node->left, depth + 1);
    }

public:
    // Exchange stored data with another collection.
    void swap(ParcelBST& other) {
        std::swap(root, other.root);
        std::swap(count, other.count);
    }

    // Start with an empty parcel tree.
    ParcelBST() : root(nullptr), count(0) {}

    // Release the stored nodes.
    ~ParcelBST() {
        clear();
    }

    ParcelBST(const ParcelBST&) = delete;
    ParcelBST& operator=(const ParcelBST&) = delete;

    // Check whether the collection is empty.
    bool isEmpty() const {
        return root == nullptr;
    }

    // Get the number of stored items.
    int size() const {
        return count;
    }

    // Get the tree height.
    int height() const {
        return heightOf(root);
    }

    // Insert an item in its correct position.
    bool insert(const Parcel& p) {
        Node* parent = nullptr;
        Node* current = root;

        while (current != nullptr) {
            parent = current;
            if (p.parcelId < current->parcel.parcelId)
                current = current->left;
            else if (p.parcelId > current->parcel.parcelId)
                current = current->right;
            else
                return false;
        }

        Node* node = new Node(p);
        if (parent == nullptr)
            root = node;
        else if (p.parcelId < parent->parcel.parcelId)
            parent->left = node;
        else
            parent->right = node;
        count++;
        return true;
    }

    // Find a parcel in the tree.
    Parcel* search(const string& id) {
        Node* current = root;
        while (current != nullptr) {
            if (id < current->parcel.parcelId)
                current = current->left;
            else if (id > current->parcel.parcelId)
                current = current->right;
            else
                return &current->parcel;
        }
        return nullptr;
    }

    // Find a parcel in the tree.
    const Parcel* search(const string& id) const {
        const Node* current = root;
        while (current != nullptr) {
            if (id < current->parcel.parcelId)
                current = current->left;
            else if (id > current->parcel.parcelId)
                current = current->right;
            else
                return &current->parcel;
        }
        return nullptr;
    }

    // Check whether an ID is stored.
    bool contains(const string& id) const {
        return search(id) != nullptr;
    }

    // Update a parcel stored in the tree.
    bool update(const Parcel& p) {
        Parcel* stored = search(p.parcelId);
        if (stored == nullptr)
            return false;
        *stored = p;
        return true;
    }

    // Remove an item from the collection.
    bool remove(const string& id) {
        bool removed = false;
        root = removeFrom(root, id, removed);
        if (removed)
            count--;
        return removed;
    }

    // Visit each stored item.
    template <typename Func>
    void forEach(Func visit) const {
        inOrder(root, visit);
    }

    // Display the parcel tree.
    void displayStructure() const {
        if (root == nullptr) {
            cout << "(empty tree)\n";
            return;
        }
        printSideways(root, 0);
    }

    // Remove all stored nodes.
    void clear() {
        destroy(root);
        root = nullptr;
        count = 0;
    }
};

#endif
