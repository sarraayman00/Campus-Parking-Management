// ParkingSystem.h - creates the database and all controllers (used by main.cpp and tests.cpp)
#ifndef PARKINGSYSTEM_H
#define PARKINGSYSTEM_H

#include "Controllers.h"
using namespace std;

class ParkingSystem {
public:
    Database db;                  // declared first, so it exists before the controllers
    AuthController auth;
    VehicleController vehicles;
    PermitController permits;
    PaymentController payments;
    ZoneController zones;
    VisitorController visitors;
    GateController gate;
    ViolationController violations;
    ReportController reports;

    ParkingSystem()
        : auth(&db), vehicles(&db), permits(&db), payments(&db), zones(&db),
          visitors(&db), gate(&db, &zones), violations(&db), reports(&db) {}

    // 4 demo users (password secret123) and 4 zones
    void seedDemoData() {
        auth.createUser("Student", "S1001", "Sara Student", "sara@uni.edu", "secret123");
        auth.createUser("Staff", "T2001", "Tarek Staff", "tarek@uni.edu", "secret123");
        auth.createUser("Administrator", "A3001", "Amal Admin", "amal@uni.edu", "secret123");
        auth.createUser("SecurityOfficer", "O4001", "Omar Officer", "omar@uni.edu", "secret123");

        User* admin = db.findUser("A3001");
        zones.createZone(admin, "Student Lot", "Student", 3);
        zones.createZone(admin, "Staff Lot", "Staff", 2);
        zones.createZone(admin, "Visitor Lot", "Visitor", 2);
        zones.createZone(admin, "Reserved Lot", "Reserved", 1);
    }

    // id of the first zone of a type (handy for tests)
    string zoneIdOfType(string type) {
        for (int i = 0; i < (int)db.zones.size(); i++)
            if (db.zones[i]->getType() == type) return db.zones[i]->getId();
        return "";
    }
};

#endif
