# Trace a resident save in Visual Studio

The packaged executable runs without an IDE. To debug source code use the
generated Visual Studio solution and its Debug configuration.

## Start a demo session

1. Generate a Visual Studio build with the Windows CMake setup in the README.
   Open Dormitory.slnx (or Dormitory.sln) from the generated build directory.
2. Select Debug and x64. If needed, right-click Dormitory in Solution Explorer
   and choose Set as Startup Project. The generated debugger settings add Qt
   to PATH and pass --demo. Launching the executable directly does not apply
   these settings.
3. In dormitory_core open services.cpp. Find DirectoryService::saveResident
   and put the cursor on the line that trims the name. Press F9 to set a breakpoint.
4. Press F5. Check the Demo label before entering any data. Select Add resident,
   type a fictional name with spaces on both sides and choose Save.
5. The debugger pauses before trimming. In Locals inspect name, then press F10
   once and compare it. original is empty for an insertion. Step to the
   repository.storeResident call, then press F11 to inspect the SQL implementation.
6. Press F5 to resume. Verify that the name appears in Residents. Close the
   application or press Shift+F5 to stop. Demo records disappear at exit.

If the breakpoint is hollow, check that the correct Debug executable and
matching PDB were built from this source. In Debug > Windows > Modules,
inspect the symbols for Dormitory.exe. Editing files requires another build.

## Why this code is split

- [main.cpp](../main.cpp) constructs the SQLite repository, then the service,
  then the window. Their lifetimes end in reverse order.
- [forms.cpp](../forms.cpp) collects the text and passes it to the service.
- [services.cpp](../services.cpp) enforces non-empty names and positive bed counts.
- [directoryrepository.h](../directoryrepository.h) defines the write interface.
  [directoryrepository.cpp](../directoryrepository.cpp) binds values and checks
  for stale edits. Reading lists still uses SQL models on the default connection.
- [tests.cpp](../tests.cpp) includes directoryValidation. It supplies a recording
  repository to check validation without writing to SQLite.

The Visual Studio solution is generated. Change CMakeLists.txt to add new
source files and regenerate the solution instead of editing generated projects.
