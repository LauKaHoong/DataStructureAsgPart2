#include <iostream>
#include <string>
#include "IntakeModule.hpp"
#include "SampleData.hpp"
#include "Validator.hpp"

// TODO (Task 2): #include "ServiceModule.hpp"      // declares: void runServiceModule(IntakeModule& intake);
// TODO (Task 3): #include "ResourceModule.hpp"     // declares: void runResourceModule(IntakeModule& intake);

using namespace std;

int main() {
    IntakeModule intake;

    while (true) {
        cout << "\n===== Smart Campus Parcel Collection and Delivery Management System =====\n"
             << "1. Parcel Intake, Sorting and Processing (Task 1)\n"
             << "2. Parcel Service and Collection Management (Task 2)\n"
             << "3. Collection Counter and Delivery Resources (Task 3)\n"
             << "4. Load sample data (40 parcels, for demonstration)\n"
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
        } else if (line == "4") {
            int loaded = loadSampleData(intake);
            if (loaded > 0)
                cout << loaded << " sample parcels registered. Use Task 1 > 'View all parcels' to see them.\n";
            else
                cout << "No sample parcels were added (they are already loaded).\n";
        } else {
            cout << "Invalid choice. Please enter a number from the menu.\n";
        }
    }
    return 0;
}