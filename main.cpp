#include <iostream>
#include <string>
#include "IntakeModule.hpp"
#include <exception>
#include "Validator.hpp"

// TODO (Task 2): #include "ServiceModule.hpp"      // declares: void runServiceModule(IntakeModule& intake);
// TODO (Task 3): #include "ResourceModule.hpp"     // declares: void runResourceModule(IntakeModule& intake);

using namespace std;

int main(int argc, char* argv[]) {
    try {
    IntakeModule intake(argc > 1 ? argv[1] : "Database");
    cout << "Loaded " << intake.totalParcels() << " parcels from text files.\n";

    while (true) {
        cout << "\n===== Smart Campus Parcel Collection and Delivery Management System =====\n"
             << "1. Parcel Intake, Sorting and Processing (Task 1)\n"
             << "2. Parcel Service and Collection Management (Task 2)\n"
             << "3. Collection Counter and Delivery Resources (Task 3)\n"
             << "0. Exit\n"
             << "Enter choice: ";

        string line;
        if (!getline(cin, line)) {                  
            cout << "\n";
            break;
        }
        line = trim(line);

        if (line == "0") {
            cout << "Goodbye.\n";
            break;
        } else if (line == "1") {
            intake.runMenu();
        } else if (line == "2") {
            cout << "Task 2 is not connected yet.\n";
            // TODO (Task 2): runServiceModule(intake);
        } else if (line == "3") {
            cout << "Task 3 is not connected yet.\n";
            // TODO (Task 3): runResourceModule(intake);
        } else {
            cout << "Invalid choice. Please enter a number from the menu.\n";
        }
    }
    return 0;
    } catch (const std::exception& error) {
        cerr << "Database error: " << error.what()
             << "\nProgram stopped to prevent further unsaved changes.\n";
        return 1;
    }
}
