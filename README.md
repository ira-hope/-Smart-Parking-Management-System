# Kigali Smart Parking Management System

An in-memory Smart Parking Management System implemented in C++ for the Kigali City parking modernization project. The solution demonstrates appropriate Data Structures and Algorithms (DSA) and Object-Oriented Programming (OOP) design.

## Requirements

- C++ compiler with C++11 support or later (g++, clang++, or MSVC)
- No external libraries or database required

## How to Compile

### Windows (MinGW / g++)

```bash
g++ -std=c++17 -o smart_parking smart_parking.cpp
```

### Windows (MSVC)

```bash
cl /EHsc /std:c++17 smart_parking.cpp
```

### Linux / macOS

```bash
g++ -std=c++17 -o smart_parking smart_parking.cpp
```

## How to Run

```bash
./smart_parking        # Linux / macOS
smart_parking.exe      # Windows
```

## Default Parking Rates

| Vehicle Type | Hourly Rate |
|--------------|-------------|
| Motorcycle   | 500 RWF     |
| Car          | 1,000 RWF   |
| Truck        | 2,000 RWF   |

**Billing rules:**
- Fees are calculated only when a vehicle exits.
- Partial hours are charged as full hours (e.g., 15 minutes = 1 hour, 1 hour 20 minutes = 2 hours).
- Price updates apply only to future exits; completed transactions keep the rate used at exit time.

## Menu Options

| Option | Description |
|--------|-------------|
| 1 | Add a new parking slot (Slot ID, vehicle type, zone) |
| 2 | View all configured parking slots |
| 3 | Register vehicle entry (allocates a matching available slot) |
| 4 | Process vehicle exit (releases slot, calculates fee, saves history) |
| 5 | Update hourly parking price for a vehicle type |
| 6 | View current active parking prices |
| 7 | Report: available slots |
| 8 | Report: currently parked vehicles |
| 9 | Report: completed parking transaction history |
| 10 | Report: daily revenue (optional date filter `YYYY-MM-DD`) |
| 11 | Load demo parking slots for quick testing |
| 0 | Exit the program |

## Vehicle Plate Format

Rwanda-style plates are required:

- **Format:** `R` + 2 letters (A–Z) + 3 digits + 1 letter (A–Z)
- **Example:** `RAA 120 H` (stored internally as `RAA120H`)
- Invalid plates such as `E` or `6` are rejected.

## Record File (`parking_records.txt`)

The system keeps a **persistent log** in `parking_records.txt` (same folder as the program):

| When | What is saved |
|------|----------------|
| First run | File is **created once** with a header |
| Vehicle entry (option 3) | An `ENTRY` line is **appended** |
| Vehicle exit (option 4) | An `EXIT` line is **appended** (full transaction: times, hours, rate, fee) |
| Next program start | All completed `EXIT` records are **reloaded** into memory for reports |

Example lines:

```
ENTRY|RAA 120 H|Car|C-01|Zone B|2026-06-10 14:30:00
EXIT|RAA 120 H|Car|C-01|Zone B|2026-06-10 14:30:00|2026-06-10 16:45:00|3|1000|3000
```

Reports (options 9 and 10) include transactions from the current session **and** any previously saved exits.

## Suggested Test Flow

1. Choose **11** to load demo slots (`M-01`, `M-02`, `C-01`, `C-02`, `T-01`).
2. Choose **2** to verify all slots are **Available**.
3. Choose **3** and register:
   - Plate `RAA 120 H`, type **Car** → should get slot `C-01` or `C-02`.
   - Plate `RAB 456 C`, type **Motorcycle**.
4. Choose **8** to see parked vehicles.
5. Choose **7** to see remaining available slots.
6. Try registering `RAB123A` again → system rejects duplicate parking.
7. Choose **5** to update Car rate (e.g., to `1500` RWF).
8. Choose **4** to exit `RAB123A` → fee uses the rate active at exit.
9. Choose **9** and **10** to view history and revenue.

## Data Structure Choices

| Structure | Purpose | Justification |
|-----------|---------|---------------|
| `unordered_map<string, ParkingSlot>` | Slot storage by Slot ID | O(1) average lookup, insert, and update by unique ID |
| `unordered_map<string, ParkedVehicle>` | Active vehicles by plate | O(1) duplicate-entry check and exit lookup |
| `vector<ParkingTransaction>` | Completed transaction history | O(1) append on exit; efficient sequential traversal for reports |
| `map<VehicleType, double>` | Current hourly rates | Ordered storage per vehicle type; easy updates at runtime |

## OOP Design

- **Encapsulation:** `ParkingSlot`, `ParkedVehicle`, and `ParkingTransaction` hide internal state behind getters and `toString()`.
- **Abstraction:** `IPricingStrategy` and `IReport` define system contracts without exposing implementation details.
- **Inheritance:** `HourlyPricingStrategy` and report classes (`AvailableSlotsReport`, etc.) extend base interfaces.
- **Polymorphism:** `SmartParkingSystem` uses `IPricingStrategy*` for pricing and `IReport` for report generation.

## File Structure

All system logic is contained in a single source file:

- `smart_parking.cpp` — complete implementation
- `README.md` — this usage guide
