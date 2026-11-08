# DataStructureAsgPart2

```powershell
$sources = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
g++ -std=c++11 -Wall -Wextra -pedantic -Ishared -Itask1_intake -Itask3_resource main.cpp task1_intake/IntakeModule.cpp task3_resource/ResourceModule.cpp @sources -o main.exe
```

Build as C++11: the shared database helper includes `windows.h`, which clashes with
`std::byte` under C++17 because the headers use `using namespace std`.

Run `main.exe` from this directory, or pass the Database directory as its first
argument. Main menu option 2 opens Task 2 and option 3 opens Task 3. See
task2_service/README.md and Task2_System_Documentation.docx for Task 2 behavior,
transition tables and test guidance.

Task 2 and Task 3 are connected in `task3_resource/ResourceLink.hpp`: starting a
request in Task 2 assigns the longest-idle suitable resource (the request stays
Pending if none is free), and completing or cancelling it frees the resource.
Task 3 saves its resources to `Database/resources.txt`. Option 4 loads 9 sample
resources when none exist.

Task 3 tests (run from a scratch folder; they create `resource_tests_db/` there):

```powershell
$t2 = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
g++ -std=c++11 -Wall -Wextra -Ishared -Itask1_intake -Itask3_resource task3_resource/ResourceModuleTests.cpp task3_resource/ResourceModule.cpp task1_intake/IntakeModule.cpp @t2 -o resource_tests.exe
```
