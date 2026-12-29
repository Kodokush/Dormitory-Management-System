# Local accounts and permissions

## Getting started

Start normally to use the file-backed residence. The first operator creates
the initial administrator, including after an upgrade. Use a trusted Windows
profile for setup. Choose a username with 3 to 48 ASCII letters, digits,
dots, underscores or hyphens and a password of 15 to 256 characters.
Usernames are case insensitive. There is no default account or built-in
password recovery. Keep access to an administrator account.

![Administrator setup](setup.png)

Open Account, then Manage accounts. Create an account and choose its role.
An administrator can disable or enable another account. Changing the staff
directory does not change sign-in privileges. Every local user can change
their own password and sign out. A forgotten password requires another
administrator to create a replacement account and disable the old one.
There is no self-service recovery for the last administrator.

| Role | Workspace |
| --- | --- |
| Administrator | Full dashboard, all record types, stay date corrections, archiving and restoration, activity log, reports, rates, account management and backup or restore |
| Accountant | Payment history, corrections, payment report, room and personal rates, rent balances |
| Technician | Room list, occupancy and service mode. No resident history or floor edits |
| Security officer | Incident list, resident and assignee selectors, reporting and editing incidents |

![Accountant workspace using demo records](accountant.png)

## Session and password handling

[main.cpp](../main.cpp) opens the residence and then prompts for access before
creating a workspace. Sign-out destroys the window. Restricted sessions construct
only the permitted models. [access.cpp](../access.cpp) checks the active role
on protected service operations. A disabled account or changed password
invalidates older sessions through a revision counter. The application also
checks open sessions every 15 seconds, so revocation can interrupt a draft.

The account store uses a separate named SQLite connection. Each password
has a random 16-byte salt and a 32-byte PBKDF2-HMAC-SHA256 digest with 600000
iterations. Windows uses [CNG](https://learn.microsoft.com/en-us/windows/win32/api/bcrypt/nf-bcrypt-bcryptderivekeypbkdf2).
The portable implementation uses [Qt Network](https://doc.qt.io/qt-6/qpassworddigestor.html).
See [OWASP password storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Password_Storage_Cheat_Sheet.html).
No network service is required.

## Boundaries

These roles apply within this application. Anyone who controls the Windows
profile, application binaries or SQLite files can bypass application controls.
The files are unencrypted. There is no central identity service, login
throttling or tamper-resistant logging. The [activity log](ACTIVITY.md)
records signed-in operators. Responsible staff are selected separately. The demo has
no password challenge and permits role switching only for an in-memory database.

A residence backup excludes accounts.sqlite. Restoring one keeps local users
and credentials. Protect accounts.sqlite separately when moving a complete
installation. Close all instances before making a private copy. If the
residence is marked as configured but the account file is missing, startup
stops. Restore the matching account file. Never publish either SQLite file.

## Debugging exercise

1. Launch the Visual Studio Debug target with `--demo`. Choose Switch role
   and select Technician. Only room operations are available.
2. Set a breakpoint on `Access::require` in [roomprofile.cpp](../roomprofile.cpp)
   inside `saveRoomSettings`. Open B-202, choose Maintenance and save.
3. Step into [access.cpp](../access.cpp). The requested role is Technician.
   Inspect the active account and compare the two roles. Switch to
   Administrator and repeat to see the administrator rule.
4. In [tests.cpp](../tests.cpp) run rolePermissions to see a direct payment
   write rejected for the same technician. The test bypasses the widgets.

## Recovering initial setup

The account store and the residence use separate SQLite connections. The
first administrator insert is held in an account transaction until the
residence acknowledges a pending setup marker. If this write fails the
insert rolls back. After the account transaction commits, the application
marks setup complete before signing in.

On restart, an existing empty account table with a pending marker permits
a retry. A populated account store with a pending or legacy zero marker
completes registration. A missing account file with a pending or complete
marker stops sign-in. These steps support recovery across two files.
They do not form one atomic cross-file transaction.

The fileUpgrade test simulates a read-only residence and interrupted setup
both before and after the first administrator commit.

## Verification

The localAccounts test drives the setup and login dialogs, checks password
derivation against Qt, tests disabled and signed-out sessions and changes a
password. rolePermissions checks both allowed and denied service operations.
backupWorkflow reopens the local store and simulates a missing accounts file
in a disposable directory. Real user files are not used in these tests.
