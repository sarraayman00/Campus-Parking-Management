// View.h - the VIEW part of MVC: everything that prints to the screen or reads from the keyboard
#ifndef VIEW_H
#define VIEW_H

#include <cstdlib>
#include "Models.h"
#include "Controllers.h"
using namespace std;

class View {
public:
    // ---------- input ----------
    string ask(string label) {
        cout << label << ": ";
        string line;
        if (!getline(cin, line)) {        // keyboard closed (Ctrl+D)
            cout << endl << "Goodbye." << endl;
            exit(0);
        }
        return line;
    }

    int askNumber(string label) {
        return atoi(ask(label).c_str());
    }

    // ---------- simple output ----------
    void showMessage(string text) { cout << ">> " << text << endl; }

    void showTitle(string text) {
        cout << endl << "===== " << text << " =====" << endl;
    }

    void showTime(Database* db) {
        cout << "(current time: day " << db->day << ", hour " << db->hour << ":00)" << endl;
    }

    // ---------- lists ----------
    void showAvailability(Database* db) {
        showTitle("Parking availability");
        showTime(db);
        for (int i = 0; i < (int)db->zones.size(); i++) {
            ParkingZone* z = db->zones[i];
            cout << z->getId() << " | " << z->getName() << " | " << z->getType()
                 << " | free " << z->getFreeSpaces() << " of " << z->getCapacity()
                 << " | " << z->getStatus() << endl;
        }
    }

    void showZones(Database* db) {
        for (int i = 0; i < (int)db->zones.size(); i++)
            cout << "  " << db->zones[i]->getId() << " = " << db->zones[i]->getName()
                 << " (" << db->zones[i]->getType() << ")" << endl;
    }

    void showVehicles(vector<Vehicle*> list) {
        if (list.empty()) cout << "(no vehicles)" << endl;
        for (int i = 0; i < (int)list.size(); i++)
            cout << list[i]->getPlate() << " | " << list[i]->getMake() << " " << list[i]->getModel()
                 << " | " << list[i]->getStatus() << endl;
    }

    void showPermits(vector<ParkingPermit*> list) {
        if (list.empty()) cout << "(no permits)" << endl;
        for (int i = 0; i < (int)list.size(); i++) {
            ParkingPermit* p = list[i];
            cout << p->getId() << " | plate " << p->getPlate() << " | zone " << p->getZoneId()
                 << " | " << p->getStatus() << " | fee " << money(p->getFee());
            if (p->getExpiryDay() > 0) cout << " | expires day " << p->getExpiryDay();
            if (p->getHoldReason() != "") cout << " | " << p->getHoldReason();
            cout << endl;
        }
    }

    void showFines(vector<Violation*> list) {
        if (list.empty()) cout << "(no fines)" << endl;
        for (int i = 0; i < (int)list.size(); i++) {
            Violation* v = list[i];
            cout << v->getId() << " | plate " << v->getPlate() << " | " << v->getType()
                 << " | " << money(v->getAmount()) << " | " << v->getStatus() << endl;
        }
    }

    void showGateResult(GateResult r) {
        cout << "GATE: " << r.decision << " - " << r.reason << endl;
    }

    void showLines(vector<string> lines) {
        for (int i = 0; i < (int)lines.size(); i++) cout << lines[i] << endl;
    }

    void showOutbox(Database* db) {
        showTitle("Outbox (simulated e-mails and SMS)");
        if (db->outbox.empty()) cout << "(empty)" << endl;
        for (int i = 0; i < (int)db->outbox.size(); i++)
            cout << "To " << db->outbox[i].to << ": " << db->outbox[i].subject
                 << " - " << db->outbox[i].body << endl;
    }
};

#endif
