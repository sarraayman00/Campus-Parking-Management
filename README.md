# Campus Parking Management System - Phase 3 Prototype (C++)

Uses only: classes, inheritance, `virtual` functions (abstract classes, polymorphism), pointers, `vector`, `string`, and basic file output. Compiles with plain g++, no libraries.

```
g++ main.cpp -o parking     # the program
./parking

g++ tests.cpp -o tests      # automated tests (doctest.h is included in this folder)
./tests
```

Demo users (password `secret123`): `S1001` student, `T2001` staff, `A3001` administrator, `O4001` security officer. The main menu also provides option `6. Register account` for new Student and Staff accounts.

## Files (MVC)

| File | Part | What is inside |
|---|---|---|
| `Models.h` | Model | All classes: `User` (abstract) with `Student`, `Staff`, `Administrator`, `SecurityOfficer`; `Permit` (abstract) with `ParkingPermit`, `VisitorPass`; `Vehicle`, `ParkingZone`, `Violation`, `Database` |
| `Controllers.h` | Controller | One class per feature, all inherit from `Controller`: `AuthController`, `VehicleController`, `PermitController`, `PaymentController`, `ZoneController`, `VisitorController`, `GateController`, `ViolationController`, `ReportController` |
| `View.h` | View | All `cout` / `cin` code for showing lists and asking questions |
| `main.cpp` | View | The menus of each role and the gate terminal |
| `ParkingSystem.h` | - | Creates the database and controllers, and the demo data |
| `Helpers.h` | - | Small functions (plate cleaning, money text, fee and fine amounts) |
| `tests.cpp` | Tests | doctest automated tests, including regression tests for duplicate entry, invalid exit, permit approval, and account registration |
| `doctest.h` | Tests | Header-only doctest framework used by `tests.cpp` |
| `MANUAL_TESTING.md` | Tests | 25 manual test cases; record Pass/Fail after interactive execution |
| `REFINED_DESIGN.md` | Design | Updated class diagram covering implemented model, controller, and application classes; MVC and SOLID explanation |

## OOP in this project

* **Encapsulation**: data members are `private` / `protected` and used through functions (for example a zone can only change its count with `enter()` and `leave()`, so the capacity can never be exceeded).
* **Inheritance**: `Student`, `Staff`, `Administrator`, `SecurityOfficer` inherit `User`. `ParkingPermit` and `VisitorPass` inherit `Permit`. All controllers inherit `Controller`.
* **Polymorphism** (virtual functions): `getMaxVehicles()`, `getPermitDays()`, `getZoneType()`... give different answers for each user type. The gate and the officer call `isValid()` on a `Permit*` and do not care whether it is a parking permit or a visitor pass.
* **Abstraction**: `User` and `Permit` are abstract classes (pure virtual functions).

## Data management

All data is kept in object structures: `vector`s inside the `Database` class (allowed by the project text). Reports can be saved to a text/CSV file.

## Decisions and assumptions

1. **Time** is simple: a day number and an hour (start: day 1, hour 9). Main menu option 4 changes it, so expiry and visitor hours can be tested.
2. **Permit length**: FR-2 says renewal adds 12 months, UC-02 says a student permit is one semester. Staff permits last 365 days (12 months), student permits 150 days (assumed semester). Test AT-2.2 uses a staff member.
3. **Gate "Keep"**: used when the plate cannot be read; an officer must check manually (UC-04 flow 1a).
4. **Offline gate**: when the gate goes offline it stores a copy of all permits and uses only that copy until it is online again.
5. **Payment, e-mail/SMS, QR code and the gate hardware are simulated.** Payment method `declined` always fails (for testing), `card`, `wallet`, `kiosk` succeed. Messages are kept in the outbox (main menu option 5).
6. **Fees and fines** are assumed amounts in `Helpers.h`.
7. A fine for a visitor's car is charged to the **host**.
8. A vehicle of a user with unpaid fines gets status Pending and must be approved by the administrator.
9. Passwords are stored as plain text to keep the code simple (a real system must store salted hashes: NFR-2). HTTPS, Arabic language, backups and the web interface (NFR 6, 7, 9) are not part of this prototype.
10. The class diagram of Phase 2 is an image that could not be read, so the class names come from the use cases. Rename them if your diagram uses other names.
