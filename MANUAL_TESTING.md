# Manual Test Plan

Compile and start: `g++ main.cpp -o parking` then `./parking`.
Demo users (password `secret123`): **S1001** student, **T2001** staff, **A3001** administrator, **O4001** security officer.
Zone ids when the program starts: `Z-1` Student Lot (3 spaces), `Z-2` Staff Lot (2), `Z-3` Visitor Lot (2), `Z-4` Reserved Lot (1).
Time starts at day 1, hour 9. Change it with main menu option 4. Ownership document is only checked by its ending, so type any name like `car.pdf`.
Menu numbers below: M = student/staff menu, A = administrator menu, O = officer menu, G = gate terminal. Main menu option 6 registers a Student or Staff account. Manual execution status: not yet recorded; fill Pass/Fail after running each scenario on the interactive program.

| ID | Requirement | Steps | Expected result |
|---|---|---|---|
| MT-01 | FR-1 / AT-1.1 / Account registration | From the main menu choose 6 and register a Student account; verify the member menu opens. Log out, log in as S1001. M1: plate `ABC 123`, Toyota, Corolla, `car.pdf` | Account is created and can log in. Vehicle is "registered: Approved". M2 shows plate `ABC123`. Main menu 5 shows the confirmation e-mail |
| MT-02 | FR-1 / AT-1.2 | M1 with an empty plate. Then M1 with document `car.exe` | An error message each time. M2 shows no new vehicle |
| MT-03 | UC-01 3a | As S1001 register 3 vehicles | The 3rd is refused (limit 2). T2001 may register 3, not 4 |
| MT-04 | UC-01 3b | Register the same plate twice (also as `abc-123`) | "already registered" |
| MT-05 | FR-2 / UC-02 | S1001: M3 plate `ABC123`, zone `Z-1`. Log out, log in as A3001: A3 with the permit id. Log in as S1001: M4 with the permit id and method `card` | Permit is Pending, then Approved, then Active with an expiry day (about 151). A receipt number is shown |
| MT-06 | UC-02 4a | Repeat MT-05 but pay with method `declined` | "The payment was declined." Permit stays Approved |
| MT-07 | AT-2.2 | T2001: register a car, get a permit in `Z-2` as in MT-05, then M5 with method `wallet` | New receipt, status Active, expiry moved forward by 365 days |
| MT-08 | UC-02 2a | Fill `Z-1` with gate entries (G1, 3 times, see MT-14), then apply for a permit in it | Permit is "On hold: Zone is currently full" |
| MT-09 | FR-3 / UC-06 | Any menu: "View parking availability" | One line per zone: free spaces, capacity and status (Available / Full / Reserved) |
| MT-10 | AT-3 | Use a different vehicle with a valid permit for each G1 entry until the zone is full. Use G2 only for a plate that previously entered that zone. Try entering the same plate twice and exiting an unknown/empty plate | Duplicate entry and invalid exit are refused without changing occupancy. Valid entry/exit changes free count by 1; zone shows Full at capacity and never goes above capacity or below 0 |
| MT-11 | FR-4 / AT-4.1 | As T2001: M9 visitor `Guest`, plate `VIS 1`, `guest@mail.com`, day 1, from 10 to 12 | Pass id and QR code shown. Main menu 5 shows the message to guest@mail.com |
| MT-12 | AT-4.2 | After MT-11: main menu 4 set day 1 hour 13, then G1 plate `VIS1` zone `Z-3`. Then set hour 11 and repeat | Hour 13: CLOSED. Hour 11: OPEN |
| MT-13 | UC-03 2a | M9 with start 20 and end 30, or end before start | Rejected: invalid hours (one day only) |
| MT-14 | FR-6 / AT-6 | Do MT-05, then G1 plate `ABC123` zone `Z-1` | OPEN. Availability shows 1 car in the Student Lot |
| MT-15 | FR-6 | G1 with an unknown plate | CLOSED with a reason |
| MT-16 | UC-04 1a | G1 with an empty plate | KEEP: a security officer must check manually |
| MT-17 | NFR-5 | G3 (go offline), then G1 plate `ABC123` `Z-1`. G3 again | OPEN while offline (stored permits). Unknown plate is still CLOSED |
| MT-18 | FR-5 / AT-5 | Log in as O4001: O1 plate `ABC123`, zone `Z-2` (staff zone) | "Wrong zone", fine 100.00. S1001's fines go up. E-mail in the outbox |
| MT-19 | UC-05 2a | O1 plate `ABC123`, zone `Z-1` | "allowed here. No violation." |
| MT-20 | UC-05 4a | O1 with plate `GHOST1` | "Unregistered vehicle: alert sent". O3 lists the plate |
| MT-21 | AT-2.1 | S1001: M7 then M8 with the fine id and method `wallet` | Receipt shown, fine becomes Paid, unpaid total is 0.00 |
| MT-22 | Appeal | A3001: A4 with an unpaid fine id | "Fine waived." Owner's total goes down |
| MT-23 | NFR-3 | Log in as S1001 and as O4001 and compare menus. Run `./tests` | Students and officers have no approve options. The tests prove refused actions are blocked and written to the audit log |
| MT-24 | UC-07 | A3001: A7, type `history`, days 1 to 5, zone empty, save as `out.csv` | Lines are shown and the file `out.csv` is created. A range without data shows "No records match the selected filters." |
| MT-25 | A5 / A6 | A3001: create a zone, then change a capacity to lower than its cars | New zone appears in availability. Lowering below the current cars is refused |
