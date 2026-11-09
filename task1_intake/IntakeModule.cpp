#include "IntakeModule.hpp"
#include <functional>
#include <iomanip>
#include <iostream>
#include "DateTimeUtil.hpp"
#include "ParcelClassifier.hpp"
#include "StatusRules.hpp"
#include "Validator.hpp"
#include "IntakePersistence.hpp"

using namespace std;

static const char* PARCEL_ID_RULE =
    "Parcel ID must be 6-15 characters: capital letters, digits and hyphens (example: PKG-1001).";
static const char* RECIPIENT_ID_RULE =
    "Recipient ID must be 2 capital letters followed by 6 digits (example: TP077828).";
static const char* NAME_RULE =
    "Recipient name must be 2-60 characters, letters only (spaces and ' - . / allowed).";
static const char* COMPANY_RULE =
    "Delivery company must be 2-40 characters: letters, digits, spaces and & . - only.";
static const char* DATE_RULE =
    "Arrival date and time must be a real date in the format YYYY-MM-DD HH:MM (example: 2026-11-05 09:30).";

static bool readLine(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out)) return false;
    out = trim(out);
    return true;
}

// Turn "3" into the number 3. Anything else (blank, letters, too long) is rejected.
static bool parseChoice(const string& text, int& choice) {
    if (text.empty() || text.size() > 3) return false;
    for (size_t i = 0; i < text.size(); i++)
        if (!isDigit(text[i])) return false;
    choice = stoi(text);
    return true;
}

// Ask a yes/no question until the answer is y or n.
// Returns false if the input ended. 'answer' is true for yes.
static bool askYesNo(const string& prompt, bool& answer) {
    string line;
    while (true) {
        if (!readLine(prompt, line)) return false;
        if (line == "y" || line == "Y" || line == "yes" || line == "Yes") { answer = true;  return true; }
        if (line == "n" || line == "N" || line == "no"  || line == "No")  { answer = false; return true; }
        cout << "  Please enter y or n.\n";
    }
}

// Each returns "" if the text is fine, otherwise a message. Used by the questions that
// ask for a value (registration and update).
static string problemWithRecipientId(const string& s) {
    if (s.empty())              return "Recipient ID is required.";
    if (!isValidRecipientId(s)) return RECIPIENT_ID_RULE;
    return "";
}

static string problemWithName(const string& s) {
    if (s.empty())        return "Recipient name is required.";
    if (!isValidName(s))  return NAME_RULE;
    return "";
}

static string problemWithCompany(const string& s) {
    if (s.empty())           return "Delivery company is required.";
    if (!isValidCompany(s))  return COMPANY_RULE;
    return "";
}

// Cut text to fit a table column, ending in ".." if it was shortened.
static string fit(const string& text, size_t width) {
    if (text.size() <= width) return text;
    return text.substr(0, width - 2) + "..";
}

static string shortType(ParcelType t) {
    switch (t) {
        case STANDARD_PARCEL:         return "Standard";
        case LARGE_PARCEL:            return "Large";
        case FRAGILE_PARCEL:          return "Fragile";
        case DOCUMENT:                return "Document";
        case SPECIAL_HANDLING_PARCEL: return "Special";
        default:                      return "Unknown";
    }
}

// ---------- table printing ----------
static void printTableHeader() {
    cout << left
         << setw(4)  << "No."
         << setw(16) << "Parcel ID"
         << setw(10) << "Recip. ID"
         << setw(19) << "Name"
         << setw(15) << "Company"
         << setw(10) << "Type"
         << setw(17) << "Arrived"
         << "Status" << "\n";
    cout << string(111, '-') << "\n";
}

static void printTableRow(int number, const Parcel& p) {
    cout << left
         << setw(4)  << number
         << setw(16) << fit(p.parcelId, 15)
         << setw(10) << fit(p.recipientId, 9)
         << setw(19) << fit(p.recipientName, 18)
         << setw(15) << fit(p.deliveryCompany, 14)
         << setw(10) << fit(shortType(p.parcelType), 9)
         << setw(17) << fit(p.arrivalDateTime, 16)
         << statusToString(p.status) << "\n";
}

// ================================================================
// Core operations
// ================================================================

IntakeModule::RegisterResult IntakeModule::registerParcel(const Parcel& input, string& message) {
    Parcel p = input;

    // 1. Missing or invalid information
    if (!validateParcel(p, message)) return REGISTER_INVALID;

    // 2. A newly registered parcel waits in the pending queue, so its status is Pending
    p.status = PENDING;

    // 3. Duplicate Parcel ID (the BST refuses it)
    if (!registry.insert(p)) {
        message = "Parcel ID " + p.parcelId + " is already registered.";
        return REGISTER_DUPLICATE;
    }

    // 4. Join the back of the pending queue
    pending.enqueue(p.parcelId);
    saveDatabase();

    // 5. Remember it on the undo stack, so this registration can be undone
    UndoRecord undo;
    undo.action = UNDO_REGISTERED;
    undo.parcel = p;
    undoStack.push(undo);

    message = "Parcel " + p.parcelId + " registered and added to the pending queue (position "
              + to_string(pending.size()) + ").";
    return REGISTER_OK;
}

Parcel* IntakeModule::findParcel(const string& parcelId) {
    return registry.search(parcelId);
}

// ================================================================
// Status changes
// ================================================================

// Would the status rules allow this change? Only checks; changes nothing.
// If not, 'message' says why.
bool IntakeModule::checkTransition(const Parcel& p, ParcelStatus to, string& message) const {
    ParcelStatus from = p.status;

    if (from == to) {
        message = "Parcel " + p.parcelId + " is already " + statusToString(from) + ".";
        return false;
    }
    if (isTerminalStatus(from)) {
        message = "Parcel " + p.parcelId + " is already " + statusToString(from)
                  + ", so its status cannot be changed.";
        return false;
    }
    if (!isTransitionAllowed(from, to)) {
        message = "A parcel cannot change from " + statusToString(from) + " to "
                  + statusToString(to) + ".";
        return false;
    }
    return true;
}

// Checks the rules and sets the status. Does not touch any queue.
bool IntakeModule::changeStatus(Parcel& p, ParcelStatus to, string& message) {
    ParcelStatus from = p.status;
    if (!checkTransition(p, to, message)) return false;

    p.status = to;
    message = "Status of " + p.parcelId + " changed from " + statusToString(from)
              + " to " + statusToString(to) + ".";
    return true;
}

void IntakeModule::removeFromAllLanes(const string& parcelId) {
    for (int i = 0; i < PARCEL_ROUTE_COUNT; i++)
        lanes[i].removeId(parcelId);
}

bool IntakeModule::updateParcelStatus(const string& parcelId, ParcelStatus newStatus, string& message) {
    if (activeService && activeService(parcelId)) {
        message = "Parcel has an active service. Complete or cancel it in Task 2 first.";
        return false;
    }
    Parcel* p = registry.search(parcelId);
    if (p == nullptr) {
        message = "Parcel " + parcelId + " not found.";
        return false;
    }

    ParcelStatus oldStatus = p->status;
    if (oldStatus == PENDING && newStatus == PROCESSING) {
        message = "Use Process next pending parcel so a route is assigned.";
        return false;
    }
    if (!changeStatus(*p, newStatus, message)) return false;

    // Keep the queues in step with the new status.
    if (oldStatus == PENDING)
        pending.removeId(parcelId);                       // no longer waiting to be processed

    if (isTerminalStatus(newStatus)) {                    // finished: leaves every queue
        pending.removeId(parcelId);
        removeFromAllLanes(parcelId);
    } else if (newStatus == PENDING) {                    // back to waiting (e.g. released from hold)
        removeFromAllLanes(parcelId);
        if (!pending.contains(parcelId)) pending.enqueue(parcelId);
    } else if (newStatus == ON_HOLD) {                    // waits in the Hold queue
        removeFromAllLanes(parcelId);
        lanes[ROUTE_HOLD].enqueue(parcelId);
    } else if (newStatus == READY_FOR_COLLECTION || newStatus == OUT_FOR_DELIVERY) {
        removeFromAllLanes(parcelId);
        lanes[newStatus == READY_FOR_COLLECTION ? ROUTE_COLLECTION : ROUTE_DELIVERY].enqueue(parcelId);
    }
    saveDatabase();
    return true;
}

bool IntakeModule::updateParcelStatus(const string& parcelId, ParcelStatus newStatus) {
    string ignored;
    return updateParcelStatus(parcelId, newStatus, ignored);
}

// ================================================================
// Updating details, removing records, counting
// ================================================================

// Details can be edited only before a parcel is routed (Received, Pending, On Hold).
// After that, Task 2 and Task 3 have already used them.
bool IntakeModule::checkEditable(const Parcel& p, string& message) const {
    if (isEditableStatus(p.status)) return true;

    if (isTerminalStatus(p.status))
        message = "Parcel " + p.parcelId + " is already " + statusToString(p.status)
                  + ", so its details cannot be changed.";
    else
        message = "Parcel " + p.parcelId + " has already been processed (" + statusToString(p.status)
                  + "), so its details are locked. Use 'Change parcel status' instead.";
    return false;
}

bool IntakeModule::updateParcelDetails(const Parcel& updated, string& message) {
    if (activeService && activeService(updated.parcelId)) {
        message = "Parcel details are locked by an active service.";
        return false;
    }
    Parcel* stored = registry.search(updated.parcelId);
    if (stored == nullptr) {
        message = "Parcel " + updated.parcelId + " not found.";
        return false;
    }
    if (!checkEditable(*stored, message)) return false;
    if (referencedByService && referencedByService(updated.parcelId) &&
        updated.arrivalDateTime != stored->arrivalDateTime) {
        message = "Arrival time is locked because this parcel has service history.";
        return false;
    }

    // The status is not part of the details: it can only change through the status rules.
    Parcel candidate = updated;
    candidate.status = stored->status;

    if (!validateParcel(candidate, message)) return false;      // the stored record stays as it was

    // Remember the details as they are before this edit, so it can be undone.
    UndoRecord undo;
    undo.action = UNDO_DETAILS_UPDATED;
    undo.parcel = *stored;
    undoStack.push(undo);

    *stored = candidate;
    saveDatabase();
    message = "Details of " + candidate.parcelId + " updated.";
    return true;
}

// Only finished parcels can be removed, so an active parcel is never lost by accident.
bool IntakeModule::checkRemovable(const Parcel& p, string& message) const {
    if (isTerminalStatus(p.status)) return true;

    message = "Parcel " + p.parcelId + " is " + statusToString(p.status)
              + ". Only finished parcels (Collected, Returned, Cancelled or Missing) can be removed; "
              + "cancel it first if it should not be processed.";
    return false;
}

bool IntakeModule::removeParcel(const string& parcelId, string& message) {
    if (referencedByService && referencedByService(parcelId)) {
        message = "Parcel is referenced by service history and cannot be deleted.";
        return false;
    }
    Parcel* p = registry.search(parcelId);
    if (p == nullptr) {
        message = "Parcel " + parcelId + " not found.";
        return false;
    }
    if (!checkRemovable(*p, message)) return false;

    // A finished parcel is already out of every queue; this is just a safety net.
    pending.removeId(parcelId);
    removeFromAllLanes(parcelId);

    registry.remove(parcelId);
    saveDatabase();
    message = "Parcel " + parcelId + " removed from the records.";
    return true;
}

// Undo the most recent registration or details update. The undo stack is last in,
// first out, so the newest change is always the first one undone.
bool IntakeModule::undoLastChange(string& message) {
    UndoRecord record;
    if (!undoStack.pop(record)) {
        message = "Nothing to undo. No registration or update has been made in this session.";
        return false;
    }
    const string id = record.parcel.parcelId;
    Parcel* current = registry.search(id);

    // The record is taken off the stack either way, so one change that can no longer be
    // undone never blocks the older changes below it.
    if (current == nullptr) {
        message = "Cannot undo: parcel " + id + " no longer exists. Nothing was changed.";
        return false;
    }
    if ((activeService && activeService(id)) || (referencedByService && referencedByService(id))) {
        message = "Cannot undo: parcel " + id + " now has a service request. Nothing was changed.";
        return false;
    }

    if (record.action == UNDO_REGISTERED) {
        // Only a parcel that is still waiting in the pending queue can be un-registered.
        if (current->status != PENDING) {
            message = "Cannot undo the registration of " + id + ": it is now "
                      + statusToString(current->status) + ". Nothing was changed.";
            return false;
        }
        pending.removeId(id);
        registry.remove(id);
        saveDatabase();
        message = "Registration of " + id + " undone. The parcel was removed.";
        return true;
    }

    // UNDO_DETAILS_UPDATED: put the old details back, keeping the current status.
    string problem;
    if (!checkEditable(*current, problem)) {
        message = "Cannot undo the update of " + id + ": " + problem + " Nothing was changed.";
        return false;
    }
    Parcel restored = record.parcel;
    restored.status = current->status;
    if (!validateParcel(restored, problem)) {
        message = "Cannot undo the update of " + id + ": " + problem + " Nothing was changed.";
        return false;
    }
    *current = restored;
    saveDatabase();
    message = "Update of " + id + " undone. The previous details were restored.";
    return true;
}

int IntakeModule::statusCount(ParcelStatus status) const {
    int count = 0;
    registry.forEach([&](const Parcel& p) {
        if (p.status == status) count++;
    });
    return count;
}

// ================================================================
// Processing and the route queues
// ================================================================

ProcessOutcome IntakeModule::processNext(const string& now) {
    ProcessOutcome outcome;
    string id;

    // Take parcels from the front of the pending queue until one can be processed.
    while (true) {
        if (!pending.dequeue(id)) {
            outcome.message = "No pending parcels to process.";
            return outcome;
        }

        Parcel* p = registry.search(id);
        if (p == nullptr || p->status != PENDING) continue;     // stale entry: skip it

        string ignored;
        changeStatus(*p, PROCESSING, ignored);                  // Pending -> Processing

        outcome.parcelId = id;
        outcome.route    = classifyParcel(*p, now, outcome.reason);

        // Collection parcels are ready straight away; Delivery, Special Handling and
        // Return stay "Processing" until Task 2 / Task 3 pick them up.
        if (outcome.route == ROUTE_COLLECTION)  changeStatus(*p, READY_FOR_COLLECTION, ignored);
        else if (outcome.route == ROUTE_HOLD)   changeStatus(*p, ON_HOLD, ignored);

        lanes[outcome.route].enqueue(id);
        saveDatabase();

        outcome.processed   = true;
        outcome.finalStatus = p->status;
        outcome.message     = "Parcel " + id + " processed and sent to " + routeToString(outcome.route) + ".";
        return outcome;
    }
}

ProcessOutcome IntakeModule::processNext() {
    return processNext(currentDateTime());
}

Parcel* IntakeModule::takeFromLane(ParcelRoute route) {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT) return nullptr;

    string id;
    while (lanes[route].dequeue(id)) {
        Parcel* p = registry.search(id);
        if (p != nullptr) {
            saveDatabase();
            return p;
        }
    }
    return nullptr;
}

int IntakeModule::laneCount(ParcelRoute route) const {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT) return 0;
    return lanes[route].size();
}

bool IntakeModule::peekLane(ParcelRoute route, string& parcelId) const {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT) return false;
    return lanes[route].peek(parcelId);
}

// ================================================================
// Display
// ================================================================

void IntakeModule::displayPending() const {
    cout << "\n=== Pending Parcels (waiting to be processed) ===\n";
    if (pending.isEmpty()) {
        cout << "No pending parcels.\n";
        return;
    }

    printTableHeader();
    int number = 0;
    pending.forEach([&](const string& id) {
        number++;
        const Parcel* p = registry.search(id);
        if (p != nullptr) printTableRow(number, *p);
        else              cout << left << setw(4) << number << id << "  (record not found)\n";
    });
    cout << pending.size() << " parcel(s) pending. No. 1 is processed first.\n";
}

void IntakeModule::displayAllParcels() const {
    cout << "\n=== All Registered Parcels (sorted by Parcel ID) ===\n";
    if (registry.isEmpty()) {
        cout << "No parcels registered yet.\n";
        return;
    }

    printTableHeader();
    int number = 0;
    registry.forEach([&](const Parcel& p) {
        number++;
        printTableRow(number, p);
    });
    cout << "Total: " << registry.size() << " parcel(s).\n";
}

void IntakeModule::displayRouteQueues() const {
    cout << "\n=== Route Queues (waiting for the next stage) ===\n";

    const int MAX_SHOWN = 8;           // keep each line short when a queue is long
    for (int r = 0; r < PARCEL_ROUTE_COUNT; r++) {
        const ParcelQueue& lane = lanes[r];

        cout << left << setw(18) << routeToString(static_cast<ParcelRoute>(r))
             << "(" << lane.size() << "): ";

        if (lane.isEmpty()) {
            cout << "-\n";
            continue;
        }

        int shown = 0;
        lane.forEach([&](const string& id) {
            if (shown < MAX_SHOWN) {
                if (shown > 0) cout << ", ";
                cout << id;
            }
            shown++;
        });
        if (shown > MAX_SHOWN) cout << ", ... and " << (shown - MAX_SHOWN) << " more";
        cout << "\n";
    }
}

void IntakeModule::displayByStatus(ParcelStatus status) const {
    cout << "\n=== Parcels with status: " << statusToString(status) << " ===\n";

    int total = statusCount(status);
    if (total == 0) {
        cout << "No parcels with status " << statusToString(status) << ".\n";
        return;
    }

    printTableHeader();
    int number = 0;
    registry.forEach([&](const Parcel& p) {
        if (p.status != status) return;
        number++;
        printTableRow(number, p);
    });
    cout << total << " parcel(s).\n";
}

void IntakeModule::showParcel(const string& parcelId) const {
    if (parcelId.empty()) {
        cout << "Parcel ID is required.\n";
        return;
    }
    if (!isValidParcelId(parcelId)) {
        cout << "\"" << parcelId << "\" is not a valid Parcel ID. " << PARCEL_ID_RULE << "\n";
        return;
    }
    if (registry.isEmpty()) {
        cout << "No parcels are registered yet.\n";
        return;
    }

    const Parcel* p = registry.search(parcelId);
    if (p == nullptr) {
        cout << "No parcel found with ID " << parcelId << ".\n";
        return;
    }
    cout << "\nParcel found:\n";
    printParcel(*p);
}

// ================================================================
// Registration (asks the questions one at a time)
// ================================================================

void IntakeModule::registerParcelInteractive() {
    cout << "\n=== Register a New Parcel ===\n";
    cout << "(Enter 0 at any question to cancel.)\n";

    Parcel p;
    string line;

    // Asks until the answer passes 'check' (which returns "" when fine, else a message).
    // Returns false if the user typed 0 or the input ended.
    auto ask = [&](const string& prompt, const function<string(const string&)>& check, string& target) -> bool {
        while (true) {
            if (!readLine(prompt, line) || line == "0") return false;
            string problem = check(line);
            if (problem.empty()) {
                target = line;
                return true;
            }
            cout << "  " << problem << "\n";
        }
    };

    // Parcel ID: must look right AND not already be registered
    bool ok = ask("Parcel ID (courier tracking number): ",
        [this](const string& s) -> string {
            if (s.empty())              return "Parcel ID is required.";
            if (!isValidParcelId(s))    return PARCEL_ID_RULE;
            if (registry.contains(s))   return "Parcel ID " + s + " is already registered. Enter a different ID.";
            return "";
        }, p.parcelId);

    // Recipient ID, name and delivery company
    ok = ok && ask("Recipient ID (e.g. TP077828): ", problemWithRecipientId, p.recipientId);
    ok = ok && ask("Recipient name: ",               problemWithName,        p.recipientName);
    ok = ok && ask("Delivery company: ",             problemWithCompany,     p.deliveryCompany);

    // Parcel type (a numbered list)
    if (ok) {
        cout << "Parcel type:\n";
        for (int i = 0; i < PARCEL_TYPE_COUNT; i++)
            cout << "  " << (i + 1) << ". " << typeToString(static_cast<ParcelType>(i)) << "\n";

        while (true) {
            if (!readLine("Choose a type (1-" + to_string(PARCEL_TYPE_COUNT) + "): ", line) || line == "0") {
                ok = false;
                break;
            }
            int choice = 0;
            if (parseChoice(line, choice) && isValidTypeChoice(choice)) {
                p.parcelType = static_cast<ParcelType>(choice - 1);
                break;
            }
            cout << "  Please enter a number from 1 to " << PARCEL_TYPE_COUNT << ".\n";
        }
    }

    // Arrival date and time (Enter = now)
    if (ok) {
        while (true) {
            if (!readLine("Arrival date and time (YYYY-MM-DD HH:MM, or press Enter for now): ", line) || line == "0") {
                ok = false;
                break;
            }
            if (line.empty()) {
                p.arrivalDateTime = currentDateTime();
                cout << "  Using " << p.arrivalDateTime << "\n";
                break;
            }
            if (isValidDateTime(line)) {
                p.arrivalDateTime = line;
                break;
            }
            cout << "  " << DATE_RULE << "\n";
        }
    }

    // Did the recipient ask for campus delivery?
    if (ok) {
        while (true) {
            if (!readLine("Has the recipient requested campus delivery? (y/n): ", line) || line == "0") {
                ok = false;
                break;
            }
            if (line == "y" || line == "Y" || line == "yes" || line == "Yes") {
                p.deliveryRequested = true;
                break;
            }
            if (line == "n" || line == "N" || line == "no" || line == "No") {
                p.deliveryRequested = false;
                break;
            }
            cout << "  Please enter y or n.\n";
        }
    }

    if (!ok) {
        cout << "Registration cancelled. Nothing was saved.\n";
        return;
    }

    string message;
    RegisterResult result = registerParcel(p, message);
    cout << "\n" << message << "\n";
    if (result == REGISTER_OK) {
        cout << "\nParcel registration record:\n";
        printParcel(*registry.search(p.parcelId));
    }
}

// ================================================================
// Screens that work on an existing parcel (update, status, remove, view by status)
// ================================================================

// Ask for a Parcel ID until it belongs to a registered parcel.
// Returns false if the user typed 0 or the input ended.
bool IntakeModule::askExistingParcel(string& parcelId) const {
    string line;
    while (true) {
        if (!readLine("Parcel ID (0 to cancel): ", line) || line == "0") return false;

        if (line.empty())           { cout << "  Parcel ID is required.\n";              continue; }
        if (!isValidParcelId(line)) { cout << "  " << PARCEL_ID_RULE << "\n";            continue; }
        if (registry.search(line) == nullptr) {
            cout << "  No parcel found with ID " << line << ".\n";
            continue;
        }
        parcelId = line;
        return true;
    }
}

void IntakeModule::updateDetailsInteractive() {
    cout << "\n=== Update Parcel Details ===\n";
    if (registry.isEmpty()) {
        cout << "No parcels registered yet.\n";
        return;
    }

    string id;
    if (!askExistingParcel(id)) {
        cout << "Update cancelled. Nothing was changed.\n";
        return;
    }

    Parcel* stored = registry.search(id);
    string problem;
    if (!checkEditable(*stored, problem)) {
        cout << problem << "\n";
        return;
    }

    cout << "\nCurrent record:\n";
    printParcel(*stored);
    cout << "Press Enter to keep a value, or type a new one. Enter 0 to cancel.\n";

    Parcel edited = *stored;
    string line;
    bool cancelled = false;

    // A text question: Enter keeps the old value, otherwise the answer must pass 'check'.
    auto askText = [&](const string& prompt, const function<string(const string&)>& check, string& target) {
        while (!cancelled) {
            if (!readLine(prompt, line) || line == "0") { cancelled = true; return; }
            if (line.empty()) return;
            string error = check(line);
            if (error.empty()) { target = line; return; }
            cout << "  " << error << "\n";
        }
    };

    askText("Recipient ID [" + stored->recipientId + "]: ",   problemWithRecipientId, edited.recipientId);
    askText("Recipient name [" + stored->recipientName + "]: ", problemWithName,       edited.recipientName);
    askText("Delivery company [" + stored->deliveryCompany + "]: ", problemWithCompany, edited.deliveryCompany);

    // Parcel type
    if (!cancelled) {
        cout << "Parcel type:\n";
        for (int i = 0; i < PARCEL_TYPE_COUNT; i++)
            cout << "  " << (i + 1) << ". " << typeToString(static_cast<ParcelType>(i)) << "\n";

        while (!cancelled) {
            if (!readLine("Parcel type [" + typeToString(stored->parcelType) + "] (1-"
                          + to_string(PARCEL_TYPE_COUNT) + "): ", line) || line == "0") {
                cancelled = true;
                break;
            }
            if (line.empty()) break;
            int choice = 0;
            if (parseChoice(line, choice) && isValidTypeChoice(choice)) {
                edited.parcelType = static_cast<ParcelType>(choice - 1);
                break;
            }
            cout << "  Please enter a number from 1 to " << PARCEL_TYPE_COUNT << ".\n";
        }
    }

    // Arrival date and time
    while (!cancelled) {
        if (!readLine("Arrival [" + stored->arrivalDateTime + "] (YYYY-MM-DD HH:MM): ", line) || line == "0") {
            cancelled = true;
            break;
        }
        if (line.empty()) break;
        if (isValidDateTime(line)) {
            edited.arrivalDateTime = line;
            break;
        }
        cout << "  " << DATE_RULE << "\n";
    }

    // Campus delivery requested
    while (!cancelled) {
        if (!readLine(string("Campus delivery requested [") + (stored->deliveryRequested ? "Yes" : "No")
                      + "] (y/n): ", line) || line == "0") {
            cancelled = true;
            break;
        }
        if (line.empty()) break;
        if (line == "y" || line == "Y" || line == "yes" || line == "Yes") { edited.deliveryRequested = true;  break; }
        if (line == "n" || line == "N" || line == "no"  || line == "No")  { edited.deliveryRequested = false; break; }
        cout << "  Please enter y or n.\n";
    }

    if (cancelled) {
        cout << "Update cancelled. Nothing was changed.\n";
        return;
    }

    bool same = edited.recipientId == stored->recipientId
             && edited.recipientName == stored->recipientName
             && edited.deliveryCompany == stored->deliveryCompany
             && edited.parcelType == stored->parcelType
             && edited.arrivalDateTime == stored->arrivalDateTime
             && edited.deliveryRequested == stored->deliveryRequested;
    if (same) {
        cout << "No changes were made.\n";
        return;
    }

    string message;
    bool ok = updateParcelDetails(edited, message);
    cout << "\n" << message << "\n";
    if (ok) {
        cout << "\nUpdated record:\n";
        printParcel(*registry.search(id));
    }
}

// forcedTarget: a ParcelStatus to apply (used by Cancel and Report Missing), or -1 to
// let staff choose from the statuses allowed next.
void IntakeModule::changeStatusInteractive(int forcedTarget) {
    if (forcedTarget == CANCELLED)       cout << "\n=== Cancel a Parcel ===\n";
    else if (forcedTarget == MISSING)    cout << "\n=== Report a Parcel Missing ===\n";
    else if (forcedTarget == ON_HOLD)    cout << "\n=== Place a Parcel on Hold ===\n";
    else if (forcedTarget == PENDING)    cout << "\n=== Release a Parcel from Hold ===\n";
    else                                 cout << "\n=== Change Parcel Status ===\n";

    if (registry.isEmpty()) {
        cout << "No parcels registered yet.\n";
        return;
    }

    string id;
    if (!askExistingParcel(id)) {
        cout << "Cancelled. Nothing was changed.\n";
        return;
    }

    Parcel* p = registry.search(id);
    cout << "Current status of " << id << ": " << statusToString(p->status) << "\n";

    ParcelStatus target;
    string problem;

    if (forcedTarget >= 0) {
        target = static_cast<ParcelStatus>(forcedTarget);
        if (target == PENDING && p->status != ON_HOLD) {
            cout << "Parcel " << id << " is not on hold (current status: "
                 << statusToString(p->status) << ").\n";
            return;
        }
        if (!checkTransition(*p, target, problem)) {
            cout << problem << "\n";
            return;
        }
    } else {
        // Offer only the statuses the rules allow from here.
        ParcelStatus options[PARCEL_STATUS_COUNT];
        int count = 0;
        for (int s = 0; s < PARCEL_STATUS_COUNT; s++)
            if (isTransitionAllowed(p->status, static_cast<ParcelStatus>(s)))
                options[count++] = static_cast<ParcelStatus>(s);

        if (count == 0) {
            cout << "Parcel " << id << " is already " << statusToString(p->status)
                 << ", so its status cannot be changed.\n";
            return;
        }

        cout << "Change to:\n";
        for (int i = 0; i < count; i++)
            cout << "  " << (i + 1) << ". " << statusToString(options[i]) << "\n";

        string line;
        int choice = 0;
        while (true) {
            if (!readLine("Choose (1-" + to_string(count) + ", 0 to cancel): ", line) || line == "0") {
                cout << "Cancelled. Nothing was changed.\n";
                return;
            }
            if (parseChoice(line, choice) && choice >= 1 && choice <= count) break;
            cout << "  Please enter a number from 1 to " << count << ".\n";
        }
        target = options[choice - 1];
    }

    // A finished status can't be undone, so ask first.
    if (isTerminalStatus(target)) {
        bool yes = false;
        if (!askYesNo("Mark " + id + " as " + statusToString(target) + "? This cannot be undone (y/n): ", yes) || !yes) {
            cout << "Cancelled. Nothing was changed.\n";
            return;
        }
    }

    string message;
    bool ok = updateParcelStatus(id, target, message);
    cout << message << "\n";
    if (ok) {
        cout << "\nUpdated record:\n";
        printParcel(*registry.search(id));
    }
}

void IntakeModule::removeInteractive() {
    cout << "\n=== Remove a Finished Parcel Record ===\n";
    if (registry.isEmpty()) {
        cout << "No parcels registered yet.\n";
        return;
    }

    string id;
    if (!askExistingParcel(id)) {
        cout << "Cancelled. Nothing was removed.\n";
        return;
    }

    string problem;
    if (!checkRemovable(*registry.search(id), problem)) {
        cout << problem << "\n";
        return;
    }

    bool yes = false;
    if (!askYesNo("Remove " + id + " from the records? This cannot be undone (y/n): ", yes) || !yes) {
        cout << "Cancelled. Nothing was removed.\n";
        return;
    }

    string message;
    removeParcel(id, message);
    cout << message << "\n";
}

void IntakeModule::statusViewInteractive() {
    cout << "\n=== Parcels by Status ===\n";
    for (int s = 0; s < PARCEL_STATUS_COUNT; s++) {
        ParcelStatus status = static_cast<ParcelStatus>(s);
        cout << right << setw(3) << (s + 1) << ". "
             << left  << setw(22) << statusToString(status) << statusCount(status) << "\n";
    }

    string line;
    int choice = 0;
    while (true) {
        if (!readLine("Show which status? (1-" + to_string(PARCEL_STATUS_COUNT) + ", 0 to go back): ", line)
            || line == "0")
            return;
        if (parseChoice(line, choice) && choice >= 1 && choice <= PARCEL_STATUS_COUNT) break;
        cout << "  Please enter a number from 1 to " << PARCEL_STATUS_COUNT << ".\n";
    }
    displayByStatus(static_cast<ParcelStatus>(choice - 1));
}

// Shows what the newest change is, asks for confirmation, then undoes it.
void IntakeModule::undoInteractive() {
    cout << "\n=== Undo Last Change ===\n";

    UndoRecord top;
    if (!undoStack.peek(top)) {
        cout << "Nothing to undo. No registration or update has been made in this session.\n";
        return;
    }

    cout << "The most recent change was: "
         << (top.action == UNDO_REGISTERED ? "registration of " : "update of details of ")
         << top.parcel.parcelId << "\n"
         << undoStack.size() << " change(s) can be undone, newest first.\n";

    bool yes = false;
    if (!askYesNo("Undo it? (y/n): ", yes) || !yes) {
        cout << "Cancelled. Nothing was changed.\n";
        return;
    }

    string message;
    undoLastChange(message);
    cout << message << "\n";
}

// ================================================================
// Processing screen
// ================================================================

void IntakeModule::processNextInteractive() {
    cout << "\n=== Process Next Parcel ===\n";

    ProcessOutcome outcome = processNext();
    if (!outcome.processed) {
        cout << outcome.message << "\n";
        return;
    }

    cout << "Parcel selected for processing: " << outcome.parcelId << "\n"
         << "Next stage : " << routeToString(outcome.route) << "\n"
         << "Reason     : " << outcome.reason << "\n"
         << "Status     : Pending -> " << statusToString(outcome.finalStatus) << "\n";

    cout << "\nUpdated parcel record:\n";
    printParcel(*registry.search(outcome.parcelId));
    cout << pending.size() << " parcel(s) still pending.\n";
}

// ================================================================
// Menu
// ================================================================

// Shows a small sub-menu and returns the number chosen: 1..count for an item, 0 for Back.
// Returns -1 if the input ended. A wrong choice is explained and asked again.
static int chooseFromSubmenu(const string& title, const char* const items[], int count) {
    cout << "\n--- " << title << " ---\n";
    for (int i = 0; i < count; i++)
        cout << (i + 1) << ". " << items[i] << "\n";
    cout << "0. Back\n";

    string line;
    int choice = 0;
    while (true) {
        if (!readLine("Enter choice: ", line)) return -1;
        if (parseChoice(line, choice) && choice >= 0 && choice <= count) return choice;
        cout << "Invalid choice. Please enter a number from the menu.\n";
    }
}

// Requirement 2: Maintain and Locate Parcel Records
void IntakeModule::maintainMenu() {
    static const char* const items[] = {
        "Display pending parcels",
        "View all parcels",
        "Search parcel by ID",
        "View parcels by status"
    };
    switch (chooseFromSubmenu("Maintain and Locate Parcel Records", items, 4)) {
        case 1:
            displayPending();
            break;
        case 2:
            displayAllParcels();
            break;
        case 3: {
            string id;
            if (!readLine("Enter Parcel ID to search: ", id)) return;
            showParcel(id);
            break;
        }
        case 4:
            statusViewInteractive();
            break;
        default:
            break;
    }
}

// Requirement 3: Sort and Process Incoming Parcels
void IntakeModule::processMenu() {
    static const char* const items[] = {
        "Process next pending parcel",
        "View route queues"
    };
    switch (chooseFromSubmenu("Sort and Process Incoming Parcels", items, 2)) {
        case 1:
            processNextInteractive();
            break;
        case 2:
            displayRouteQueues();
            break;
        default:
            break;
    }
}

// Requirement 4: Update or Remove Parcel Records
void IntakeModule::updateMenu() {
    static const char* const items[] = {
        "Update parcel details",
        "Change parcel status",
        "Cancel a parcel",
        "Remove a finished parcel record",
        "Undo last change (registration or details update)"
    };
    switch (chooseFromSubmenu("Update or Remove Parcel Records", items, 5)) {
        case 1:
            updateDetailsInteractive();
            break;
        case 2:
            changeStatusInteractive(-1);
            break;
        case 3:
            changeStatusInteractive(CANCELLED);
            break;
        case 4:
            removeInteractive();
            break;
        case 5:
            undoInteractive();
            break;
        default:
            break;
    }
}

// Requirement 5: Handle Exceptional Parcel Conditions
void IntakeModule::exceptionMenu() {
    static const char* const items[] = {
        "Report a parcel missing",
        "Place a parcel on hold for investigation",
        "Release a parcel from hold"
    };
    switch (chooseFromSubmenu("Handle Exceptional Parcel Conditions", items, 3)) {
        case 1:
            changeStatusInteractive(MISSING);
            break;
        case 2:
            changeStatusInteractive(ON_HOLD);
            break;
        case 3:
            changeStatusInteractive(PENDING);       // releasing a held parcel puts it back in the queue
            break;
        default:
            break;
    }
}

// The five items follow the five requirements of Task 1 in the assignment brief.
void IntakeModule::runMenu() {
    string line;

    while (true) {
        cout << "\n===== Parcel Intake Module =====\n"
             << "1. Register a new parcel\n"
             << "2. Maintain and locate parcel records\n"
             << "3. Sort and process incoming parcels\n"
             << "4. Update or remove parcel records\n"
             << "5. Handle exceptional parcel conditions\n"
             << "0. Back to main menu\n";

        if (!readLine("Enter choice: ", line)) {      // input ended
            cout << "\n";
            return;
        }

        int choice = 0;
        if (!parseChoice(line, choice)) {
            cout << "Invalid choice. Please enter a number from the menu.\n";
            continue;
        }

        switch (choice) {
            case 0:
                return;
            case 1:
                registerParcelInteractive();
                break;
            case 2:
                maintainMenu();
                break;
            case 3:
                processMenu();
                break;
            case 4:
                updateMenu();
                break;
            case 5:
                exceptionMenu();
                break;
            default:
                cout << "Invalid choice. Please enter a number from the menu.\n";
        }
    }
}
