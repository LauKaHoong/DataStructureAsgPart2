#include <iostream>
#include <string>
#include "IntakeModule.hpp"
#include <exception>
#include "Validator.hpp"
#include "task2_service/ServiceModule.hpp"


using namespace std;

int main(int argc, char* argv[]) {
    try {
    IntakeModule intake(argc > 1 ? argv[1] : "Database");
    ServiceModule services(intake);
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
            services.runMenu();
        } else if (line == "3") {
            // TODO (Task 3): Call the resource module's menu here once its interface is provided.
            continue;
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
