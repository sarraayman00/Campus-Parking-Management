// tests.cpp - unit and integration tests written with the doctest framework
//
// Compile:  g++ -std=c++11 tests.cpp -o tests
// Run:      ./tests        (./tests -s also shows the passing checks)
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include "doctest.h"
#include <ctime>
#include "ParkingSystem.h"
using namespace std;

// registers a vehicle, then applies, approves and pays a permit. Returns the permit.
ParkingPermit* makeActivePermit(ParkingSystem& s, string userId, string plate, string zoneType) {
    User* user = s.db.findUser(userId);
    s.vehicles.registerVehicle(user, plate, "Make", "Model", "own.pdf");
    ParkingPermit* p = s.permits.apply(user, plate, s.zoneIdOfType(zoneType));
    s.permits.approve(s.db.findUser("A3001"), p->getId());
    s.permits.activate(user, p->getId(), "card");
    return p;
}

// ---------------------------------------------------------------- FR-1
TEST_CASE("AT-1.1 valid vehicle registration") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    clock_t start = clock();
    Vehicle* v = s.vehicles.registerVehicle(sara, "abc 123", "Toyota", "Corolla", "own.pdf");
    double seconds = double(clock() - start) / CLOCKS_PER_SEC;
    CHECK_MESSAGE(v != NULL, "AT-1.1 vehicle is stored");
    CHECK_MESSAGE((v != NULL && v->getPlate() == "ABC123"), "AT-1.1 plate is normalised");
    CHECK_MESSAGE((v != NULL && (v->getStatus() == "Approved" || v->getStatus() == "Pending")), "AT-1.1 status is Approved or Pending");
    CHECK_MESSAGE(seconds < 2, "AT-1.1 done within 2 seconds");
    CHECK_MESSAGE((s.db.outbox.size() == 1 && s.db.outbox[0].to == "sara@uni.edu"), "AT-1.1 confirmation e-mail created");
}

TEST_CASE("AT-1.2 missing or wrong information") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    CHECK_MESSAGE(s.vehicles.registerVehicle(sara, "", "Toyota", "Corolla", "own.pdf") == NULL, "AT-1.2 empty plate rejected");
    CHECK_MESSAGE(s.vehicles.registerVehicle(sara, "XYZ1", "Toyota", "Corolla", "") == NULL, "AT-1.2 missing document rejected");
    CHECK_MESSAGE(s.vehicles.registerVehicle(sara, "XYZ1", "Toyota", "Corolla", "car.exe") == NULL, "AT-1.2 wrong document type rejected");
    CHECK_MESSAGE(s.db.vehicles.size() == 0, "AT-1.2 nothing was saved");
}

TEST_CASE("vehicle limits and duplicate plates") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    User* tarek = s.db.findUser("T2001");
    s.vehicles.registerVehicle(sara, "S1", "A", "B", "d.pdf");
    s.vehicles.registerVehicle(sara, "S2", "A", "B", "d.pdf");
    CHECK_MESSAGE(s.vehicles.registerVehicle(sara, "S3", "A", "B", "d.pdf") == NULL, "student limit is 2 vehicles");
    s.vehicles.registerVehicle(tarek, "T1", "A", "B", "d.pdf");
    s.vehicles.registerVehicle(tarek, "T2", "A", "B", "d.pdf");
    s.vehicles.registerVehicle(tarek, "T3", "A", "B", "d.pdf");
    CHECK_MESSAGE(s.vehicles.registerVehicle(tarek, "T4", "A", "B", "d.pdf") == NULL, "staff limit is 3 vehicles");
    CHECK_MESSAGE(s.vehicles.registerVehicle(tarek, "s-1", "A", "B", "d.pdf") == NULL, "duplicate plate rejected");
}

TEST_CASE("user with fines gets Pending") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    sara->addFine(50);
    Vehicle* v = s.vehicles.registerVehicle(sara, "P1", "A", "B", "d.pdf");
    CHECK_MESSAGE((v != NULL && v->getStatus() == "Pending"), "user with fines gets status Pending");
}

// ---------------------------------------------------------------- FR-2
TEST_CASE("AT-2.1 view permit and pay fine") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    User* officer = s.db.findUser("O4001");
    ParkingPermit* p = makeActivePermit(s, "S1001", "AAA111", "Student");
    CHECK_MESSAGE(p->getStatus() == "Active", "AT-2.1 active permit is shown");
    InspectionResult r = s.violations.inspect(officer, "AAA111", s.zoneIdOfType("Staff"));
    REQUIRE(r.violation != NULL);
    CHECK_MESSAGE(sara->getFines() > 0, "AT-2.1 user has an outstanding fine");
    bool paid = s.payments.payFine(sara, r.violation->getId(), "card");
    CHECK_MESSAGE((paid && s.payments.lastPayment != NULL && s.payments.lastPayment->receiptNo != ""), "AT-2.1 payment confirmed with receipt");
    CHECK_MESSAGE((r.violation->getStatus() == "Paid" && sara->getFines() == 0), "AT-2.1 fine is paid and balance is 0");
}

TEST_CASE("AT-2.2 renew permit") {
    ParkingSystem s; s.seedDemoData();
    User* tarek = s.db.findUser("T2001");
    ParkingPermit* p = makeActivePermit(s, "T2001", "BBB222", "Staff");
    int oldExpiry = p->getExpiryDay();
    bool ok = s.permits.renew(tarek, p->getId(), "wallet");
    CHECK_MESSAGE(ok, "AT-2.2 renewal accepted");
    CHECK_MESSAGE(p->getStatus() == "Active", "AT-2.2 status is Active");
    CHECK_MESSAGE(p->getExpiryDay() == oldExpiry + 365, "AT-2.2 expiry extended by 12 months (365 days)");
    CHECK_MESSAGE((s.permits.lastPayment != NULL && s.permits.lastPayment->receiptNo != ""), "AT-2.2 receipt created");
}

TEST_CASE("renew after expiry") {
    ParkingSystem s; s.seedDemoData();
    User* tarek = s.db.findUser("T2001");
    ParkingPermit* p = makeActivePermit(s, "T2001", "BBB333", "Staff");
    s.db.day = s.db.day + 400;
    s.permits.listPermits(tarek);
    CHECK_MESSAGE(p->getStatus() == "Expired", "permit becomes Expired after its end date");
    s.permits.renew(tarek, p->getId(), "card");
    CHECK_MESSAGE(p->getExpiryDay() == s.db.day + 365, "renewing an expired permit starts today");
}

TEST_CASE("declined payment") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.vehicles.registerVehicle(sara, "CCC444", "A", "B", "d.pdf");
    ParkingPermit* p = s.permits.apply(sara, "CCC444", s.zoneIdOfType("Student"));
    s.permits.approve(s.db.findUser("A3001"), p->getId());
    bool ok = s.permits.activate(sara, p->getId(), "declined");
    CHECK_MESSAGE((!ok && p->getStatus() == "Approved"), "failed payment does not activate the permit");
    CHECK_MESSAGE(s.db.payments.size() == 0, "failed payment creates no receipt");
}

TEST_CASE("permit on hold when zone is full") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.vehicles.registerVehicle(sara, "DDD555", "A", "B", "d.pdf");
    string zoneId = s.zoneIdOfType("Student");
    for (int i = 0; i < 3; i++) s.zones.recordEntry(zoneId, "X" + to_string(i));   // zone capacity is 3
    ParkingPermit* p = s.permits.apply(sara, "DDD555", zoneId);
    CHECK_MESSAGE((p != NULL && p->getStatus() == "On hold"), "application is put on hold when the zone is full");
}

TEST_CASE("student cannot use a staff zone") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.vehicles.registerVehicle(sara, "FFF777", "A", "B", "d.pdf");
    CHECK_MESSAGE(s.permits.apply(sara, "FFF777", s.zoneIdOfType("Staff")) == NULL, "student cannot apply for a staff zone");
}

// ---------------------------------------------------------------- FR-3
TEST_CASE("AT-3 fifty entry and exit events") {
    ParkingSystem s; s.seedDemoData();
    User* admin = s.db.findUser("A3001");
    string zoneId = s.zoneIdOfType("Student");
    s.zones.setCapacity(admin, zoneId, 100);
    for (int i = 0; i < 40; i++) s.zones.recordEntry(zoneId, "CAR" + to_string(i));
    ParkingZone* zone = s.db.findZone(zoneId);
    int freeBefore = zone->getFreeSpaces();

    bool allOk = true;
    clock_t start = clock();
    for (int i = 0; i < 50; i++) {            // 30 entries and 20 exits
        bool ok;
        if (i % 5 < 3) ok = s.zones.recordEntry(zoneId, "NEW" + to_string(i));
        else ok = s.zones.recordExit(zoneId, "CAR" + to_string((i / 5) * 4 + (i % 5) - 3));
        if (!ok) allOk = false;
    }
    double seconds = double(clock() - start) / CLOCKS_PER_SEC;
    CHECK_MESSAGE(allOk, "AT-3 all 50 events processed without error");
    CHECK_MESSAGE(zone->getFreeSpaces() == freeBefore - 10, "AT-3 final count is correct (30 in, 20 out)");
    CHECK_MESSAGE(seconds < 50, "AT-3 each event is processed within 1 second");
    CHECK_MESSAGE(zone->getStatus() == "Available", "AT-3 status is Available");
}

TEST_CASE("capacity is never exceeded") {
    ParkingSystem s; s.seedDemoData();
    string zoneId = s.zoneIdOfType("Staff");     // capacity 2
    s.zones.recordEntry(zoneId, "A1");
    s.zones.recordEntry(zoneId, "B1");
    ParkingZone* zone = s.db.findZone(zoneId);
    CHECK_MESSAGE(zone->getStatus() == "Full", "zone status becomes Full");
    CHECK_MESSAGE(!s.zones.recordEntry(zoneId, "C"), "capacity can never be exceeded");
    CHECK_MESSAGE(zone->getOccupied() == 2, "occupancy stays at capacity");
    CHECK_MESSAGE(s.db.findZone(s.zoneIdOfType("Reserved"))->getStatus() == "Reserved", "reserved zone shows Reserved");
}

// ---------------------------------------------------------------- FR-4
TEST_CASE("AT-4.1 issue visitor pass") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    VisitorPass* pass = s.visitors.issuePass(sara, "Guest", "VIS 1", "guest@mail.com", 1, 10, 12);
    CHECK_MESSAGE(pass != NULL, "AT-4.1 pass is created");
    CHECK_MESSAGE((pass != NULL && pass->getQrCode().substr(0, 3) == "QR-"), "AT-4.1 pass has a QR code");
    CHECK_MESSAGE((!s.db.outbox.empty() && s.db.outbox[0].to == "guest@mail.com"), "AT-4.1 pass is sent to the visitor");
    CHECK_MESSAGE(s.db.findCredentials("VIS1").size() == 1, "AT-4.1 gate can see the pass");
}

TEST_CASE("AT-4.2 pass works only during visit hours") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.visitors.issuePass(sara, "Guest", "VIS 1", "guest@mail.com", 1, 10, 12);
    string zoneId = s.zoneIdOfType("Visitor");
    s.db.hour = 13;
    CHECK_MESSAGE(s.gate.processEntry("VIS1", zoneId).decision == "CLOSED", "AT-4.2 entry after the visit hours is denied");
    s.db.hour = 8;
    CHECK_MESSAGE(s.gate.processEntry("VIS1", zoneId).decision == "CLOSED", "AT-4.2 entry before the visit hours is denied");
    s.db.hour = 11;
    CHECK_MESSAGE(s.gate.processEntry("VIS1", zoneId).decision == "OPEN", "AT-4.2 entry during the visit hours is allowed");
}

TEST_CASE("invalid passes are rejected") {
    ParkingSystem s; s.seedDemoData();
    User* tarek = s.db.findUser("T2001");
    User* officer = s.db.findUser("O4001");
    CHECK_MESSAGE(s.visitors.issuePass(tarek, "G", "V1", "g@x.com", 1, 20, 30) == NULL, "pass longer than one day is rejected");
    CHECK_MESSAGE(s.visitors.issuePass(tarek, "", "V1", "g@x.com", 1, 10, 11) == NULL, "missing visitor name is rejected");
    CHECK_MESSAGE(s.visitors.issuePass(officer, "G", "V1", "g@x.com", 1, 10, 11) == NULL, "an officer cannot host a visitor");
}

TEST_CASE("visitor zone fully booked") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.visitors.issuePass(sara, "G", "V1", "g@x.com", 1, 10, 12);
    s.visitors.issuePass(sara, "G", "V2", "g@x.com", 1, 10, 12);       // visitor zone capacity is 2
    CHECK_MESSAGE(s.visitors.issuePass(sara, "G", "V3", "g@x.com", 1, 10, 12) == NULL, "visitor zone fully booked");
    CHECK_MESSAGE(s.visitors.issuePass(sara, "G", "V3", "g@x.com", 1, 13, 14) != NULL, "another time slot is free");
}

// ---------------------------------------------------------------- FR-5
TEST_CASE("AT-5 violation and fine") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    User* officer = s.db.findUser("O4001");
    s.vehicles.registerVehicle(sara, "VIO111", "A", "B", "d.pdf");
    clock_t start = clock();
    InspectionResult r = s.violations.inspect(officer, "vio 111", s.zoneIdOfType("Student"));
    double seconds = double(clock() - start) / CLOCKS_PER_SEC;
    CHECK_MESSAGE(r.outcome == "VIOLATION", "AT-5 violation record is created");
    CHECK_MESSAGE(seconds < 60, "AT-5 created within 60 seconds");
    CHECK_MESSAGE((r.violation != NULL && r.violation->getType() == "No valid permit"), "AT-5 type is No valid permit");
    CHECK_MESSAGE((r.violation != NULL && r.violation->getAmount() == 200), "AT-5 exact fine amount (200)");
    CHECK_MESSAGE(sara->getFines() == 200, "AT-5 fine added to the owner's balance");
    CHECK_MESSAGE((s.db.outbox.size() == 2 && s.db.outbox[1].subject.substr(0, 9) == "Parking v"), "AT-5 e-mail sent to the owner");
}

TEST_CASE("valid permit gives no fine") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "OK1", "Student");
    InspectionResult r = s.violations.inspect(s.db.findUser("O4001"), "OK1", s.zoneIdOfType("Student"));
    CHECK_MESSAGE((r.outcome == "COMPLIANT" && s.db.violations.size() == 0), "valid permit: no violation, no fine");
}

TEST_CASE("unregistered vehicle alert") {
    ParkingSystem s; s.seedDemoData();
    InspectionResult r = s.violations.inspect(s.db.findUser("O4001"), "GHOST9", s.zoneIdOfType("Student"));
    CHECK_MESSAGE((r.outcome == "UNREGISTERED" && s.db.alerts.size() == 1), "unregistered plate creates an alert");
}

TEST_CASE("expired visitor pass, host pays") {
    ParkingSystem s; s.seedDemoData();
    User* tarek = s.db.findUser("T2001");
    s.visitors.issuePass(tarek, "G", "VX1", "g@x.com", 1, 10, 11);
    s.db.hour = 15;
    InspectionResult r = s.violations.inspect(s.db.findUser("O4001"), "VX1", s.zoneIdOfType("Visitor"));
    CHECK_MESSAGE((r.violation != NULL && r.violation->getType() == "Expired visitor pass"), "expired visitor pass is a violation");
    CHECK_MESSAGE(tarek->getFines() == 150, "the host receives the fine");
}

TEST_CASE("admin waives a fine") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.vehicles.registerVehicle(sara, "W1", "A", "B", "d.pdf");
    InspectionResult r = s.violations.inspect(s.db.findUser("O4001"), "W1", s.zoneIdOfType("Student"));
    REQUIRE(r.violation != NULL);
    s.violations.waive(s.db.findUser("A3001"), r.violation->getId());
    CHECK_MESSAGE((r.violation->getStatus() == "Waived" && sara->getFines() == 0), "waived fine is removed from the balance");
}

// ---------------------------------------------------------------- FR-6
TEST_CASE("AT-6 gate opens for active permit") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "GATE1", "Student");
    string zoneId = s.zoneIdOfType("Student");
    clock_t start = clock();
    GateResult r = s.gate.processEntry("gate1", zoneId);
    double seconds = double(clock() - start) / CLOCKS_PER_SEC;
    CHECK_MESSAGE(r.decision == "OPEN", "AT-6 gate opens for an active permit");
    CHECK_MESSAGE(seconds < 1.5, "AT-6 gate opens within 1.5 seconds");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 1, "AT-6 occupancy is updated");
}

TEST_CASE("gate denies or keeps") {
    ParkingSystem s; s.seedDemoData();
    string zoneId = s.zoneIdOfType("Student");
    CHECK_MESSAGE(s.gate.processEntry("NOPE1", zoneId).decision == "CLOSED", "gate stays closed without a permit");
    CHECK_MESSAGE(s.gate.processEntry("", zoneId).decision == "KEEP", "unreadable plate gives KEEP");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 0, "denied cars do not change the occupancy");
}

TEST_CASE("expired permit is denied") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "OLD1", "Student");
    s.db.day = s.db.day + 200;
    CHECK_MESSAGE(s.gate.processEntry("OLD1", s.zoneIdOfType("Student")).decision == "CLOSED", "expired permit is denied");
}

TEST_CASE("gate denies when zone is full") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "T2001", "FULL1", "Staff");
    string zoneId = s.zoneIdOfType("Staff");
    s.zones.recordEntry(zoneId, "A");
    s.zones.recordEntry(zoneId, "B");
    GateResult r = s.gate.processEntry("FULL1", zoneId);
    CHECK_MESSAGE((r.decision == "CLOSED" && r.reason.find("full") != string::npos), "entry is denied when the zone is full");
}

TEST_CASE("offline gate") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "OFF1", "Student");
    s.gate.setOnline(false);
    string zoneId = s.zoneIdOfType("Student");
    CHECK_MESSAGE(s.gate.processEntry("OFF1", zoneId).decision == "OPEN", "offline gate uses the stored permits");
    CHECK_MESSAGE(s.gate.processEntry("OFF2", zoneId).decision == "CLOSED", "offline gate denies unknown plates");
    s.gate.setOnline(true);
    CHECK_MESSAGE(s.gate.isOnline(), "gate can go back online");
}

TEST_CASE("exit frees a space") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "EXIT1", "Student");
    string zoneId = s.zoneIdOfType("Student");
    s.gate.processEntry("EXIT1", zoneId);
    s.gate.processExit("EXIT1", zoneId);
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 0, "exit frees the space");
}


TEST_CASE("duplicate vehicle entry and invalid exits are rejected") {
    ParkingSystem s; s.seedDemoData();
    string zoneId = s.zoneIdOfType("Student");
    CHECK_MESSAGE(s.zones.recordEntry(zoneId, "dup 123"), "first vehicle entry is recorded");
    CHECK_MESSAGE(!s.zones.recordEntry(zoneId, "DUP123"), "duplicate entry is rejected after plate normalization");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 1, "duplicate entry does not increase occupancy");
    CHECK_MESSAGE(!s.zones.recordExit(zoneId, ""), "empty plate cannot exit");
    CHECK_MESSAGE(!s.zones.recordExit(zoneId, "OTHER1"), "a vehicle not recorded in the zone cannot exit");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 1, "invalid exits do not decrease occupancy");
    CHECK_MESSAGE(s.zones.recordExit(zoneId, "DUP 123"), "the recorded vehicle can exit");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 0, "valid exit decreases occupancy once");
}

TEST_CASE("gate rejects a duplicate entry") {
    ParkingSystem s; s.seedDemoData();
    makeActivePermit(s, "S1001", "GATE1", "Student");
    string zoneId = s.zoneIdOfType("Student");
    CHECK_MESSAGE(s.gate.processEntry("GATE1", zoneId).decision == "OPEN", "first gate entry is accepted");
    CHECK_MESSAGE(s.gate.processEntry("GATE1", zoneId).decision == "CLOSED", "second gate entry is rejected");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 1, "duplicate gate entry is counted only once");
    CHECK_MESSAGE(s.gate.processExit("", zoneId).decision == "CLOSED", "empty plate exit is rejected");
    CHECK_MESSAGE(s.db.findZone(zoneId)->getOccupied() == 1, "empty plate exit does not change occupancy");
}

TEST_CASE("on-hold permit cannot be approved while its zone is full") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    string zoneId = s.zoneIdOfType("Student");
    s.vehicles.registerVehicle(sara, "HOLD1", "Make", "Model", "own.pdf");
    s.zones.recordEntry(zoneId, "CAR1");
    s.zones.recordEntry(zoneId, "CAR2");
    s.zones.recordEntry(zoneId, "CAR3");
    ParkingPermit* p = s.permits.apply(sara, "HOLD1", zoneId);
    REQUIRE(p != NULL);
    CHECK_MESSAGE(p->getStatus() == "On hold", "permit is placed on hold when zone is full");
    CHECK_MESSAGE(!s.permits.approve(s.db.findUser("A3001"), p->getId()), "admin cannot approve while zone remains full");
    CHECK_MESSAGE(p->getStatus() == "On hold", "permit remains on hold while zone is full");
    s.zones.recordExit(zoneId, "CAR3");
    CHECK_MESSAGE(s.permits.approve(s.db.findUser("A3001"), p->getId()), "permit can be approved after capacity becomes available");
    CHECK_MESSAGE(p->getStatus() == "Approved", "permit status changes to Approved after the hold condition is resolved");
}

TEST_CASE("permit approval is blocked while owner has outstanding fines") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    s.vehicles.registerVehicle(sara, "FINE1", "Make", "Model", "own.pdf");
    ParkingPermit* p = s.permits.apply(sara, "FINE1", s.zoneIdOfType("Student"));
    REQUIRE(p != NULL);
    sara->addFine(50);
    CHECK_MESSAGE(!s.permits.approve(s.db.findUser("A3001"), p->getId()), "admin cannot approve while owner has unpaid fines");
    CHECK_MESSAGE(p->getStatus() == "Pending", "permit status is not changed when approval is refused");
    sara->reduceFines(50);
    CHECK_MESSAGE(s.permits.approve(s.db.findUser("A3001"), p->getId()), "permit can be approved after fines are cleared");
}

TEST_CASE("student account can be registered") {
    ParkingSystem s; s.seedDemoData();
    User* created = s.auth.createUser("Student", "S9001", "New Student", "new@student.edu", "password1");
    REQUIRE(created != NULL);
    CHECK_MESSAGE(s.db.findUser("S9001") == created, "registered account is stored in the database");
    CHECK_MESSAGE(s.auth.login("S9001", "password1") == created, "new account can log in");
}

// ---------------------------------------------------------------- others
TEST_CASE("login and duplicate users") {
    ParkingSystem s; s.seedDemoData();
    CHECK_MESSAGE(s.auth.login("S1001", "secret123") != NULL, "login with the right password");
    CHECK_MESSAGE(s.auth.login("S1001", "wrong") == NULL, "login with a wrong password fails");
    CHECK_MESSAGE(s.auth.createUser("Student", "S1001", "Dup", "d@uni.edu", "secret123") == NULL, "duplicate user id rejected");
}

TEST_CASE("access control and audit log") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    CHECK_MESSAGE(!s.permits.approve(sara, "PRM-1"), "a student cannot approve permits");
    CHECK_MESSAGE(s.violations.inspect(sara, "A1", s.zoneIdOfType("Student")).outcome == "", "a student cannot inspect cars");
    CHECK_MESSAGE(s.db.auditLog.size() == 2, "refused actions are written to the audit log");
}

TEST_CASE("reports and export") {
    ParkingSystem s; s.seedDemoData();
    User* sara = s.db.findUser("S1001");
    User* admin = s.db.findUser("A3001");
    s.vehicles.registerVehicle(sara, "REP1", "A", "B", "d.pdf");
    s.violations.inspect(s.db.findUser("O4001"), "REP1", s.zoneIdOfType("Student"));
    vector<string> lines = s.reports.generate(admin, "violations", 1, 5, "");
    CHECK_MESSAGE(lines.size() == 2, "report has a header line and 1 record");
    CHECK_MESSAGE(s.reports.exportToFile(lines, "test_report.csv"), "report is saved to a file");
    CHECK_MESSAGE(!s.reports.exportToFile(lines, "no_such_folder/report.csv"), "export failure is reported");
    CHECK_MESSAGE(s.reports.generate(admin, "permits", 1, 5, "").empty(), "report without records gives no lines");
    CHECK_MESSAGE(s.reports.message == "No records match the selected filters.", "report explains that nothing matched");
}
