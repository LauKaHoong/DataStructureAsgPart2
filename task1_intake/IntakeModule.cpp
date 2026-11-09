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

// Read and trim user input.
static bool readLine(const string& prompt, string& out) {
    cout << prompt;
    if (!getline(cin, out))
        return false;
    out = trim(out);
    return true;
}

// Read a numeric menu choice.
static bool parseChoice(const string& text, int& choice) {
    if (text.empty() || text.size() > 3)
        return false;
    for (size_t i = 0; i < text.size(); i++)
        if (!isDigit(text[i]))
            return false;
    choice = stoi(text);
    return true;
}

// Read a yes or no answer.
static bool askYesNo(const string& prompt, bool& answer) {
    string line;
    while (true) {
        if (!readLine(prompt, line))
            return false;
        if (line == "y" || line == "Y" || line == "yes" || line == "Yes") {
            answer = true;
            return true;
        }
        if (line == "n" || line == "N" || line == "no" || line == "No") {
            answer = false;
            return true;
        }
        cout << "  Please enter y or n.\n";
    }
}

// Explain an invalid recipient ID.
static string problemWithRecipientId(const string& s) {
    if (s.empty())
        return "Recipient ID is required.";
    if (!isValidRecipientId(s))
        return RECIPIENT_ID_RULE;
    return "";
}

// Explain an invalid recipient name.
static string problemWithName(const string& s) {
    if (s.empty())
        return "Recipient name is required.";
    if (!isValidName(s))
        return NAME_RULE;
    return "";
}

// Explain an invalid company name.
static string problemWithCompany(const string& s) {
    if (s.empty())
        return "Delivery company is required.";
    if (!isValidCompany(s))
        return COMPANY_RULE;
    return "";
}

// Shorten text to fit a table column.
static string fit(const string& text, size_t width) {
    if (text.size() <= width)
        return text;
    return text.substr(0, width - 2) + "..";
}

// Get a short parcel type name.
static string shortType(ParcelType t) {
    switch (t) {
        case STANDARD_PARCEL:
            return "Standard";
        case LARGE_PARCEL:
            return "Large";
        case FRAGILE_PARCEL:
            return "Fragile";
        case DOCUMENT:
            return "Document";
        case SPECIAL_HANDLING_PARCEL:
            return "Special";
        default:
            return "Unknown";
    }
}

// Print the parcel table headings.
static void printTableHeader() {
    cout << left << setw(4) << "No." << setw(16) << "Parcel ID" << setw(10) << "Recip. ID"
         << setw(19) << "Name" << setw(15) << "Company" << setw(10) << "Type" << setw(17)
         << "Arrived"
         << "Status" << "\n";
    cout << string(111, '-') << "\n";
}

// Print one parcel row.
static void printTableRow(int number, const Parcel& p) {
    cout << left << setw(4) << number << setw(16) << fit(p.parcelId, 15) << setw(10)
         << fit(p.recipientId, 9) << setw(19) << fit(p.recipientName, 18) << setw(15)
         << fit(p.deliveryCompany, 14) << setw(10) << fit(shortType(p.parcelType), 9) << setw(17)
         << fit(p.arrivalDateTime, 16) << statusToString(p.status) << "\n";
}

// Validate and register a parcel.
IntakeModule::RegisterResult IntakeModule::registerParcel(const Parcel& input, string& message) {
    Parcel p = input;

    if (!validateParcel(p, message))
        return REGISTER_INVALID;
    if (p.arrivalDateTime > currentDateTime()) {
        message = "Arrival date/time cannot be in the future.";
        return REGISTER_INVALID;
    }

    p.status = PENDING;

    if (!registry.insert(p)) {
        message = "Parcel ID " + p.parcelId + " is already registered.";
        return REGISTER_DUPLICATE;
    }

    pending.enqueue(p.parcelId);
    saveDatabase();

    UndoRecord undo;
    undo.action = UNDO_REGISTERED;
    undo.parcel = p;
    undoStack.push(undo);

    message = "Parcel " + p.parcelId + " registered and added to the pending queue (position " +
              to_string(pending.size()) + ").";
    return REGISTER_OK;
}

// Find a parcel by ID.
Parcel* IntakeModule::findParcel(const string& parcelId) {
    return registry.search(parcelId);
}

// Check whether a parcel status change is allowed.
bool IntakeModule::checkTransition(const Parcel& p, ParcelStatus to, string& message) const {
    ParcelStatus from = p.status;

    if (from == to) {
        message = "Parcel " + p.parcelId + " is already " + statusToString(from) + ".";
        return false;
    }
    if (isTerminalStatus(from)) {
        message = "Parcel " + p.parcelId + " is already " + statusToString(from) +
                  ", so its status cannot be changed.";
        return false;
    }
    if (!isTransitionAllowed(from, to)) {
        message = "A parcel cannot change from " + statusToString(from) + " to " +
                  statusToString(to) + ".";
        return false;
    }
    return true;
}

// Check and apply a status change.
bool IntakeModule::changeStatus(Parcel& p, ParcelStatus to, string& message) {
    ParcelStatus from = p.status;
    if (!checkTransition(p, to, message))
        return false;

    p.status = to;
    message = "Status of " + p.parcelId + " changed from " + statusToString(from) + " to " +
              statusToString(to) + ".";
    return true;
}

// Remove a parcel from every route queue.
void IntakeModule::removeFromAllLanes(const string& parcelId) {
    for (int i = 0; i < PARCEL_ROUTE_COUNT; i++)
        lanes[i].removeId(parcelId);
}

// Change a parcel's status and update its queues.
bool IntakeModule::updateParcelStatus(const string& parcelId, ParcelStatus newStatus,
                                      string& message) {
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
    if (!changeStatus(*p, newStatus, message))
        return false;

    if (oldStatus == PENDING)
        pending.removeId(parcelId);

    if (isTerminalStatus(newStatus)) {
        pending.removeId(parcelId);
        removeFromAllLanes(parcelId);
    } else if (newStatus == PENDING) {
        removeFromAllLanes(parcelId);
        if (!pending.contains(parcelId))
            pending.enqueue(parcelId);
    } else if (newStatus == ON_HOLD) {
        removeFromAllLanes(parcelId);
        lanes[ROUTE_HOLD].enqueue(parcelId);
    } else if (newStatus == READY_FOR_COLLECTION || newStatus == OUT_FOR_DELIVERY) {
        removeFromAllLanes(parcelId);
        lanes[newStatus == READY_FOR_COLLECTION ? ROUTE_COLLECTION : ROUTE_DELIVERY].enqueue(
            parcelId);
    }
    saveDatabase();
    return true;
}

// Change a parcel's status and update its queues.
bool IntakeModule::updateParcelStatus(const string& parcelId, ParcelStatus newStatus) {
    string ignored;
    return updateParcelStatus(parcelId, newStatus, ignored);
}

// Check whether parcel details can be edited.
bool IntakeModule::checkEditable(const Parcel& p, string& message) const {
    if (isEditableStatus(p.status))
        return true;

    if (isTerminalStatus(p.status))
        message = "Parcel " + p.parcelId + " is already " + statusToString(p.status) +
                  ", so its details cannot be changed.";
    else
        message = "Parcel " + p.parcelId + " has already been processed (" +
                  statusToString(p.status) +
                  "), so its details are locked. Use 'Change parcel status' instead.";
    return false;
}

// Validate and save changes to parcel details.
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
    if (!checkEditable(*stored, message))
        return false;
    if (referencedByService && referencedByService(updated.parcelId) &&
        updated.arrivalDateTime != stored->arrivalDateTime) {
        message = "Arrival time is locked because this parcel has service history.";
        return false;
    }

    Parcel candidate = updated;
    candidate.status = stored->status;

    if (!validateParcel(candidate, message))
        return false;
    if (candidate.arrivalDateTime > currentDateTime()) {
        message = "Arrival date/time cannot be in the future.";
        return false;
    }

    UndoRecord undo;
    undo.action = UNDO_DETAILS_UPDATED;
    undo.parcel = *stored;
    undoStack.push(undo);

    *stored = candidate;
    saveDatabase();
    message = "Details of " + candidate.parcelId + " updated.";
    return true;
}

// Check whether a parcel can be removed.
bool IntakeModule::checkRemovable(const Parcel& p, string& message) const {
    if (isTerminalStatus(p.status))
        return true;

    message =
        "Parcel " + p.parcelId + " is " + statusToString(p.status) +
        ". Only finished parcels (Collected, Returned, Cancelled or Missing) can be removed; " +
        "cancel it first if it should not be processed.";
    return false;
}

// Remove a parcel that has no service references.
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
    if (!checkRemovable(*p, message))
        return false;

    pending.removeId(parcelId);
    removeFromAllLanes(parcelId);

    registry.remove(parcelId);
    saveDatabase();
    message = "Parcel " + parcelId + " removed from the records.";
    return true;
}

// Undo the latest registration or detail edit.
bool IntakeModule::undoLastChange(string& message) {
    UndoRecord record;
    if (!undoStack.pop(record)) {
        message = "Nothing to undo. No registration or update has been made in this session.";
        return false;
    }
    const string id = record.parcel.parcelId;
    Parcel* current = registry.search(id);

    if (current == nullptr) {
        message = "Cannot undo: parcel " + id + " no longer exists. Nothing was changed.";
        return false;
    }
    if ((activeService && activeService(id)) || (referencedByService && referencedByService(id))) {
        message = "Cannot undo: parcel " + id + " now has a service request. Nothing was changed.";
        return false;
    }

    if (record.action == UNDO_REGISTERED) {

        if (current->status != PENDING) {
            message = "Cannot undo the registration of " + id + ": it is now " +
                      statusToString(current->status) + ". Nothing was changed.";
            return false;
        }
        pending.removeId(id);
        registry.remove(id);
        saveDatabase();
        message = "Registration of " + id + " undone. The parcel was removed.";
        return true;
    }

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

// Count parcels with the selected status.
int IntakeModule::statusCount(ParcelStatus status) const {
    int count = 0;
    registry.forEach([&](const Parcel& p) {
        if (p.status == status)
            count++;
    });
    return count;
}

// Process the next pending parcel.
ProcessOutcome IntakeModule::processNext(const string& now) {
    ProcessOutcome outcome;
    string id;
    if (!isValidDateTime(now)) {
        outcome.message = "Invalid processing date/time.";
        return outcome;
    }
    const string processingTime = now.size() == 16 ? now + ":00" : now;

    while (true) {
        if (!pending.peek(id)) {
            outcome.message = "No pending parcels to process.";
            return outcome;
        }

        Parcel* p = registry.search(id);
        if (p && p->status == PENDING && p->arrivalDateTime > processingTime) {
            outcome.message = "Parcel " + id +
                              " has a future arrival time. Correct its details before processing.";
            return outcome;
        }
        pending.dequeue(id);
        if (p == nullptr || p->status != PENDING)
            continue;

        string ignored;
        changeStatus(*p, PROCESSING, ignored);

        outcome.parcelId = id;
        outcome.route = classifyParcel(*p, now, outcome.reason);

        if (outcome.route == ROUTE_COLLECTION)
            changeStatus(*p, READY_FOR_COLLECTION, ignored);
        else if (outcome.route == ROUTE_HOLD)
            changeStatus(*p, ON_HOLD, ignored);

        lanes[outcome.route].enqueue(id);
        saveDatabase();

        outcome.processed = true;
        outcome.finalStatus = p->status;
        outcome.message =
            "Parcel " + id + " processed and sent to " + routeToString(outcome.route) + ".";
        return outcome;
    }
}

// Process the next pending parcel.
ProcessOutcome IntakeModule::processNext() {
    return processNext(currentDateTime());
}

// Remove and return the first parcel in a route.
Parcel* IntakeModule::takeFromLane(ParcelRoute route) {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT)
        return nullptr;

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

// Count parcels waiting in a route.
int IntakeModule::laneCount(ParcelRoute route) const {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT)
        return 0;
    return lanes[route].size();
}

// Read the first parcel in a route.
bool IntakeModule::peekLane(ParcelRoute route, string& parcelId) const {
    if (route < 0 || route >= PARCEL_ROUTE_COUNT)
        return false;
    return lanes[route].peek(parcelId);
}

// Display records waiting to be processed.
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
        if (p != nullptr)
            printTableRow(number, *p);
        else
            cout << left << setw(4) << number << id << "  (record not found)\n";
    });
    cout << pending.size() << " parcel(s) pending. No. 1 is processed first.\n";
}

// Display parcels in ID order.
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

// Display the parcels waiting in each route.
void IntakeModule::displayRouteQueues() const {
    cout << "\n=== Route Queues (waiting for the next stage) ===\n";

    const int MAX_SHOWN = 8;
    for (int r = 0; r < PARCEL_ROUTE_COUNT; r++) {
        const ParcelQueue& lane = lanes[r];

        cout << left << setw(18) << routeToString(static_cast<ParcelRoute>(r)) << "(" << lane.size()
             << "): ";

        if (lane.isEmpty()) {
            cout << "-\n";
            continue;
        }

        int shown = 0;
        lane.forEach([&](const string& id) {
            if (shown < MAX_SHOWN) {
                if (shown > 0)
                    cout << ", ";
                cout << id;
            }
            shown++;
        });
        if (shown > MAX_SHOWN)
            cout << ", ... and " << (shown - MAX_SHOWN) << " more";
        cout << "\n";
    }
}

// Display parcels with the selected status.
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
        if (p.status != status)
            return;
        number++;
        printTableRow(number, p);
    });
    cout << total << " parcel(s).\n";
}

// Find and display a parcel.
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

// Ask for the new parcel's details.
void IntakeModule::registerParcelInteractive() {
    cout << "\n=== Register a New Parcel ===\n";
    cout << "(Enter 0 at any question to cancel.)\n";

    Parcel p;
    string line;

    auto ask = [&](const string& prompt, const function<string(const string&)>& check,
                   string& target) -> bool {
        while (true) {
            if (!readLine(prompt, line) || line == "0")
                return false;
            string problem = check(line);
            if (problem.empty()) {
                target = line;
                return true;
            }
            cout << "  " << problem << "\n";
        }
    };

    bool ok = ask(
        "Parcel ID (courier tracking number): ",
        [this](const string& s) -> string {
            if (s.empty())
                return "Parcel ID is required.";
            if (!isValidParcelId(s))
                return PARCEL_ID_RULE;
            if (registry.contains(s))
                return "Parcel ID " + s + " is already registered. Enter a different ID.";
            return "";
        },
        p.parcelId);

    ok = ok && ask("Recipient ID (e.g. TP077828): ", problemWithRecipientId, p.recipientId);
    ok = ok && ask("Recipient name: ", problemWithName, p.recipientName);
    ok = ok && ask("Delivery company: ", problemWithCompany, p.deliveryCompany);

    if (ok) {
        cout << "Parcel type:\n";
        for (int i = 0; i < PARCEL_TYPE_COUNT; i++)
            cout << "  " << (i + 1) << ". " << typeToString(static_cast<ParcelType>(i)) << "\n";

        while (true) {
            if (!readLine("Choose a type (1-" + to_string(PARCEL_TYPE_COUNT) + "): ", line) ||
                line == "0") {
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

    if (ok) {
        while (true) {
            if (!readLine("Arrival date and time (YYYY-MM-DD HH:MM, or press Enter for now): ",
                          line) ||
                line == "0") {
                ok = false;
                break;
            }
            if (line.empty()) {
                p.arrivalDateTime = currentDateTime();
                cout << "  Using " << p.arrivalDateTime << "\n";
                break;
            }
            if (isValidDateTime(line) && line <= currentDateTime()) {
                p.arrivalDateTime = line;
                break;
            }
            cout << "  " << DATE_RULE << " Arrival cannot be in the future.\n";
        }
    }

    if (ok) {
        while (true) {
            if (!readLine("Has the recipient requested campus delivery? (y/n): ", line) ||
                line == "0") {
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

// Ask for a registered parcel ID.
bool IntakeModule::askExistingParcel(string& parcelId) const {
    string line;
    while (true) {
        if (!readLine("Parcel ID (0 to cancel): ", line) || line == "0")
            return false;

        if (line.empty()) {
            cout << "  Parcel ID is required.\n";
            continue;
        }
        if (!isValidParcelId(line)) {
            cout << "  " << PARCEL_ID_RULE << "\n";
            continue;
        }
        if (registry.search(line) == nullptr) {
            cout << "  No parcel found with ID " << line << ".\n";
            continue;
        }
        parcelId = line;
        return true;
    }
}

// Ask for changes to a parcel's details.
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

    auto askText = [&](const string& prompt, const function<string(const string&)>& check,
                       string& target) {
        while (!cancelled) {
            if (!readLine(prompt, line) || line == "0") {
                cancelled = true;
                return;
            }
            if (line.empty())
                return;
            string error = check(line);
            if (error.empty()) {
                target = line;
                return;
            }
            cout << "  " << error << "\n";
        }
    };

    askText("Recipient ID [" + stored->recipientId + "]: ", problemWithRecipientId,
            edited.recipientId);
    askText("Recipient name [" + stored->recipientName + "]: ", problemWithName,
            edited.recipientName);
    askText("Delivery company [" + stored->deliveryCompany + "]: ", problemWithCompany,
            edited.deliveryCompany);

    if (!cancelled) {
        cout << "Parcel type:\n";
        for (int i = 0; i < PARCEL_TYPE_COUNT; i++)
            cout << "  " << (i + 1) << ". " << typeToString(static_cast<ParcelType>(i)) << "\n";

        while (!cancelled) {
            if (!readLine("Parcel type [" + typeToString(stored->parcelType) + "] (1-" +
                              to_string(PARCEL_TYPE_COUNT) + "): ",
                          line) ||
                line == "0") {
                cancelled = true;
                break;
            }
            if (line.empty())
                break;
            int choice = 0;
            if (parseChoice(line, choice) && isValidTypeChoice(choice)) {
                edited.parcelType = static_cast<ParcelType>(choice - 1);
                break;
            }
            cout << "  Please enter a number from 1 to " << PARCEL_TYPE_COUNT << ".\n";
        }
    }

    while (!cancelled) {
        if (!readLine("Arrival [" + stored->arrivalDateTime + "] (YYYY-MM-DD HH:MM): ", line) ||
            line == "0") {
            cancelled = true;
            break;
        }
        if (line.empty())
            break;
        if (isValidDateTime(line) && line <= currentDateTime()) {
            edited.arrivalDateTime = line;
            break;
        }
        cout << "  " << DATE_RULE << " Arrival cannot be in the future.\n";
    }

    while (!cancelled) {
        if (!readLine(string("Campus delivery requested [") +
                          (stored->deliveryRequested ? "Yes" : "No") + "] (y/n): ",
                      line) ||
            line == "0") {
            cancelled = true;
            break;
        }
        if (line.empty())
            break;
        if (line == "y" || line == "Y" || line == "yes" || line == "Yes") {
            edited.deliveryRequested = true;
            break;
        }
        if (line == "n" || line == "N" || line == "no" || line == "No") {
            edited.deliveryRequested = false;
            break;
        }
        cout << "  Please enter y or n.\n";
    }

    if (cancelled) {
        cout << "Update cancelled. Nothing was changed.\n";
        return;
    }

    bool same = edited.recipientId == stored->recipientId &&
                edited.recipientName == stored->recipientName &&
                edited.deliveryCompany == stored->deliveryCompany &&
                edited.parcelType == stored->parcelType &&
                edited.arrivalDateTime == stored->arrivalDateTime &&
                edited.deliveryRequested == stored->deliveryRequested;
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

// Ask for a parcel status change.
void IntakeModule::changeStatusInteractive(int forcedTarget) {
    if (forcedTarget == CANCELLED)
        cout << "\n=== Cancel a Parcel ===\n";
    else if (forcedTarget == MISSING)
        cout << "\n=== Report a Parcel Missing ===\n";
    else if (forcedTarget == ON_HOLD)
        cout << "\n=== Place a Parcel on Hold ===\n";
    else if (forcedTarget == PENDING)
        cout << "\n=== Release a Parcel from Hold ===\n";
    else
        cout << "\n=== Change Parcel Status ===\n";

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
            cout << "Parcel " << id
                 << " is not on hold (current status: " << statusToString(p->status) << ").\n";
            return;
        }
        if (!checkTransition(*p, target, problem)) {
            cout << problem << "\n";
            return;
        }
    } else {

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
            if (!readLine("Choose (1-" + to_string(count) + ", 0 to cancel): ", line) ||
                line == "0") {
                cout << "Cancelled. Nothing was changed.\n";
                return;
            }
            if (parseChoice(line, choice) && choice >= 1 && choice <= count)
                break;
            cout << "  Please enter a number from 1 to " << count << ".\n";
        }
        target = options[choice - 1];
    }

    if (isTerminalStatus(target)) {
        bool yes = false;
        if (!askYesNo("Mark " + id + " as " + statusToString(target) +
                          "? This cannot be undone (y/n): ",
                      yes) ||
            !yes) {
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

// Ask which finished parcel to remove.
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
    if (!askYesNo("Remove " + id + " from the records? This cannot be undone (y/n): ", yes) ||
        !yes) {
        cout << "Cancelled. Nothing was removed.\n";
        return;
    }

    string message;
    removeParcel(id, message);
    cout << message << "\n";
}

// Ask which parcel status to display.
void IntakeModule::statusViewInteractive() {
    cout << "\n=== Parcels by Status ===\n";
    for (int s = 0; s < PARCEL_STATUS_COUNT; s++) {
        ParcelStatus status = static_cast<ParcelStatus>(s);
        cout << right << setw(3) << (s + 1) << ". " << left << setw(22) << statusToString(status)
             << statusCount(status) << "\n";
    }

    string line;
    int choice = 0;
    while (true) {
        if (!readLine("Show which status? (1-" + to_string(PARCEL_STATUS_COUNT) +
                          ", 0 to go back): ",
                      line) ||
            line == "0")
            return;
        if (parseChoice(line, choice) && choice >= 1 && choice <= PARCEL_STATUS_COUNT)
            break;
        cout << "  Please enter a number from 1 to " << PARCEL_STATUS_COUNT << ".\n";
    }
    displayByStatus(static_cast<ParcelStatus>(choice - 1));
}

// Confirm and undo the latest change.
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

// Process a parcel and display the result.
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

// Read a submenu choice.
static int chooseFromSubmenu(const string& title, const char* const items[], int count) {
    cout << "\n--- " << title << " ---\n";
    for (int i = 0; i < count; i++)
        cout << (i + 1) << ". " << items[i] << "\n";
    cout << "0. Back\n";

    string line;
    int choice = 0;
    while (true) {
        if (!readLine("Enter choice: ", line))
            return -1;
        if (parseChoice(line, choice) && choice >= 0 && choice <= count)
            return choice;
        cout << "Invalid choice. Please enter a number from the menu.\n";
    }
}

// Show parcel viewing and search options.
void IntakeModule::maintainMenu() {
    static const char* const items[] = {"Display pending parcels", "View all parcels",
                                        "Search parcel by ID", "View parcels by status"};
    switch (chooseFromSubmenu("Maintain and Locate Parcel Records", items, 4)) {
        case 1:
            displayPending();
            break;
        case 2:
            displayAllParcels();
            break;
        case 3: {
            string id;
            if (!readLine("Enter Parcel ID to search: ", id))
                return;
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

// Show processing options.
void IntakeModule::processMenu() {
    static const char* const items[] = {"Process next pending parcel", "View route queues"};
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

// Show parcel update and removal options.
void IntakeModule::updateMenu() {
    static const char* const items[] = {"Update parcel details", "Change parcel status",
                                        "Cancel a parcel", "Remove a finished parcel record",
                                        "Undo last change (registration or details update)"};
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

// Show missing-parcel and hold options.
void IntakeModule::exceptionMenu() {
    static const char* const items[] = {"Report a parcel missing",
                                        "Place a parcel on hold for investigation",
                                        "Release a parcel from hold"};
    switch (chooseFromSubmenu("Handle Exceptional Parcel Conditions", items, 3)) {
        case 1:
            changeStatusInteractive(MISSING);
            break;
        case 2:
            changeStatusInteractive(ON_HOLD);
            break;
        case 3:
            changeStatusInteractive(PENDING);
            break;
        default:
            break;
    }
}

// Run this module's menu.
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

        if (!readLine("Enter choice: ", line)) {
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
