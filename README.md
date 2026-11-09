# DataStructureAsgPart2

Build all three tasks together from the `DataStructureAsgPart2` directory. If your
PowerShell terminal is in the parent `Code` directory, run `cd .\DataStructureAsgPart2` first.
This uses the same MSYS2 compiler as `.vscode/tasks.json`:

```powershell
$sources = @(Get-ChildItem task2_service -Filter '*.cpp' | ForEach-Object FullName)
& 'C:\msys64\ucrt64\bin\g++.exe' -std=c++11 -Wall -Wextra -pedantic -Ishared -Itask1_intake -Itask3_resource main.cpp task1_intake/IntakeModule.cpp task3_resource/ResourceModule.cpp @sources -o main.exe
```

then run './main'
