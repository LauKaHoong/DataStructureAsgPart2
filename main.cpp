#include <iostream>
#include <string>
#include <exception>
#include "IntakeModule.hpp"
#include "ResourceLink.hpp"
#include "Validator.hpp"
#include "task2_service/ServiceModule.hpp"

using namespace std;

// Run the program.
int main(int argc, char* argv[]) {
    try {
        IntakeModule intake(argc > 1 ? argv[1] : "Database");
        ServiceModule services(intake);
        ResourceModule resources(intake);
        connectServiceAndResources(services, resources);
        cout << "Loaded " << intake.totalParcels() << " parcels from text files.\n";

        while (true) {
            cout << "\n===== Smart Campus Parcel Collection and Delivery Management System =====\n"
                 << "1. Parcel Intake, Sorting and Processing (Task 1)\n"
                 << "2. Parcel Service and Collection Management (Task 2)\n"
                 << "3. Collection Counter and Delivery Resources (Task 3)\n"
                 << "4. Load sample resources (9 resources, for demonstration)\n"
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
                services.runMenu();
            } else if (line == "3") {
                resources.runMenu();
            } else if (line == "4") {
                int resourcesLoaded = resources.loadSampleResources();
                if (resourcesLoaded > 0)
                    cout
                        << resourcesLoaded
                        << " sample resources registered. Use Task 3 to see them.\n"
                        << "Requests already in progress wait for a resource: assign them with Task 3 option 5.\n";
                else
                    cout << "No sample resources were added (they are already loaded).\n";
            } else {
                cout << "Invalid choice. Please enter a number from the menu.\n";
            }
        }
        return 0;
    } catch (const exception& error) {
        cerr << "Database error: " << error.what()
             << "\nProgram stopped to prevent further unsaved changes.\n";
        return 1;
    }
}
