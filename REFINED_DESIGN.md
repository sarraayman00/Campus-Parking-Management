# Refined Design (Phase 3)

## Class diagram

The diagram below reflects the model, controller, view, and application classes implemented in the C++ source files.

```mermaid
classDiagram
  class User { <<abstract>> -id -name -email -password -fines +getRole() +getMaxVehicles() +getPermitDays() +getZoneType() +canHostVisitors() }
  User <|-- Student
  User <|-- Staff
  User <|-- Administrator
  User <|-- SecurityOfficer
  class Vehicle { -plate -ownerId -make -model -document -status }
  class Permit { <<abstract>> #id #plate #zoneId +isValid() +getResponsibleUserId() +getType() +clone() }
  Permit <|-- ParkingPermit
  Permit <|-- VisitorPass
  class ParkingPermit { -ownerId -status -holdReason -fee -issueDay -expiryDay +putOnHold() +approve() +activate() +renew() +checkExpired() }
  class VisitorPass { -hostId -visitorName -contact -qrCode -day -startHour -endHour -cancelled +cancel() }
  class ParkingZone { -id -name -type -capacity -occupied +enter() +leave() +setCapacity() +getStatus() }
  class Violation { -id -plate -zoneId -ownerId -type -status -amount -day +setStatus() }
  class Payment { +receiptNo +userId +method +purpose +relatedId +amount }
  class Message { +to +subject +body }
  class OccupancyEvent { +zoneId +plate +kind +occupiedAfter +day +hour }
  class Database { +users +vehicles +zones +permits +passes +violations +payments +outbox +events +alerts +auditLog +findUser() +findVehicle() +findZone() +findPermit() +findCredentials() +sendMessage() }
  User "1" --> "0..*" Vehicle : owns
  User "1" --> "0..*" ParkingPermit : owns
  User "1" --> "0..*" VisitorPass : hosts
  User "1" --> "0..*" Violation : responsible for
  ParkingZone "1" --> "0..*" Permit : assigned to
  ParkingZone "1" --> "0..*" Violation : location
  Database o-- User
  Database o-- Vehicle
  Database o-- ParkingZone
  Database o-- ParkingPermit
  Database o-- VisitorPass
  Database o-- Violation
  Database o-- Payment
  Database o-- Message
  Database o-- OccupancyEvent

  class Controller { #db +message +lastPayment +checkPermission() +charge() }
  Controller <|-- AuthController
  Controller <|-- VehicleController
  Controller <|-- PermitController
  Controller <|-- PaymentController
  Controller <|-- ZoneController
  Controller <|-- VisitorController
  Controller <|-- GateController
  Controller <|-- ViolationController
  Controller <|-- ReportController
  GateController --> ZoneController : records entry/exit
  Controller --> Database : accesses
  class GateResult { +decision +reason }
  class InspectionResult { +outcome +violation }
  GateController ..> GateResult : returns
  ViolationController ..> InspectionResult : returns

  class View
  class ParkingSystem
  ParkingSystem *-- Database
  ParkingSystem *-- AuthController
  ParkingSystem *-- VehicleController
  ParkingSystem *-- PermitController
  ParkingSystem *-- PaymentController
  ParkingSystem *-- ZoneController
  ParkingSystem *-- VisitorController
  ParkingSystem *-- GateController
  ParkingSystem *-- ViolationController
  ParkingSystem *-- ReportController
  View ..> Database : displays
  View ..> Controller : invokes through menus
```

## MVC

* **Model**: `Models.h` (classes and the `Database` with the vectors)
* **View**: `View.h` and the menus in `main.cpp`
* **Controller**: `Controllers.h` (business rules of every feature)

## SOLID (as far as it fits this course level)

* **Single responsibility**: each controller handles one feature; the View only prints and reads input; models only hold data and their own rules.
* **Open/closed**: a new user type is a new child class of `User`; a new credential type is a new child class of `Permit`; the gate and officer code does not change.
* **Liskov**: a `VisitorPass` and a `ParkingPermit` can be used anywhere a `Permit*` is expected.
* **Interface segregation**: `User` and `Permit` only declare what every child must answer; the rest has default answers.
* **Dependency inversion**: gate and officer logic depend on the abstract `Permit` class, not on its children.

## Requirement traceability

| Requirement | Code |
|---|---|
| FR-1 Vehicle registration | `VehicleController::registerVehicle` |
| FR-2 Permit and payments | `PermitController`, `PaymentController` |
| FR-3 Space tracking | `ZoneController`, `ParkingZone` |
| FR-4 Visitor passes | `VisitorController`, `VisitorPass` |
| FR-5 Violations and fines | `ViolationController` |
| FR-6 Gate integration | `GateController` |
| UC-07 Reports | `ReportController` |
| NFR-3 Role-based access, logged | `Controller::checkPermission`, `Database::auditLog` |
| NFR-5 Offline gate | `GateController::setOnline` (stored copy of permits) |
