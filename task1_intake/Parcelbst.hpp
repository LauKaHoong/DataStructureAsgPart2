// ParcelBST.hpp
// Part 4 - Binary search tree registry for Task 1 (Parcel Intake, Sorting and Processing Module)
//
// This is the MASTER store of every parcel. It is keyed by Parcel ID:
//   - IDs that come BEFORE a node's ID (alphabetically) go in its left subtree,
//   - IDs that come AFTER go in its right subtree.
// Reading the tree "left, node, right" (in-order) therefore gives the parcels
// sorted by Parcel ID.
//
// Cost (n = number of parcels):
//   insert / search / update / remove: O(h), where h is the height of the tree.
//   A well-mixed tree has h around log2(n); IDs inserted already in order give a
//   tree that is a straight line, h = n (the worst case). Courier tracking
//   numbers arrive in mixed order, which is why they make a good key.
//
// Other parts of the system get at parcels with search(), which returns a pointer
// to the stored record. remove() relinks nodes instead of copying records, so a
// pointer to a DIFFERENT parcel stays valid after a remove. A pointer to the parcel
// that was removed is, of course, no longer valid.

#ifndef PARCEL_BST_HPP
#define PARCEL_BST_HPP

#include <algorithm>
#include <iostream>
#include <string>
#include "Parcel.hpp"

class ParcelBST {
private:
    struct Node {
        Parcel parcel;
        Node*  left;
        Node*  right;
        explicit Node(const Parcel& p) : parcel(p), left(nullptr), right(nullptr) {}
    };

    Node* root;
    int   count;

    // ---------- private helpers (recursive) ----------

    // Delete a node and everything under it (children first, then the node).
    static void destroy(Node* node) {
        if (node == nullptr) return;
        destroy(node->left);
        destroy(node->right);
        delete node;
    }

    // Remove the node with this ID from the subtree under 'node'.
    // Returns the new top of that subtree. Sets 'removed' to true if it was found.
    static Node* removeFrom(Node* node, const std::string& id, bool& removed) {
        if (node == nullptr) return nullptr;                 // not found

        if (id < node->parcel.parcelId) {
            node->left = removeFrom(node->left, id, removed);
            return node;
        }
        if (id > node->parcel.parcelId) {
            node->right = removeFrom(node->right, id, removed);
            return node;
        }

        // Found it.
        removed = true;

        // Case 1 and 2: no left child -> the right child (or nothing) takes its place.
        if (node->left == nullptr) {
            Node* replacement = node->right;
            delete node;
            return replacement;
        }
        // No right child -> the left child takes its place.
        if (node->right == nullptr) {
            Node* replacement = node->left;
            delete node;
            return replacement;
        }

        // Case 3: two children.
        // The successor is the smallest ID in the right subtree. It is the next ID
        // in sorted order, so it can take this node's place and the tree stays valid.
        Node* successorParent = node;
        Node* successor       = node->right;
        while (successor->left != nullptr) {
            successorParent = successor;
            successor       = successor->left;
        }

        if (successorParent != node) {
            // Successor is deeper: lift it out, giving its right child to its old parent.
            successorParent->left = successor->right;
            successor->right      = node->right;
        }
        successor->left = node->left;

        delete node;
        return successor;
    }

    // Left, node, right: IDs come out in sorted order.
    template <typename Func>
    static void inOrder(const Node* node, Func& visit) {
        if (node == nullptr) return;
        inOrder(node->left, visit);
        visit(node->parcel);
        inOrder(node->right, visit);
    }

    static int heightOf(const Node* node) {
        if (node == nullptr) return 0;
        return 1 + std::max(heightOf(node->left), heightOf(node->right));
    }

    // Prints the tree turned on its side: right subtree on top, root on the left.
    static void printSideways(const Node* node, int depth) {
        if (node == nullptr) return;
        printSideways(node->right, depth + 1);
        std::cout << std::string(depth * 6, ' ') << node->parcel.parcelId << "\n";
        printSideways(node->left, depth + 1);
    }

public:
    void swap(ParcelBST& other) {
        std::swap(root, other.root);
        std::swap(count, other.count);
    }
    ParcelBST() : root(nullptr), count(0) {}

    ~ParcelBST() { clear(); }

    // The tree owns its nodes, so copying is switched off (same reason as ParcelQueue).
    ParcelBST(const ParcelBST&) = delete;
    ParcelBST& operator=(const ParcelBST&) = delete;

    bool isEmpty() const { return root == nullptr; }
    int  size()    const { return count; }

    // Height = number of levels (an empty tree is 0, a single node is 1).
    int height() const { return heightOf(root); }

    // Add a parcel. Returns false (and changes nothing) if that Parcel ID already exists.
    bool insert(const Parcel& p) {
        Node* parent  = nullptr;
        Node* current = root;

        while (current != nullptr) {
            parent = current;
            if (p.parcelId < current->parcel.parcelId)       current = current->left;
            else if (p.parcelId > current->parcel.parcelId)  current = current->right;
            else                                             return false;   // duplicate
        }

        Node* node = new Node(p);
        if (parent == nullptr)                            root = node;
        else if (p.parcelId < parent->parcel.parcelId)    parent->left = node;
        else                                              parent->right = node;
        count++;
        return true;
    }

    // Find a parcel by ID. Returns a pointer to the stored record, or nullptr.
    Parcel* search(const std::string& id) {
        Node* current = root;
        while (current != nullptr) {
            if (id < current->parcel.parcelId)       current = current->left;
            else if (id > current->parcel.parcelId)  current = current->right;
            else                                     return &current->parcel;
        }
        return nullptr;
    }

    const Parcel* search(const std::string& id) const {
        const Node* current = root;
        while (current != nullptr) {
            if (id < current->parcel.parcelId)       current = current->left;
            else if (id > current->parcel.parcelId)  current = current->right;
            else                                     return &current->parcel;
        }
        return nullptr;
    }

    bool contains(const std::string& id) const {
        return search(id) != nullptr;
    }

    // Replace the stored record that has the same Parcel ID with this one.
    // The ID is the tree's key, so it can't be changed this way.
    // Returns false if no parcel has that ID.
    bool update(const Parcel& p) {
        Parcel* stored = search(p.parcelId);
        if (stored == nullptr) return false;
        *stored = p;
        return true;
    }

    // Remove a parcel by ID. Returns false if it isn't there.
    bool remove(const std::string& id) {
        bool removed = false;
        root = removeFrom(root, id, removed);
        if (removed) count--;
        return removed;
    }

    // Visit every parcel in sorted Parcel ID order WITHOUT changing the tree.
    // Example:  tree.forEach([](const Parcel& p) { printParcel(p); });
    template <typename Func>
    void forEach(Func visit) const {
        inOrder(root, visit);
    }

    // Draw the tree sideways (for checking and for report screenshots).
    void displayStructure() const {
        if (root == nullptr) {
            std::cout << "(empty tree)\n";
            return;
        }
        printSideways(root, 0);
    }

    void clear() {
        destroy(root);
        root  = nullptr;
        count = 0;
    }
};

#endif 
