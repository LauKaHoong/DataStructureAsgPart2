# DataStructureAsgPart2

```powershell
$sources = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
g++ -std=c++11 -Wall -Wextra -pedantic -Ishared -Itask1_intake main.cpp task1_intake/IntakeModule.cpp @sources -o main.exe
```

Run `main.exe` from this directory, or pass the Database directory as its first
argument. Main menu option 2 opens Task 2. See task2_service/README.md and
Task2_System_Documentation.docx for behavior, transition tables and test guidance.
