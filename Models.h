// Models.h - the MODEL part of MVC: all the classes of the system
//
//   User (abstract)          -> Student, Staff, Administrator, SecurityOfficer
//   Permit (abstract)        -> ParkingPermit, VisitorPass
//   Vehicle, ParkingZone, Violation, Payment, Message, OccupancyEvent
//   Database                 -> keeps all objects in vectors (object structures)
#ifndef MODELS_H
#define MODELS_H

#include <vector>
#include "Helpers.h"
using namespace std;

// =====================================================================
//  USERS  (inheritance + virtual functions)
// =====================================================================
class User {
protected:
    string id, name, email, password;
    double fines;      // total unpaid fines

public:
    User(string userId, string userName, string userEmail, string userPassword) {
        id = userId;
        name = userName;
        email = userEmail;
        password = userPassword;
        fines = 0;
    }
    virtual ~User() {}

    string getId() { return id; }
    string getName() { return name; }
    string getEmail() { return email; }
    double getFines() { return fines; }
    bool checkPassword(string text) { return password == text; }
    void addFine(double amount) { 
        if (amount > 0) {
            fines += amount;
        }
    }
    void reduceFines(double amount) {
        if (amount <= 0) {
            return;
        }
        if (amount >= fines) {
            fines = 0;
        }
        else {
            fines -= amount;
        }
        if (fines < 0.005) fines = 0;
    }

    // every kind of user must answer these (abstract class)
    virtual string getRole() = 0;
    virtual int getMaxVehicles() = 0;     // how many vehicles may be registered
    virtual int getPermitDays() = 0;      // how long a permit lasts

    // default answers, changed by the child classes
    virtual string getZoneType() { return ""; }
    virtual bool canHostVisitors() { return false; }
    virtual bool isAdmin() { return false; }
    virtual bool isOfficer() { return false; }
};

class Student : public User {
public:
    Student(string i, string n, string e, string p) : User(i, n, e, p) {}
    virtual string getRole() { return "Student"; }
    virtual int getMaxVehicles() { return 2; }
    virtual int getPermitDays() { return 150; }      // one semester (assumed)
    virtual string getZoneType() { return "Student"; }
    virtual bool canHostVisitors() { return true; }
};

class Staff : public User {
public:
    Staff(string i, string n, string e, string p) : User(i, n, e, p) {}
    virtual string getRole() { return "Staff"; }
    virtual int getMaxVehicles() { return 3; }
    virtual int getPermitDays() { return 365; }      // 12 months
    virtual string getZoneType() { return "Staff"; }
    virtual bool canHostVisitors() { return true; }
};

class Administrator : public User {
public:
    Administrator(string i, string n, string e, string p) : User(i, n, e, p) {}
    virtual string getRole() { return "Administrator"; }
    virtual int getMaxVehicles() { return 0; }
    virtual int getPermitDays() { return 0; }
    virtual bool isAdmin() { return true; }
};

class SecurityOfficer : public User {
public:
    SecurityOfficer(string i, string n, string e, string p) : User(i, n, e, p) {}
    virtual string getRole() { return "SecurityOfficer"; }
    virtual int getMaxVehicles() { return 0; }
    virtual int getPermitDays() { return 0; }
    virtual bool isOfficer() { return true; }
};

// =====================================================================
//  VEHICLE
// =====================================================================
class Vehicle {
private:
    string plate, ownerId, make, model, document, status;

public:
    Vehicle(string p, string owner, string mk, string md, string doc) {
        plate = p;
        ownerId = owner;
        make = mk;
        model = md;
        document = doc;
        status = "Pending";
    }
    string getPlate() { return plate; }
    string getOwnerId() { return ownerId; }
    string getMake() { return make; }
    string getModel() { return model; }
    string getStatus() { return status; }
    void setStatus(string s) { status = s; }
};

// =====================================================================
//  PERMITS  (parking permit and visitor pass are both "Permit")
//  The gate and the officer only use the Permit pointer -> polymorphism
// =====================================================================
class Permit {
protected:
    string id, plate, zoneId;

public:
    Permit(string permitId, string permitPlate, string permitZone) {
        id = permitId;
        plate = permitPlate;
        zoneId = permitZone;
    }
    virtual ~Permit() {}

    string getId() { return id; }
    string getPlate() { return plate; }
    string getZoneId() { return zoneId; }

    virtual bool isValid(int day, int hour) = 0;     // valid at this moment?
    virtual string getResponsibleUserId() = 0;       // who pays the fine
    virtual string getType() = 0;
    virtual Permit* clone() = 0;                     // copy (used by offline gate)
};

class ParkingPermit : public Permit {
private:
    string ownerId, status, holdReason;
    double fee;
    int issueDay, expiryDay;

public:
    ParkingPermit(string permitId, string owner, string permitPlate, string permitZone, double permitFee)
        : Permit(permitId, permitPlate, permitZone) {
        ownerId = owner;
        fee = permitFee;
        status = "Pending";
        holdReason = "";
        issueDay = 0;
        expiryDay = 0;
    }

    string getOwnerId() { return ownerId; }
    string getStatus() { return status; }
    string getHoldReason() { return holdReason; }
    double getFee() { return fee; }
    int getIssueDay() { return issueDay; }
    int getExpiryDay() { return expiryDay; }

    // lifecycle of a permit: Pending -> (On hold) -> Approved -> Active -> Expired
    void putOnHold(string reason) { status = "On hold"; holdReason = reason; }
    void approve() { status = "Approved"; holdReason = ""; }
    void activate(int today, int days) {
        status = "Active";
        issueDay = today;
        expiryDay = today + days;
    }
    void renew(int today, int days) {
        int start = today;
        if (expiryDay > today)       // still running: add the time after the old expiry
            start = expiryDay;
        expiryDay = start + days;
        status = "Active";
    }
    void checkExpired(int today) {
        if (status == "Active" && today >= expiryDay)
            status = "Expired";
    }

    // a permit is valid all day, so the hour is not used
    virtual bool isValid(int day, int /*hour*/) {
        return status == "Active" && day >= issueDay && day < expiryDay;
    }
    virtual string getResponsibleUserId() { return ownerId; }
    virtual string getType() { return "Permit"; }
    virtual Permit* clone() { return new ParkingPermit(*this); }
};

class VisitorPass : public Permit {
private:
    string hostId, visitorName, contact, qrCode;
    int day, startHour, endHour;
    bool cancelled;

public:
    VisitorPass(string passId, string host, string name, string visitorPlate, string visitorContact,
                string zone, int passDay, int start, int end, string qr)
        : Permit(passId, visitorPlate, zone) {
        hostId = host;
        visitorName = name;
        contact = visitorContact;
        day = passDay;
        startHour = start;
        endHour = end;
        qrCode = qr;
        cancelled = false;
    }

    string getHostId() { return hostId; }
    string getVisitorName() { return visitorName; }
    string getQrCode() { return qrCode; }
    int getDay() { return day; }
    int getStartHour() { return startHour; }
    int getEndHour() { return endHour; }
    bool isCancelled() { return cancelled; }
    void cancel() { cancelled = true; }

    virtual bool isValid(int today, int hour) {
        return !cancelled && today == day && hour >= startHour && hour < endHour;
    }
    virtual string getResponsibleUserId() { return hostId; }
    virtual string getType() { return "Visitor pass"; }
    virtual Permit* clone() { return new VisitorPass(*this); }
};

// =====================================================================
//  PARKING ZONE
// =====================================================================
class ParkingZone {
private:
    string id, name, type;     // type: Student, Staff, Visitor or Reserved
    int capacity, occupied;

public:
    ParkingZone(string zoneId, string zoneName, string zoneType, int zoneCapacity) {
        id = zoneId;
        name = zoneName;
        type = zoneType;
        capacity = zoneCapacity;
        occupied = 0;
    }
    string getId() { return id; }
    string getName() { return name; }
    string getType() { return type; }
    int getCapacity() { return capacity; }
    int getOccupied() { return occupied; }
    int getFreeSpaces() { return capacity - occupied; }
    bool isFull() { return occupied >= capacity; }

    string getStatus() {
        if (type == "Reserved") return "Reserved";
        if (isFull()) return "Full";
        return "Available";
    }

    // the capacity can never be exceeded
    bool enter() {
        if (isFull()) return false;
        occupied++;
        return true;
    }
    bool leave() {
        if (occupied == 0) return false;
        occupied--;
        return true;
    }
    bool setCapacity(int newCapacity) {
        if (newCapacity < occupied || newCapacity < 0) return false;
        capacity = newCapacity;
        return true;
    }
};

// =====================================================================
//  SMALL RECORDS
// =====================================================================
class Violation {
private:
    string id, plate, zoneId, ownerId, type, status;
    double amount;
    int day;

public:
    Violation(string violationId, string p, string zone, string owner, string t, double a, int d) {
        id = violationId;
        plate = p;
        zoneId = zone;
        ownerId = owner;
        type = t;
        amount = a;
        day = d;
        status = "Unpaid";
    }
    string getId() { return id; }
    string getPlate() { return plate; }
    string getZoneId() { return zoneId; }
    string getOwnerId() { return ownerId; }
    string getType() { return type; }
    string getStatus() { return status; }
    double getAmount() { return amount; }
    int getDay() { return day; }
    void setStatus(string s) { status = s; }
};

struct Payment {          // also used as the receipt
    string receiptNo, userId, method, purpose, relatedId;
    double amount;
};

struct Message {          // a simulated e-mail / SMS
    string to, subject, body;
};

struct OccupancyEvent {   // one entry or exit (parking history)
    string zoneId, plate, kind;
    int occupiedAfter, day, hour;
};

// =====================================================================
//  DATABASE: data is kept in vectors (object structures)
// =====================================================================
class Database {
public:
    vector<User*> users;
    vector<Vehicle*> vehicles;
    vector<ParkingZone*> zones;
    vector<ParkingPermit*> permits;
    vector<VisitorPass*> passes;
    vector<Violation*> violations;
    vector<Payment*> payments;
    vector<Message> outbox;
    vector<OccupancyEvent> events;
    vector<string> alerts;        // plates that are not registered
    vector<string> auditLog;      // refused actions (access control)

    int day;                      // current day number (day 1 = first day)
    int hour;                     // current hour 0-23
    int nextId;

    Database() {
        day = 1;
        hour = 9;
        nextId = 1;
    }

    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    ~Database() {
        for (int i = 0; i < (int)users.size(); i++) delete users[i];
        for (int i = 0; i < (int)vehicles.size(); i++) delete vehicles[i];
        for (int i = 0; i < (int)zones.size(); i++) delete zones[i];
        for (int i = 0; i < (int)permits.size(); i++) delete permits[i];
        for (int i = 0; i < (int)passes.size(); i++) delete passes[i];
        for (int i = 0; i < (int)violations.size(); i++) delete violations[i];
        for (int i = 0; i < (int)payments.size(); i++) delete payments[i];
    }

    string newId(string prefix) {
        string result = prefix + "-" + to_string(nextId);
        nextId++;
        return result;
    }

    User* findUser(string id) {
        for (int i = 0; i < (int)users.size(); i++)
            if (users[i]->getId() == id) return users[i];
        return NULL;
    }
    Vehicle* findVehicle(string plate) {
        for (int i = 0; i < (int)vehicles.size(); i++)
            if (vehicles[i]->getPlate() == plate) return vehicles[i];
        return NULL;
    }
    ParkingZone* findZone(string id) {
        for (int i = 0; i < (int)zones.size(); i++)
            if (zones[i]->getId() == id) return zones[i];
        return NULL;
    }
    ParkingPermit* findPermit(string id) {
        for (int i = 0; i < (int)permits.size(); i++)
            if (permits[i]->getId() == id) return permits[i];
        return NULL;
    }
    Violation* findViolation(string id) {
        for (int i = 0; i < (int)violations.size(); i++)
            if (violations[i]->getId() == id) return violations[i];
        return NULL;
    }

    // all permits AND visitor passes of a plate (as Permit pointers)
    vector<Permit*> findCredentials(string plate) {
        vector<Permit*> list;
        for (int i = 0; i < (int)permits.size(); i++)
            if (permits[i]->getPlate() == plate) list.push_back(permits[i]);
        for (int i = 0; i < (int)passes.size(); i++)
            if (passes[i]->getPlate() == plate) list.push_back(passes[i]);
        return list;
    }

    void sendMessage(string to, string subject, string body) {
        Message m;
        m.to = to;
        m.subject = subject;
        m.body = body;
        outbox.push_back(m);
    }
};

#endif
