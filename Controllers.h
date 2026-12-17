// Controllers.h - the CONTROLLER part of MVC: the business logic of each feature.
// Every controller inherits from Controller. A function returns false / NULL when it fails
// and puts the reason in "message" (the View prints it).
#ifndef CONTROLLERS_H
#define CONTROLLERS_H

#include <fstream>
#include "Models.h"
using namespace std;

class Controller {
protected:
    Database* db;

public:
    string message;           // result text for the View
    Payment* lastPayment;     // last receipt created by charge()

    Controller(Database* database) {
        db = database;
        message = "";
        lastPayment = NULL;
    }
    virtual ~Controller() {}

    // Role-based access control: refused actions are written to the audit log
    bool checkPermission(User* user, bool permitted, string action) {
        if (permitted)
            return true;
        string who = "anonymous";
        if (user != NULL)
            who = user->getId();
        db->auditLog.push_back(who + " tried to " + action);
        message = "You are not allowed to " + action + ".";
        return false;
    }

    // Simulated payment gateway. Method "declined" always fails (used for testing).
    Payment* charge(User* user, double amount, string method, string purpose, string relatedId) {
        if (method == "declined") {
            message = "The payment was declined.";
            return NULL;
        }
        if (method != "card" && method != "wallet" && method != "kiosk") {
            message = "Unsupported payment method. Use card, wallet or kiosk.";
            return NULL;
        }
        Payment* p = new Payment;
        p->receiptNo = db->newId("RCT");
        p->userId = user->getId();
        p->method = method;
        p->purpose = purpose;
        p->relatedId = relatedId;
        p->amount = amount;
        db->payments.push_back(p);
        lastPayment = p;
        return p;
    }
};

// =====================================================================
//  User accounts
// =====================================================================
class AuthController : public Controller {
public:
    AuthController(Database* d) : Controller(d) {}

    User* createUser(string role, string id, string name, string email, string password) {
        if (id == "" || name == "" || email == "") {
            message = "All fields are required.";
            return NULL;
        }
        if (password.length() < 6) {
            message = "Password must be at least 6 characters.";
            return NULL;
        }
        if (db->findUser(id) != NULL) {
            message = "User ID already exists.";
            return NULL;
        }
        User* user = NULL;
        if (role == "Student") user = new Student(id, name, email, password);
        else if (role == "Staff") user = new Staff(id, name, email, password);
        else if (role == "Administrator") user = new Administrator(id, name, email, password);
        else if (role == "SecurityOfficer") user = new SecurityOfficer(id, name, email, password);
        else {
            message = "Unknown role.";
            return NULL;
        }
        db->users.push_back(user);
        message = "User created.";
        return user;
    }

    User* login(string id, string password) {
        User* user = db->findUser(id);
        if (user == NULL || !user->checkPassword(password)) {
            message = "Invalid user ID or password.";
            return NULL;
        }
        message = "Welcome " + user->getName() + " (" + user->getRole() + ").";
        return user;
    }
};

// =====================================================================
//  FR-1  Vehicle registration
// =====================================================================
class VehicleController : public Controller {
public:
    VehicleController(Database* d) : Controller(d) {}

    Vehicle* registerVehicle(User* user, string plate, string make, string model, string document) {
        if (!checkPermission(user, user != NULL && user->getMaxVehicles() > 0, "register a vehicle"))
            return NULL;

        plate = normalizePlate(plate);
        if (plate == "" || make == "" || model == "" || document == "") {
            message = "Missing information: plate, make, model and ownership document are required.";
            return NULL;
        }
        if (!endsWith(document, ".pdf") && !endsWith(document, ".jpg") && !endsWith(document, ".jpeg")) {
            message = "The ownership document must be a PDF or JPEG file.";
            return NULL;
        }
        if (db->findVehicle(plate) != NULL) {
            message = "Plate " + plate + " is already registered.";
            return NULL;
        }
        int count = 0;
        for (int i = 0; i < (int)db->vehicles.size(); i++)
            if (db->vehicles[i]->getOwnerId() == user->getId() && db->vehicles[i]->getStatus() != "Rejected")
                count++;
        if (count >= user->getMaxVehicles()) {
            message = "A " + user->getRole() + " may register at most " + to_string(user->getMaxVehicles()) + " vehicles.";
            return NULL;
        }

        Vehicle* v = new Vehicle(plate, user->getId(), make, model, document);
        if (user->getFines() > 0)
            v->setStatus("Pending");        // must be approved by the administrator
        else
            v->setStatus("Approved");
        db->vehicles.push_back(v);
        db->sendMessage(user->getEmail(), "Vehicle registration received",
                        "Vehicle " + plate + " is now " + v->getStatus() + ".");
        message = "Vehicle " + plate + " registered: " + v->getStatus() + ".";
        return v;
    }

    bool approveVehicle(User* admin, string plate) {
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "approve a vehicle"))
            return false;
        Vehicle* v = db->findVehicle(normalizePlate(plate));
        if (v == NULL) {
            message = "Vehicle not found.";
            return false;
        }
        v->setStatus("Approved");
        User* owner = db->findUser(v->getOwnerId());
        if (owner != NULL)
            db->sendMessage(owner->getEmail(), "Vehicle approved", "Vehicle " + v->getPlate() + " was approved.");
        message = "Vehicle approved.";
        return true;
    }

    vector<Vehicle*> listVehicles(User* user) {
        vector<Vehicle*> list;
        for (int i = 0; i < (int)db->vehicles.size(); i++)
            if (db->vehicles[i]->getOwnerId() == user->getId()) list.push_back(db->vehicles[i]);
        return list;
    }

    vector<Vehicle*> pendingVehicles() {
        vector<Vehicle*> list;
        for (int i = 0; i < (int)db->vehicles.size(); i++)
            if (db->vehicles[i]->getStatus() == "Pending") list.push_back(db->vehicles[i]);
        return list;
    }
};

// =====================================================================
//  FR-2  Permits: apply, approve, pay, renew
// =====================================================================
class PermitController : public Controller {
private:
    bool isOpenStatus(string status) {
        return status == "Pending" || status == "On hold" || status == "Approved" || status == "Active";
    }

public:
    PermitController(Database* d) : Controller(d) {}

    ParkingPermit* apply(User* user, string plate, string zoneId) {
        if (!checkPermission(user, user != NULL && user->getMaxVehicles() > 0, "apply for a permit"))
            return NULL;
        plate = normalizePlate(plate);
        Vehicle* v = db->findVehicle(plate);
        if (v == NULL) {
            message = "Vehicle not found.";
            return NULL;
        }
        if (v->getOwnerId() != user->getId()) {
            message = "That vehicle belongs to another user.";
            return NULL;
        }
        if (v->getStatus() != "Approved") {
            message = "The vehicle is not approved yet.";
            return NULL;
        }
        ParkingZone* zone = db->findZone(zoneId);
        if (zone == NULL) {
            message = "Zone not found.";
            return NULL;
        }
        if (zone->getType() != user->getZoneType()) {
            message = "A " + user->getRole() + " cannot hold a permit for a " + zone->getType() + " zone.";
            return NULL;
        }
        for (int i = 0; i < (int)db->permits.size(); i++) {
            ParkingPermit* p = db->permits[i];
            if (p->getPlate() == plate && p->getZoneId() == zoneId && isOpenStatus(p->getStatus())) {
                message = "This vehicle already has a permit for that zone. Use renew.";
                return NULL;
            }
        }

        ParkingPermit* permit = new ParkingPermit(db->newId("PRM"), user->getId(), plate, zoneId,
                                                  permitFee(zone->getType()));
        // application is put on hold if the user owes fines or the zone is full
        if (user->getFines() > 0)
            permit->putOnHold("Outstanding fines must be paid first");
        else if (zone->isFull())
            permit->putOnHold("Zone is currently full");
        db->permits.push_back(permit);

        db->sendMessage(user->getEmail(), "Permit application received",
                        "Permit " + permit->getId() + " is " + permit->getStatus() + ".");
        message = "Permit " + permit->getId() + ": " + permit->getStatus();
        if (permit->getHoldReason() != "")
            message += " (" + permit->getHoldReason() + ")";
        return permit;
    }

    // administrator approves (or releases a permit that was on hold)
    bool approve(User* admin, string permitId) {
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "approve a permit"))
            return false;
        ParkingPermit* p = db->findPermit(permitId);
        if (p == NULL) {
            message = "Permit not found.";
            return false;
        }
        if (p->getStatus() != "Pending" && p->getStatus() != "On hold") {
            message = "Permit is " + p->getStatus() + " and cannot be approved.";
            return false;
        }
        // Re-check the conditions that may have placed the permit on hold.
        User* permitOwner = db->findUser(p->getOwnerId());
        ParkingZone* permitZone = db->findZone(p->getZoneId());
        if (permitOwner == NULL || permitZone == NULL) {
            message = "Permit owner or parking zone could not be found.";
            return false;
        }
        if (permitOwner->getFines() > 0) {
            message = "Permit cannot be approved while the owner has outstanding fines.";
            return false;
        }
        if (permitZone->isFull()) {
            message = "Permit cannot be approved because the zone is currently full.";
            return false;
        }
        p->approve();
        User* owner = db->findUser(p->getOwnerId());
        if (owner != NULL)
            db->sendMessage(owner->getEmail(), "Permit approved", "Permit " + p->getId() + " is approved. Please pay " + money(p->getFee()) + ".");
        message = "Permit approved.";
        return true;
    }

    // pay the fee of an approved permit and activate it
    bool activate(User* user, string permitId, string method) {
        ParkingPermit* p = db->findPermit(permitId);
        if (p == NULL) {
            message = "Permit not found.";
            return false;
        }
        if (p->getOwnerId() != user->getId()) {
            message = "That permit belongs to another user.";
            return false;
        }
        if (p->getStatus() != "Approved") {
            message = "Permit is " + p->getStatus() + ". Only approved permits can be paid.";
            return false;
        }
        Payment* pay = charge(user, p->getFee(), method, "Permit fee", p->getId());
        if (pay == NULL) {
            db->sendMessage(user->getEmail(), "Payment failed", "The permit was not activated.");
            return false;           // permit is not changed
        }
        p->activate(db->day, user->getPermitDays());
        db->sendMessage(user->getEmail(), "Permit activated", "Receipt " + pay->receiptNo + ". Valid until day " + to_string(p->getExpiryDay()) + ".");
        message = "Permit active until day " + to_string(p->getExpiryDay()) + ". Receipt " + pay->receiptNo + ".";
        return true;
    }

    // renew: pay again, status Active, expiry moves forward
    bool renew(User* user, string permitId, string method) {
        ParkingPermit* p = db->findPermit(permitId);
        if (p == NULL) {
            message = "Permit not found.";
            return false;
        }
        if (p->getOwnerId() != user->getId()) {
            message = "That permit belongs to another user.";
            return false;
        }
        p->checkExpired(db->day);
        if (p->getStatus() != "Active" && p->getStatus() != "Expired") {
            message = "Permit is " + p->getStatus() + " and cannot be renewed.";
            return false;
        }
        if (user->getFines() > 0) {
            message = "Pay your fines before renewing the permit.";
            return false;
        }
        Payment* pay = charge(user, p->getFee(), method, "Permit renewal", p->getId());
        if (pay == NULL)
            return false;
        p->renew(db->day, user->getPermitDays());
        db->sendMessage(user->getEmail(), "Permit renewed", "Receipt " + pay->receiptNo + ". Valid until day " + to_string(p->getExpiryDay()) + ".");
        message = "Permit renewed until day " + to_string(p->getExpiryDay()) + ". Receipt " + pay->receiptNo + ".";
        return true;
    }

    vector<ParkingPermit*> listPermits(User* user) {
        vector<ParkingPermit*> list;
        for (int i = 0; i < (int)db->permits.size(); i++) {
            if (db->permits[i]->getOwnerId() == user->getId()) {
                db->permits[i]->checkExpired(db->day);
                list.push_back(db->permits[i]);
            }
        }
        return list;
    }

    vector<ParkingPermit*> pendingPermits() {
        vector<ParkingPermit*> list;
        for (int i = 0; i < (int)db->permits.size(); i++)
            if (db->permits[i]->getStatus() == "Pending" || db->permits[i]->getStatus() == "On hold")
                list.push_back(db->permits[i]);
        return list;
    }
};

// pay fines online (part of FR-2)
class PaymentController : public Controller {
public:
    PaymentController(Database* d) : Controller(d) {}

    vector<Violation*> unpaidFines(User* user) {
        vector<Violation*> list;
        for (int i = 0; i < (int)db->violations.size(); i++)
            if (db->violations[i]->getOwnerId() == user->getId() && db->violations[i]->getStatus() == "Unpaid")
                list.push_back(db->violations[i]);
        return list;
    }

    bool payFine(User* user, string violationId, string method) {
        Violation* v = db->findViolation(violationId);
        if (v == NULL) {
            message = "Fine not found.";
            return false;
        }
        if (v->getOwnerId() != user->getId()) {
            message = "That fine belongs to another user.";
            return false;
        }
        if (v->getStatus() != "Unpaid") {
            message = "The fine is already " + v->getStatus() + ".";
            return false;
        }
        Payment* pay = charge(user, v->getAmount(), method, "Fine payment", v->getId());
        if (pay == NULL)
            return false;
        v->setStatus("Paid");
        user->reduceFines(v->getAmount());
        db->sendMessage(user->getEmail(), "Fine paid", "Receipt " + pay->receiptNo + ".");
        message = "Fine paid. Receipt " + pay->receiptNo + ".";
        return true;
    }
};

// =====================================================================
//  FR-3  Zones and real-time space tracking
// =====================================================================
class ZoneController : public Controller {
public:
    ZoneController(Database* d) : Controller(d) {}

    ParkingZone* createZone(User* admin, string name, string type, int capacity) {
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "create a zone"))
            return NULL;
        if (name == "" || capacity < 0 ||
            (type != "Student" && type != "Staff" && type != "Visitor" && type != "Reserved")) {
            message = "Invalid zone data.";
            return NULL;
        }
        ParkingZone* z = new ParkingZone(db->newId("Z"), name, type, capacity);
        db->zones.push_back(z);
        message = "Zone " + z->getId() + " created.";
        return z;
    }

    bool setCapacity(User* admin, string zoneId, int capacity) {
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "change a zone capacity"))
            return false;
        ParkingZone* z = db->findZone(zoneId);
        if (z == NULL) {
            message = "Zone not found.";
            return false;
        }
        if (!z->setCapacity(capacity)) {
            message = "Capacity cannot be lower than the current number of cars.";
            return false;
        }
        message = "Capacity updated.";
        return true;
    }

    // Check the latest occupancy event for a plate in any zone.
    bool isVehicleParked(string plate) {
        for (int i = (int)db->events.size() - 1; i >= 0; i--) {
            if (db->events[i].plate == plate)
                return db->events[i].kind == "Entry";
        }
        return false;
    }

    // Check whether the latest event for a plate in this zone is an entry.
    bool isVehicleInside(string zoneId, string plate) {
        for (int i = (int)db->events.size() - 1; i >= 0; i--) {
            if (db->events[i].zoneId == zoneId && db->events[i].plate == plate)
                return db->events[i].kind == "Entry";
        }
        return false;
    }

    // a sensor / gate reports a car entering: free spaces - 1
    bool recordEntry(string zoneId, string plate) {
        plate = normalizePlate(plate);
        if (plate == "") {
            message = "A valid plate number is required.";
            return false;
        }
        ParkingZone* z = db->findZone(zoneId);
        if (z == NULL) {
            message = "Zone not found.";
            return false;
        }
        // A vehicle cannot be counted more than once, even across different zones.
        if (isVehicleParked(plate)) {
            message = "Vehicle " + plate + " is already recorded inside a parking zone.";
            return false;
        }
        if (!z->enter()) {
            message = "Zone " + z->getName() + " is full.";
            return false;
        }
        saveEvent(z, plate, "Entry");
        return true;
    }

    // a car leaving: free spaces + 1
    bool recordExit(string zoneId, string plate) {
        plate = normalizePlate(plate);
        if (plate == "") {
            message = "A valid plate number is required for exit.";
            return false;
        }
        ParkingZone* z = db->findZone(zoneId);
        if (z == NULL) {
            message = "Zone not found.";
            return false;
        }
        if (!isVehicleInside(zoneId, plate)) {
            message = "Vehicle " + plate + " is not recorded inside this zone.";
            return false;
        }
        if (!z->leave()) {
            message = "Zone " + z->getName() + " is already empty.";
            return false;
        }
        saveEvent(z, plate, "Exit");
        return true;
    }

private:
    void saveEvent(ParkingZone* z, string plate, string kind) {
        OccupancyEvent e;
        e.zoneId = z->getId();
        e.plate = plate;
        e.kind = kind;
        e.occupiedAfter = z->getOccupied();
        e.day = db->day;
        e.hour = db->hour;
        db->events.push_back(e);
    }
};

// =====================================================================
//  FR-4  Visitor passes
// =====================================================================
class VisitorController : public Controller {
public:
    VisitorController(Database* d) : Controller(d) {}

    // A pass is valid for one day only: one day number and hours startHour..endHour
    VisitorPass* issuePass(User* host, string visitorName, string plate, string contact,
                           int day, int startHour, int endHour) {
        if (!checkPermission(host, host != NULL && host->canHostVisitors(), "issue a visitor pass"))
            return NULL;
        plate = normalizePlate(plate);
        if (visitorName == "" || plate == "" || contact == "") {
            message = "Visitor name, plate and e-mail/phone are required.";
            return NULL;
        }
        if (startHour < 0 || endHour > 24 || endHour <= startHour) {
            message = "Invalid hours. A pass is valid inside one day (0-24, end after start).";
            return NULL;
        }
        if (day < db->day || (day == db->day && endHour <= db->hour)) {
            message = "The visit time is already over.";
            return NULL;
        }
        ParkingZone* zone = NULL;
        for (int i = 0; i < (int)db->zones.size(); i++)
            if (db->zones[i]->getType() == "Visitor") { zone = db->zones[i]; break; }
        if (zone == NULL) {
            message = "No visitor zone exists.";
            return NULL;
        }
        // how many passes overlap with the new one?
        int overlapping = 0;
        for (int i = 0; i < (int)db->passes.size(); i++) {
            VisitorPass* p = db->passes[i];
            if (!p->isCancelled() && p->getDay() == day &&
                p->getStartHour() < endHour && startHour < p->getEndHour())
                overlapping++;
        }
        if (overlapping >= zone->getCapacity()) {
            message = "The visitor zone is fully booked for that time.";
            return NULL;
        }

        string qr = "QR-" + to_string(db->nextId * 7919 % 100000) + plate;
        VisitorPass* pass = new VisitorPass(db->newId("VP"), host->getId(), visitorName, plate, contact,
                                            zone->getId(), day, startHour, endHour, qr);
        db->passes.push_back(pass);       // the gate reads the same database, so it is synchronised
        db->sendMessage(contact, "Your campus parking pass",
                        "Dear " + visitorName + ", pass " + pass->getId() + " is valid on day " + to_string(day) +
                        " from " + to_string(startHour) + ":00 to " + to_string(endHour) + ":00. Show code " + qr);
        message = "Pass " + pass->getId() + " issued. QR code: " + qr;
        return pass;
    }

    vector<VisitorPass*> listPasses(User* host) {
        vector<VisitorPass*> list;
        for (int i = 0; i < (int)db->passes.size(); i++)
            if (db->passes[i]->getHostId() == host->getId()) list.push_back(db->passes[i]);
        return list;
    }
};

// =====================================================================
//  FR-6  Electronic gate (works online and offline)
// =====================================================================
struct GateResult {
    string decision;     // "OPEN", "CLOSED" or "KEEP"
    string reason;
};

class GateController : public Controller {
private:
    ZoneController* zones;
    bool online;
    vector<Permit*> cache;     // copy of all permits, taken when the gate goes offline

    void clearCache() {
        for (int i = 0; i < (int)cache.size(); i++) delete cache[i];
        cache.clear();
    }

public:
    GateController(Database* d, ZoneController* z) : Controller(d) {
        zones = z;
        online = true;
    }
    virtual ~GateController() { clearCache(); }

    bool isOnline() { return online; }

    void setOnline(bool value) {
        online = value;
        clearCache();
        if (!online) {         // going offline: store a copy of the permits on the gate
            for (int i = 0; i < (int)db->permits.size(); i++) cache.push_back(db->permits[i]->clone());
            for (int i = 0; i < (int)db->passes.size(); i++) cache.push_back(db->passes[i]->clone());
        }
    }

    GateResult processEntry(string plate, string zoneId) {
        GateResult result;
        plate = normalizePlate(plate);
        if (plate == "") {
            result.decision = "KEEP";
            result.reason = "Plate could not be read. A security officer must check manually.";
            return result;
        }
        ParkingZone* zone = db->findZone(zoneId);
        if (zone == NULL) {
            result.decision = "CLOSED";
            result.reason = "Unknown zone.";
            return result;
        }

        // online: use the database, offline: use the copy stored on the gate
        vector<Permit*> list;
        if (online) {
            list = db->findCredentials(plate);
        } else {
            for (int i = 0; i < (int)cache.size(); i++)
                if (cache[i]->getPlate() == plate) list.push_back(cache[i]);
        }

        bool allowed = false;
        for (int i = 0; i < (int)list.size(); i++)      // polymorphism: Permit or VisitorPass
            if (list[i]->getZoneId() == zoneId && list[i]->isValid(db->day, db->hour))
                allowed = true;
        if (!allowed) {
            result.decision = "CLOSED";
            result.reason = "No valid permit or visitor pass for this zone at this time.";
            return result;
        }

        if (!zones->recordEntry(zoneId, plate)) {
            result.decision = "CLOSED";
            result.reason = "Zone " + zone->getName() + " is full.";
            for (int i = 0; i < (int)db->zones.size(); i++) {   // suggest another zone
                ParkingZone* other = db->zones[i];
                if (other->getType() == zone->getType() && other->getId() != zoneId && !other->isFull())
                    result.reason += " Try " + other->getName() + ".";
            }
            return result;
        }
        result.decision = "OPEN";
        result.reason = "Access granted.";
        return result;
    }

    GateResult processExit(string plate, string zoneId) {
        GateResult result;
        if (zones->recordExit(zoneId, normalizePlate(plate))) {
            result.decision = "OPEN";
            result.reason = "Exit recorded.";
        } else {
            result.decision = "CLOSED";
            result.reason = zones->message;
        }
        return result;
    }
};

// =====================================================================
//  FR-5  Violations and fines
// =====================================================================
struct InspectionResult {
    string outcome;          // "COMPLIANT", "VIOLATION" or "UNREGISTERED"
    Violation* violation;    // only set when outcome is VIOLATION
};

class ViolationController : public Controller {
private:
    InspectionResult check(User* officer, string plate, string zoneId, bool illegalParking) {
        InspectionResult result;
        result.outcome = "";
        result.violation = NULL;
        if (!checkPermission(officer, officer != NULL && officer->isOfficer(), "record a violation"))
            return result;
        plate = normalizePlate(plate);
        ParkingZone* zone = db->findZone(zoneId);
        if (plate == "" || zone == NULL) {
            message = "A plate and a valid zone are required.";
            return result;
        }

        vector<Permit*> list = db->findCredentials(plate);
        bool allowedHere = false;     // valid permit for THIS zone
        bool validElsewhere = false;  // valid permit, but for another zone
        bool onlyVisitorPasses = !list.empty();
        for (int i = 0; i < (int)list.size(); i++) {
            if (list[i]->isValid(db->day, db->hour)) {
                if (list[i]->getZoneId() == zoneId) allowedHere = true;
                else validElsewhere = true;
            }
            if (list[i]->getType() != "Visitor pass") onlyVisitorPasses = false;
        }
        if (allowedHere && !illegalParking) {
            result.outcome = "COMPLIANT";
            message = "Vehicle " + plate + " is allowed here. No violation.";
            return result;
        }

        // who pays? the vehicle owner, or the host of the visitor
        string responsible = "";
        Vehicle* v = db->findVehicle(plate);
        if (v != NULL) responsible = v->getOwnerId();
        else if (!list.empty()) responsible = list[0]->getResponsibleUserId();
        if (responsible == "") {
            db->alerts.push_back(plate);
            result.outcome = "UNREGISTERED";
            message = "Unregistered vehicle " + plate + ": alert sent to Parking Management.";
            return result;
        }

        string type;
        if (illegalParking) type = "Illegal parking";
        else if (validElsewhere) type = "Wrong zone";
        else if (onlyVisitorPasses) type = "Expired visitor pass";
        else type = "No valid permit";

        Violation* violation = new Violation(db->newId("VIO"), plate, zoneId, responsible, type,
                                             fineAmount(type), db->day);
        db->violations.push_back(violation);
        User* owner = db->findUser(responsible);
        owner->addFine(violation->getAmount());
        db->sendMessage(owner->getEmail(), "Parking violation: " + type,
                        "Vehicle " + plate + " in " + zone->getName() + ". Fine " + money(violation->getAmount()) +
                        " added to your account (" + violation->getId() + ").");
        result.outcome = "VIOLATION";
        result.violation = violation;
        message = "Violation " + violation->getId() + ": " + type + ", fine " + money(violation->getAmount());
        return result;
    }

public:
    ViolationController(Database* d) : Controller(d) {}

    InspectionResult inspect(User* officer, string plate, string zoneId) {
        return check(officer, plate, zoneId, false);
    }
    InspectionResult recordIllegalParking(User* officer, string plate, string zoneId) {
        return check(officer, plate, zoneId, true);
    }

    // appeal accepted: the administrator cancels an unpaid fine
    bool waive(User* admin, string violationId) {
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "waive a fine"))
            return false;
        Violation* v = db->findViolation(violationId);
        if (v == NULL || v->getStatus() != "Unpaid") {
            message = "Fine not found or not unpaid.";
            return false;
        }
        db->findUser(v->getOwnerId())->reduceFines(v->getAmount());
        v->setStatus("Waived");
        message = "Fine waived.";
        return true;
    }

    // admins and officers see all fines, other users see their own
    vector<Violation*> listViolations(User* user) {
        vector<Violation*> list;
        for (int i = 0; i < (int)db->violations.size(); i++)
            if (user->isAdmin() || user->isOfficer() || db->violations[i]->getOwnerId() == user->getId())
                list.push_back(db->violations[i]);
        return list;
    }
};

// =====================================================================
//  UC-07  Reports
// =====================================================================
class ReportController : public Controller {
public:
    ReportController(Database* d) : Controller(d) {}

    // type: "violations", "permits" or "history". Returns the lines (first line = column names).
    // zoneId "" means all zones. An empty result means: see message.
    vector<string> generate(User* admin, string type, int fromDay, int toDay, string zoneId) {
        vector<string> lines;
        if (!checkPermission(admin, admin != NULL && admin->isAdmin(), "generate reports"))
            return lines;

        if (type == "violations") {
            lines.push_back("id,plate,zone,type,fine,status,day");
            for (int i = 0; i < (int)db->violations.size(); i++) {
                Violation* v = db->violations[i];
                if (v->getDay() >= fromDay && v->getDay() <= toDay && (zoneId == "" || zoneId == v->getZoneId()))
                    lines.push_back(v->getId() + "," + v->getPlate() + "," + v->getZoneId() + "," + v->getType() + "," +
                                    money(v->getAmount()) + "," + v->getStatus() + "," + to_string(v->getDay()));
            }
        } else if (type == "permits") {
            lines.push_back("id,plate,zone,status,fee,expiry_day");
            for (int i = 0; i < (int)db->permits.size(); i++) {
                ParkingPermit* p = db->permits[i];
                if (p->getExpiryDay() >= fromDay && p->getExpiryDay() <= toDay && (zoneId == "" || zoneId == p->getZoneId()))
                    lines.push_back(p->getId() + "," + p->getPlate() + "," + p->getZoneId() + "," + p->getStatus() + "," +
                                    money(p->getFee()) + "," + to_string(p->getExpiryDay()));
            }
        } else if (type == "history") {
            lines.push_back("zone,event,plate,occupied_after,day,hour");
            for (int i = 0; i < (int)db->events.size(); i++) {
                OccupancyEvent e = db->events[i];
                if (e.day >= fromDay && e.day <= toDay && (zoneId == "" || zoneId == e.zoneId))
                    lines.push_back(e.zoneId + "," + e.kind + "," + e.plate + "," + to_string(e.occupiedAfter) + "," +
                                    to_string(e.day) + "," + to_string(e.hour));
            }
        } else {
            message = "Unknown report type. Use violations, permits or history.";
            lines.clear();
            return lines;
        }

        if (lines.size() == 1) {          // only the header line
            message = "No records match the selected filters.";
            lines.clear();
            return lines;
        }
        message = "Report created: " + to_string(lines.size() - 1) + " records.";
        return lines;
    }

    // save the report to a text file that Excel can open
    bool exportToFile(vector<string> lines, string fileName) {
        ofstream file(fileName.c_str());
        if (!file) {
            message = "Export failed: cannot write the file " + fileName;
            return false;
        }
        for (int i = 0; i < (int)lines.size(); i++)
            file << lines[i] << endl;
        file.close();
        message = "Report saved to " + fileName;
        return true;
    }
};

#endif
