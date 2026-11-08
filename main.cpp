#include <iostream>
#include <string>
#include "IntakeModule.hpp"
#include "ResourceModule.hpp"
#include "SampleData.hpp"
#include "Validator.hpp"

// TODO (Task 2): #include "ServiceModule.hpp"      // declares: void runServiceModule(IntakeModule& intake);

using namespace std;

int main() {
    IntakeModule intake;
    ResourceModule resources(intake);   // created here so Task 2 and Task 4 can use the same object

    while (true) {
        cout << "\n===== Smart Campus Parcel Collection and Delivery Management System =====\n"
             << "1. Parcel Intake, Sorting and Processing (Task 1)\n"
             << "2. Parcel Service and Collection Management (Task 2)\n"
             << "3. Collection Counter and Delivery Resources (Task 3)\n"
             << "4. Load sample data (40 parcels and 9 resources, for demonstration)\n"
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
            resources.runMenu();
        } else if (line == "4") {
            int loaded = loadSampleData(intake);
            if (loaded > 0)
                cout << loaded << " sample parcels registered. Use Task 1 > 'View all parcels' to see them.\n";
            else
                cout << "No sample parcels were added (they are already loaded).\n";

            int resourcesLoaded = resources.loadSampleResources();
            if (resourcesLoaded > 0)
                cout << resourcesLoaded << " sample resources registered. Use Task 3 to see them.\n";
        } else {
            cout << "Invalid choice. Please enter a number from the menu.\n";
        }
    }
    return 0;
}