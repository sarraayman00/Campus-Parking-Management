// main.cpp - the program: menus for every role (uses the View and the Controllers)
//
// Compile:  g++ main.cpp -o parking
// Run:      ./parking
#include <iostream>
#include "ParkingSystem.h"
#include "View.h"
using namespace std;

ParkingSystem sys;
View view;

// ---------------------------------------------------------------- student / staff menu
void memberMenu(User* user) {
    int choice = -1;
    while (choice != 0) {
        view.showTitle(user->getRole() + " menu - " + user->getName());
        cout << "1. Register a vehicle" << endl;
        cout << "2. My vehicles" << endl;
        cout << "3. Apply for a permit" << endl;
        cout << "4. Pay and activate an approved permit" << endl;
        cout << "5. Renew a permit" << endl;
        cout << "6. My permits" << endl;
        cout << "7. My fines" << endl;
        cout << "8. Pay a fine" << endl;
        cout << "9. Issue a visitor pass" << endl;
        cout << "10. View parking availability" << endl;
        cout << "0. Log out" << endl;
        choice = view.askNumber("Choice");

        if (choice == 1) {
            string plate = view.ask("Plate number");
            string make = view.ask("Make");
            string model = view.ask("Model");
            string doc = view.ask("Ownership document file name (.pdf/.jpg)");
            sys.vehicles.registerVehicle(user, plate, make, model, doc);
            view.showMessage(sys.vehicles.message);
        } else if (choice == 2) {
            view.showVehicles(sys.vehicles.listVehicles(user));
        } else if (choice == 3) {
            view.showZones(&sys.db);
            string plate = view.ask("Plate number");
            string zone = view.ask("Zone id");
            sys.permits.apply(user, plate, zone);
            view.showMessage(sys.permits.message);
        } else if (choice == 4) {
            view.showPermits(sys.permits.listPermits(user));
            string id = view.ask("Permit id");
            string method = view.ask("Payment method (card/wallet/kiosk)");
            sys.permits.activate(user, id, method);
            view.showMessage(sys.permits.message);
        } else if (choice == 5) {
            view.showPermits(sys.permits.listPermits(user));
            string id = view.ask("Permit id");
            string method = view.ask("Payment method (card/wallet/kiosk)");
            sys.permits.renew(user, id, method);
            view.showMessage(sys.permits.message);
        } else if (choice == 6) {
            view.showPermits(sys.permits.listPermits(user));
        } else if (choice == 7) {
            view.showFines(sys.violations.listViolations(user));
            view.showMessage("Unpaid total: " + money(user->getFines()));
        } else if (choice == 8) {
            view.showFines(sys.payments.unpaidFines(user));
            string id = view.ask("Fine id");
            string method = view.ask("Payment method (card/wallet/kiosk)");
            sys.payments.payFine(user, id, method);
            view.showMessage(sys.payments.message);
        } else if (choice == 9) {
            string name = view.ask("Visitor name");
            string plate = view.ask("Visitor plate number");
            string contact = view.ask("Visitor e-mail or phone");
            int day = view.askNumber("Visit day number");
            int start = view.askNumber("Start hour (0-23)");
            int end = view.askNumber("End hour (1-24)");
            sys.visitors.issuePass(user, name, plate, contact, day, start, end);
            view.showMessage(sys.visitors.message);
        } else if (choice == 10) {
            view.showAvailability(&sys.db);
        }
    }
}

// ---------------------------------------------------------------- security officer menu
void officerMenu(User* user) {
    int choice = -1;
    while (choice != 0) {
        view.showTitle("Security officer menu - " + user->getName());
        cout << "1. Inspect a parked vehicle" << endl;
        cout << "2. Record illegal parking" << endl;
        cout << "3. View unregistered-vehicle alerts" << endl;
        cout << "4. View parking availability" << endl;
        cout << "0. Log out" << endl;
        choice = view.askNumber("Choice");

        if (choice == 1 || choice == 2) {
            view.showZones(&sys.db);
            string plate = view.ask("Plate number");
            string zone = view.ask("Zone id");
            if (choice == 1) sys.violations.inspect(user, plate, zone);
            else sys.violations.recordIllegalParking(user, plate, zone);
            view.showMessage(sys.violations.message);
        } else if (choice == 3) {
            if (sys.db.alerts.empty()) cout << "(no alerts)" << endl;
            for (int i = 0; i < (int)sys.db.alerts.size(); i++)
                cout << "Unregistered plate: " << sys.db.alerts[i] << endl;
        } else if (choice == 4) {
            view.showAvailability(&sys.db);
        }
    }
}

// ---------------------------------------------------------------- administrator menu
void adminMenu(User* user) {
    int choice = -1;
    while (choice != 0) {
        view.showTitle("Administrator menu - " + user->getName());
        cout << "1. Pending vehicles and permits" << endl;
        cout << "2. Approve a vehicle" << endl;
        cout << "3. Approve a permit" << endl;
        cout << "4. Waive (cancel) a fine" << endl;
        cout << "5. Create a zone" << endl;
        cout << "6. Change a zone capacity" << endl;
        cout << "7. Generate a report" << endl;
        cout << "8. View parking availability" << endl;
        cout << "9. View all fines" << endl;
        cout << "0. Log out" << endl;
        choice = view.askNumber("Choice");

        if (choice == 1) {
            view.showVehicles(sys.vehicles.pendingVehicles());
            view.showPermits(sys.permits.pendingPermits());
        } else if (choice == 2) {
            sys.vehicles.approveVehicle(user, view.ask("Plate number"));
            view.showMessage(sys.vehicles.message);
        } else if (choice == 3) {
            sys.permits.approve(user, view.ask("Permit id"));
            view.showMessage(sys.permits.message);
        } else if (choice == 4) {
            view.showFines(sys.violations.listViolations(user));
            sys.violations.waive(user, view.ask("Fine id"));
            view.showMessage(sys.violations.message);
        } else if (choice == 5) {
            string type = view.ask("Type (Student/Staff/Visitor/Reserved)");
            string name = view.ask("Zone name");
            int capacity = view.askNumber("Capacity");
            sys.zones.createZone(user, name, type, capacity);
            view.showMessage(sys.zones.message);
        } else if (choice == 6) {
            view.showZones(&sys.db);
            string id = view.ask("Zone id");
            int capacity = view.askNumber("New capacity");
            sys.zones.setCapacity(user, id, capacity);
            view.showMessage(sys.zones.message);
        } else if (choice == 7) {
            string type = view.ask("Report type (violations/permits/history)");
            int from = view.askNumber("From day");
            int to = view.askNumber("To day");
            string zone = view.ask("Zone id (empty = all zones)");
            vector<string> lines = sys.reports.generate(user, type, from, to, zone);
            view.showMessage(sys.reports.message);
            view.showLines(lines);
            if (!lines.empty()) {
                string file = view.ask("Save to file (empty = do not save)");
                if (file != "") {
                    sys.reports.exportToFile(lines, file);
                    view.showMessage(sys.reports.message);
                }
            }
        } else if (choice == 8) {
            view.showAvailability(&sys.db);
        } else if (choice == 9) {
            view.showFines(sys.violations.listViolations(user));
        }
    }
}

// ---------------------------------------------------------------- gate terminal (simulator)
void gateTerminal() {
    int choice = -1;
    while (choice != 0) {
        view.showTitle(string("Gate terminal - ") + (sys.gate.isOnline() ? "ONLINE" : "OFFLINE"));
        cout << "1. A vehicle arrives (scan plate)" << endl;
        cout << "2. A vehicle leaves" << endl;
        cout << "3. Switch online / offline" << endl;
        cout << "0. Back" << endl;
        choice = view.askNumber("Choice");

        if (choice == 1) {
            view.showZones(&sys.db);
            string plate = view.ask("Scanned plate (empty = unreadable)");
            string zone = view.ask("Zone id");
            view.showGateResult(sys.gate.processEntry(plate, zone));
        } else if (choice == 2) {
            view.showZones(&sys.db);
            string plate = view.ask("Plate number");
            string zone = view.ask("Zone id");
            view.showGateResult(sys.gate.processExit(plate, zone));
        } else if (choice == 3) {
            sys.gate.setOnline(!sys.gate.isOnline());
            view.showMessage(sys.gate.isOnline() ? "Gate is online." : "Gate is offline (using stored permits).");
        }
    }
}

// ---------------------------------------------------------------- main
int main() {
    sys.seedDemoData();
    cout << "Campus Parking Management System" << endl;
    cout << "Demo users: S1001 (student), T2001 (staff), A3001 (admin), O4001 (officer)" << endl;
    cout << "Password for all: secret123" << endl;

    int choice = -1;
    while (choice != 0) {
        view.showTitle("Main menu");
        view.showTime(&sys.db);
        cout << "1. Log in" << endl;
        cout << "2. Gate terminal (simulator)" << endl;
        cout << "3. Parking availability" << endl;
        cout << "4. Set current day and hour (for testing)" << endl;
        cout << "5. Show outbox (e-mails / SMS)" << endl;
        cout << "6. Register account" << endl;
        cout << "0. Exit" << endl;
        choice = view.askNumber("Choice");

        if (choice == 1) {
            string id = view.ask("User ID");
            string password = view.ask("Password");
            User* user = sys.auth.login(id, password);
            view.showMessage(sys.auth.message);
            if (user != NULL) {
                if (user->isAdmin()) adminMenu(user);
                else if (user->isOfficer()) officerMenu(user);
                else memberMenu(user);
            }
        } else if (choice == 2) {
            gateTerminal();
        } else if (choice == 3) {
            view.showAvailability(&sys.db);
        } else if (choice == 4) {
            sys.db.day = view.askNumber("Day number");
            sys.db.hour = view.askNumber("Hour (0-23)");
        } else if (choice == 5) {
            view.showOutbox(&sys.db);
        } else if (choice == 6) {
            cout << "Available account types: Student, Staff" << endl;
            string role = view.ask("Account type");
            string id = view.ask("User ID");
            string name = view.ask("Full name");
            string email = view.ask("E-mail");
            string password = view.ask("Password (at least 6 characters)");
            User* user = sys.auth.createUser(role, id, name, email, password);
            view.showMessage(sys.auth.message);
            if (user != NULL) memberMenu(user);
        }
    }
    cout << "Goodbye." << endl;
    return 0;
}
