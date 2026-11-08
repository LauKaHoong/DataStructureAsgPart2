# Task 2 — Service and Collection Management

Implemented in separate feature files: ServiceCreate.cpp, ServiceView.cpp,
ServiceProcess.cpp, ServiceCancel.cpp, ServiceRedelivery.cpp and
ServicePersistence.cpp. ServiceModule.cpp owns the menu and shared rules;
ServiceModule.hpp declares one persistent module instance. Request.hpp defines
the existing service types/statuses and the 12-column request record.

RequestList is a custom linked list owning all request history. The custom sorted
RequestPriorityQueue references Pending requests. Ordering is priority, request
timestamp, then creation sequence. Priority: special handling 1, return 2,
delivery/re-delivery 3, collection 4. Queue insertion/removal by ID is O(n),
peek is O(1); record lookup is O(n). Only one active request per parcel is allowed.

Run main.exe from the project directory or supply the Database directory as its
first argument. Main menu option 2 opens Task 2. The program loads automatically
and saves every successful mutation; closed requests stay searchable.

Task 3 has no source files in the provided project. Task 2 therefore offers an
explicit staff-confirmed processing mode without resource assignment. Refusing
confirmation leaves the request Pending. resources.txt is not read or written.
Required resource-call integration points are inline in processing/cancellation
code; resource function names there are proposed, not existing implementations.

Task 1 changes are limited to service guards, route consistency, database-path
access, and a coordinated parcel/route/request commit. The same journal recovers
all three files before startup loading. Only one writer is supported. Save errors
terminate the application: restart rather than continuing with changed memory.

Existing statuses are retained. A successful campus delivery uses COLLECTED,
the terminal status allowed by Task 1. After a failed delivery the request is
CANCELLED, the parcel stays OUT_FOR_DELIVERY and rejoins DELIVERY; a new RE_DELIVERY
request requires that failed attempt and the front position in that route.
The existing status set has no dedicated delivery-failed/waiting-retry state.
Special handling completion routes onward without reclassifying the parcel's type.

All callers are assumed to be campus staff operating this console prototype;
there is no login subsystem. Handover verifies recipient ID. In a deployed system,
identity authentication and real resource assignment would be additional work.

Build from the project directory with g++ (or use the updated VS Code task):

```powershell
$sources = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
g++ -std=c++11 -Wall -Wextra -pedantic -Ishared -Itask1_intake main.cpp task1_intake/IntakeModule.cpp @sources -o main.exe
```

Tests are in tests/ServiceModuleTest.cpp. Compile with IntakeModule.cpp and all
Task 2 .cpp files (not main.cpp). Run the test executable with a new, disposable
directory as its argument. It creates and deliberately modifies test TXT files.
For the failure test, create a directory named service_requests.txt.next inside
a separate disposable directory, then pass that directory and `failure`.

See Task2_System_Documentation.docx for actual statuses, transitions, routes,
file/function mappings, flowchart, test coverage and limitations.
