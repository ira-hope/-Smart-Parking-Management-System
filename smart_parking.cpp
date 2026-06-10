/**
 * Smart Parking Management System - Kigali City
 * Data Structures and Algorithms (DSA) Project
 *
 * Data Structure Choices:
 *   - unordered_map<string, ParkingSlot>  : O(1) slot lookup/update by unique Slot ID
 *   - unordered_map<string, ParkedVehicle>: O(1) active vehicle lookup by plate number
 *   - vector<ParkingTransaction>          : O(1) append for history; linear scan for reports
 *   - map<VehicleType, double>            : ordered rate storage per vehicle type
 */

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cctype>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

// ---------------------------------------------------------------------------
// Enumerations
// ---------------------------------------------------------------------------

enum class VehicleType { Motorcycle, Car, Truck };
enum class SlotStatus { Available, Occupied };

// ---------------------------------------------------------------------------
// Utility helpers
// ---------------------------------------------------------------------------

inline std::string vehicleTypeToString(VehicleType type) {
    switch (type) {
        case VehicleType::Motorcycle: return "Motorcycle";
        case VehicleType::Car:        return "Car";
        case VehicleType::Truck:      return "Truck";
    }
    return "Unknown";
}

inline std::string slotStatusToString(SlotStatus status) {
    return status == SlotStatus::Available ? "Available" : "Occupied";
}

inline VehicleType parseVehicleType(int choice) {
    switch (choice) {
        case 1: return VehicleType::Motorcycle;
        case 2: return VehicleType::Car;
        case 3: return VehicleType::Truck;
        default: throw std::invalid_argument("Invalid vehicle type. Choose 1-3.");
    }
}

inline std::string formatTimePoint(std::chrono::system_clock::time_point tp) {
    std::time_t t = std::chrono::system_clock::to_time_t(tp);
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &t);
#else
    local = *std::localtime(&t);
#endif
    std::ostringstream oss;
    oss << std::put_time(&local, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

inline int billedHours(std::chrono::system_clock::time_point entry,
                       std::chrono::system_clock::time_point exit) {
    auto duration = std::chrono::duration_cast<std::chrono::minutes>(exit - entry);
    if (duration.count() <= 0) {
        return 1;
    }
    return static_cast<int>(std::ceil(duration.count() / 60.0));
}

inline std::string normalizePlate(const std::string& plate) {
    std::string normalized;
    normalized.reserve(plate.size());
    for (char c : plate) {
        if (!std::isspace(static_cast<unsigned char>(c))) {
            normalized += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
    }
    return normalized;
}

// Rwanda plate format: RA + letter (A-Z) + 3 digits + letter (A-Z), e.g. RAA 120 H
inline bool isValidRwandanPlate(const std::string& plate) {
    if (plate.size() != 7) {
        return false;
    }
    if (plate[0] != 'R' || plate[1] != 'A') {
        return false;
    }
    if (!std::isalpha(static_cast<unsigned char>(plate[2]))) {
        return false;
    }
    for (int i = 3; i < 6; ++i) {
        if (!std::isdigit(static_cast<unsigned char>(plate[i]))) {
            return false;
        }
    }
    return std::isalpha(static_cast<unsigned char>(plate[6])) != 0;
}

inline std::string formatPlateDisplay(const std::string& normalizedPlate) {
    if (!isValidRwandanPlate(normalizedPlate)) {
        return normalizedPlate;
    }
    return normalizedPlate.substr(0, 3) + " " + normalizedPlate.substr(3, 3) + " "
           + normalizedPlate.substr(6, 1);
}

inline std::string validatePlateOrThrow(const std::string& plate) {
    const std::string normalized = normalizePlate(plate);
    if (normalized.empty()) {
        throw std::invalid_argument("Plate number cannot be empty.");
    }
    if (!isValidRwandanPlate(normalized)) {
        throw std::invalid_argument(
            "Invalid Rwanda plate format. Use RA + letter + 3 digits + letter "
            "(e.g. RAA 120 H). Letters must be A-Z.");
    }
    return normalized;
}

inline VehicleType vehicleTypeFromString(const std::string& name) {
    if (name == "Motorcycle") return VehicleType::Motorcycle;
    if (name == "Car")        return VehicleType::Car;
    if (name == "Truck")      return VehicleType::Truck;
    throw std::invalid_argument("Unknown vehicle type: " + name);
}

inline std::chrono::system_clock::time_point parseTimePoint(const std::string& value) {
    std::tm tm{};
    std::istringstream ss(value);
    ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
    if (ss.fail()) {
        throw std::runtime_error("Invalid timestamp in records file: " + value);
    }
    return std::chrono::system_clock::from_time_t(std::mktime(&tm));
}

const std::string PARKING_RECORDS_FILE = "parking_records.txt";

// ---------------------------------------------------------------------------
// Core domain classes (Encapsulation)
// ---------------------------------------------------------------------------

class ParkingSlot {
private:
    std::string slotId_;
    VehicleType supportedType_;
    std::string zone_;
    SlotStatus status_;

public:
    ParkingSlot() = default;

    ParkingSlot(const std::string& id, VehicleType type,
                const std::string& zone, SlotStatus status = SlotStatus::Available)
        : slotId_(id), supportedType_(type), zone_(zone), status_(status) {}

    const std::string& getSlotId() const { return slotId_; }
    VehicleType getSupportedType() const { return supportedType_; }
    const std::string& getZone() const { return zone_; }
    SlotStatus getStatus() const { return status_; }

    void setStatus(SlotStatus status) { status_ = status; }

    std::string toString() const {
        std::ostringstream oss;
        oss << "Slot ID: " << slotId_
            << " | Type: " << vehicleTypeToString(supportedType_)
            << " | Zone: " << zone_
            << " | Status: " << slotStatusToString(status_);
        return oss.str();
    }
};

class ParkedVehicle {
private:
    std::string plateNumber_;
    VehicleType type_;
    std::chrono::system_clock::time_point entryTime_;
    std::string slotId_;

public:
    ParkedVehicle() = default;

    ParkedVehicle(const std::string& plate, VehicleType type,
                  std::chrono::system_clock::time_point entry, const std::string& slotId)
        : plateNumber_(plate), type_(type), entryTime_(entry), slotId_(slotId) {}

    const std::string& getPlateNumber() const { return plateNumber_; }
    VehicleType getType() const { return type_; }
    std::chrono::system_clock::time_point getEntryTime() const { return entryTime_; }
    const std::string& getSlotId() const { return slotId_; }

    std::string toString() const {
        std::ostringstream oss;
        oss << "Plate: " << formatPlateDisplay(plateNumber_)
            << " | Type: " << vehicleTypeToString(type_)
            << " | Slot: " << slotId_
            << " | Entry: " << formatTimePoint(entryTime_);
        return oss.str();
    }
};

class ParkingTransaction {
private:
    std::string plateNumber_;
    VehicleType type_;
    std::string slotId_;
    std::string zone_;
    std::chrono::system_clock::time_point entryTime_;
    std::chrono::system_clock::time_point exitTime_;
    int hoursBilled_;
    double hourlyRateUsed_;
    double totalFee_;

public:
    ParkingTransaction() = default;

    ParkingTransaction(const std::string& plate, VehicleType type, const std::string& slotId,
                       const std::string& zone, std::chrono::system_clock::time_point entry,
                       std::chrono::system_clock::time_point exit, int hours, double rate,
                       double fee)
        : plateNumber_(plate), type_(type), slotId_(slotId), zone_(zone),
          entryTime_(entry), exitTime_(exit), hoursBilled_(hours),
          hourlyRateUsed_(rate), totalFee_(fee) {}

    const std::string& getPlateNumber() const { return plateNumber_; }
    VehicleType getType() const { return type_; }
    const std::string& getSlotId() const { return slotId_; }
    const std::string& getZone() const { return zone_; }
    std::chrono::system_clock::time_point getEntryTime() const { return entryTime_; }
    std::chrono::system_clock::time_point getExitTime() const { return exitTime_; }
    int getHoursBilled() const { return hoursBilled_; }
    double getHourlyRateUsed() const { return hourlyRateUsed_; }
    double getTotalFee() const { return totalFee_; }

    std::string toString() const {
        std::ostringstream oss;
        oss << "Plate: " << formatPlateDisplay(plateNumber_)
            << " | Type: " << vehicleTypeToString(type_)
            << " | Slot: " << slotId_
            << " | Zone: " << zone_
            << " | Entry: " << formatTimePoint(entryTime_)
            << " | Exit: " << formatTimePoint(exitTime_)
            << " | Hours Billed: " << hoursBilled_
            << " | Rate Used: " << hourlyRateUsed_ << " RWF/hr"
            << " | Total Fee: " << totalFee_ << " RWF";
        return oss.str();
    }
};

class ParkingRecordFile {
public:
    // Create parking_records.txt once; later calls only append new lines.
    static void ensureFileExists() {
        std::ifstream in(PARKING_RECORDS_FILE);
        if (in.good()) {
            return;
        }
        std::ofstream out(PARKING_RECORDS_FILE);
        if (!out) {
            throw std::runtime_error("Unable to create " + PARKING_RECORDS_FILE);
        }
        out << "# Kigali Smart Parking Records (persistent log)\n"
            << "# Created once; new ENTRY/EXIT lines are appended below.\n"
            << "# ENTRY: ENTRY|PLATE|TYPE|SLOT|ZONE|ENTRY_TIME\n"
            << "# EXIT : EXIT|PLATE|TYPE|SLOT|ZONE|ENTRY_TIME|EXIT_TIME|HOURS|RATE|FEE\n";
        out.flush();
    }

    static void appendEntry(const ParkedVehicle& vehicle, const std::string& zone) {
        ensureFileExists();
        std::ofstream out(PARKING_RECORDS_FILE, std::ios::app);
        if (!out) {
            throw std::runtime_error("Unable to write to " + PARKING_RECORDS_FILE);
        }
        out << "ENTRY|" << formatPlateDisplay(vehicle.getPlateNumber()) << '|'
            << vehicleTypeToString(vehicle.getType()) << '|'
            << vehicle.getSlotId() << '|' << zone << '|'
            << formatTimePoint(vehicle.getEntryTime()) << '\n';
        out.flush();
    }

    static void appendExit(const ParkingTransaction& tx) {
        ensureFileExists();
        std::ofstream out(PARKING_RECORDS_FILE, std::ios::app);
        if (!out) {
            throw std::runtime_error("Unable to write to " + PARKING_RECORDS_FILE);
        }
        out << "EXIT|" << formatPlateDisplay(tx.getPlateNumber()) << '|'
            << vehicleTypeToString(tx.getType()) << '|'
            << tx.getSlotId() << '|' << tx.getZone() << '|'
            << formatTimePoint(tx.getEntryTime()) << '|'
            << formatTimePoint(tx.getExitTime()) << '|'
            << tx.getHoursBilled() << '|'
            << tx.getHourlyRateUsed() << '|'
            << tx.getTotalFee() << '\n';
        out.flush();
    }

    static std::vector<ParkingTransaction> loadCompletedTransactions() {
        std::vector<ParkingTransaction> history;
        std::ifstream in(PARKING_RECORDS_FILE);
        if (!in) {
            return history;
        }

        std::string line;
        while (std::getline(in, line)) {
            if (line.empty() || line[0] == '#') {
                continue;
            }
            if (line.rfind("EXIT|", 0) != 0) {
                continue;
            }

            std::vector<std::string> parts;
            std::stringstream ss(line);
            std::string part;
            while (std::getline(ss, part, '|')) {
                parts.push_back(part);
            }
            if (parts.size() != 10) {
                continue;
            }

            history.emplace_back(
                normalizePlate(parts[1]),
                vehicleTypeFromString(parts[2]),
                parts[3],
                parts[4],
                parseTimePoint(parts[5]),
                parseTimePoint(parts[6]),
                std::stoi(parts[7]),
                std::stod(parts[8]),
                std::stod(parts[9]));
        }
        return history;
    }
};

// ---------------------------------------------------------------------------
// Abstraction & Polymorphism: pricing and reporting interfaces
// ---------------------------------------------------------------------------

class IPricingStrategy {
public:
    virtual ~IPricingStrategy() = default;
    virtual double getRate(VehicleType type) const = 0;
    virtual void setRate(VehicleType type, double rate) = 0;
};

class HourlyPricingStrategy : public IPricingStrategy {
private:
    std::map<VehicleType, double> rates_;

public:
    HourlyPricingStrategy() {
        rates_[VehicleType::Motorcycle] = 500.0;
        rates_[VehicleType::Car]        = 1000.0;
        rates_[VehicleType::Truck]      = 2000.0;
    }

    double getRate(VehicleType type) const override {
        auto it = rates_.find(type);
        if (it == rates_.end()) {
            throw std::runtime_error("No rate configured for vehicle type.");
        }
        return it->second;
    }

    void setRate(VehicleType type, double rate) override {
        if (rate <= 0) {
            throw std::invalid_argument("Rate must be positive.");
        }
        rates_[type] = rate;
    }

    void displayRates() const {
        std::cout << "\n--- Current Active Parking Rates ---\n";
        for (const auto& pair : rates_) {
            std::cout << vehicleTypeToString(pair.first) << ": "
                      << pair.second << " RWF per hour\n";
        }
    }
};

class IReport {
public:
    virtual ~IReport() = default;
    virtual void generate() const = 0;
};

class AvailableSlotsReport : public IReport {
private:
    const std::unordered_map<std::string, ParkingSlot>& slots_;

public:
    explicit AvailableSlotsReport(const std::unordered_map<std::string, ParkingSlot>& slots)
        : slots_(slots) {}

    void generate() const override {
        std::cout << "\n=== Available Parking Slots ===\n";
        int count = 0;
        for (const auto& pair : slots_) {
            if (pair.second.getStatus() == SlotStatus::Available) {
                std::cout << pair.second.toString() << '\n';
                ++count;
            }
        }
        if (count == 0) {
            std::cout << "No available slots at the moment.\n";
        } else {
            std::cout << "Total available: " << count << '\n';
        }
    }
};

class ParkedVehiclesReport : public IReport {
private:
    const std::unordered_map<std::string, ParkedVehicle>& activeVehicles_;

public:
    explicit ParkedVehiclesReport(
        const std::unordered_map<std::string, ParkedVehicle>& activeVehicles)
        : activeVehicles_(activeVehicles) {}

    void generate() const override {
        std::cout << "\n=== Currently Parked Vehicles ===\n";
        if (activeVehicles_.empty()) {
            std::cout << "No vehicles currently parked.\n";
            return;
        }
        for (const auto& pair : activeVehicles_) {
            std::cout << pair.second.toString() << '\n';
        }
        std::cout << "Total parked: " << activeVehicles_.size() << '\n';
    }
};

class VehicleHistoryReport : public IReport {
private:
    const std::vector<ParkingTransaction>& history_;

public:
    explicit VehicleHistoryReport(const std::vector<ParkingTransaction>& history)
        : history_(history) {}

    void generate() const override {
        std::cout << "\n=== Parking Transaction History ===\n";
        if (history_.empty()) {
            std::cout << "No completed transactions yet.\n";
            return;
        }
        for (const auto& tx : history_) {
            std::cout << tx.toString() << '\n';
        }
        std::cout << "Total transactions: " << history_.size() << '\n';
    }
};

class DailyRevenueReport : public IReport {
private:
    const std::vector<ParkingTransaction>& history_;

public:
    explicit DailyRevenueReport(const std::vector<ParkingTransaction>& history)
        : history_(history) {}

    void generate() const override {
        std::cout << "\n=== Daily Revenue Report ===\n";
        std::string dateFilter;
        std::cout << "Enter date to filter (YYYY-MM-DD) or press Enter for all: ";
        std::getline(std::cin, dateFilter);

        double total = 0.0;
        int count = 0;

        for (const auto& tx : history_) {
            std::string exitDate = formatTimePoint(tx.getExitTime()).substr(0, 10);
            if (dateFilter.empty() || exitDate == dateFilter) {
                total += tx.getTotalFee();
                ++count;
            }
        }

        if (dateFilter.empty()) {
            std::cout << "All-time revenue from " << count << " transaction(s): "
                      << total << " RWF\n";
        } else {
            std::cout << "Revenue on " << dateFilter << " from " << count
                      << " transaction(s): " << total << " RWF\n";
        }
    }
};

// ---------------------------------------------------------------------------
// Main system controller
// ---------------------------------------------------------------------------

class SmartParkingSystem {
private:
    std::unordered_map<std::string, ParkingSlot> slots_;
    std::unordered_map<std::string, ParkedVehicle> activeVehicles_;
    std::vector<ParkingTransaction> transactionHistory_;
    std::unique_ptr<IPricingStrategy> pricing_;

    std::string findAvailableSlot(VehicleType type) const {
        for (const auto& pair : slots_) {
            const ParkingSlot& slot = pair.second;
            if (slot.getStatus() == SlotStatus::Available &&
                slot.getSupportedType() == type) {
                return slot.getSlotId();
            }
        }
        return "";
    }

    int countSlotsForType(VehicleType type) const {
        int count = 0;
        for (const auto& pair : slots_) {
            if (pair.second.getSupportedType() == type) {
                ++count;
            }
        }
        return count;
    }

    int countAvailableSlotsForType(VehicleType type) const {
        int count = 0;
        for (const auto& pair : slots_) {
            const ParkingSlot& slot = pair.second;
            if (slot.getSupportedType() == type &&
                slot.getStatus() == SlotStatus::Available) {
                ++count;
            }
        }
        return count;
    }

    void throwNoSlotAvailableError(VehicleType type) const {
        std::ostringstream msg;
        const std::string typeName = vehicleTypeToString(type);

        if (slots_.empty()) {
            msg << "No parking slots configured yet.\n"
                << "  -> Use option 1 to add slots manually, or\n"
                << "  -> Use option 11 to load demo slots, then try again.";
            throw std::runtime_error(msg.str());
        }

        const int totalForType = countSlotsForType(type);
        if (totalForType == 0) {
            msg << "No " << typeName
                << " slots exist in the system.\n"
                << "  -> Use option 1 to add a " << typeName
                << " slot (e.g. C-01, Zone B), or option 11 for demo data.";
            throw std::runtime_error(msg.str());
        }

        msg << "All " << typeName << " slots are currently occupied ("
            << totalForType << " slot(s) full).\n"
            << "  -> Process a vehicle exit (option 4), or add more slots (option 1).";
        throw std::runtime_error(msg.str());
    }

public:
    SmartParkingSystem() : pricing_(std::make_unique<HourlyPricingStrategy>()) {
        ParkingRecordFile::ensureFileExists();
        transactionHistory_ = ParkingRecordFile::loadCompletedTransactions();
    }

    int getLoadedTransactionCount() const {
        return static_cast<int>(transactionHistory_.size());
    }

    void addParkingSlot(const std::string& slotId, VehicleType type, const std::string& zone) {
        if (slotId.empty()) {
            throw std::invalid_argument("Slot ID cannot be empty.");
        }
        if (zone.empty()) {
            throw std::invalid_argument("Zone cannot be empty.");
        }
        if (slots_.count(slotId)) {
            throw std::invalid_argument("Slot ID already exists: " + slotId);
        }
        slots_.emplace(slotId, ParkingSlot(slotId, type, zone, SlotStatus::Available));
        std::cout << "Parking slot configured successfully.\n";
    }

    void displayAllSlots() const {
        std::cout << "\n=== All Parking Slots ===\n";
        if (slots_.empty()) {
            std::cout << "No parking slots configured yet.\n";
            return;
        }
        for (const auto& pair : slots_) {
            std::cout << pair.second.toString() << '\n';
        }
        std::cout << "Total slots: " << slots_.size() << '\n';
    }

    void registerVehicleEntry(const std::string& plate, VehicleType type) {
        const std::string normalized = validatePlateOrThrow(plate);
        if (activeVehicles_.count(normalized)) {
            throw std::runtime_error(
                "Vehicle " + formatPlateDisplay(normalized) +
                " is already parked. Cannot register twice.");
        }

        std::string slotId = findAvailableSlot(type);
        if (slotId.empty()) {
            throwNoSlotAvailableError(type);
        }

        auto slotIt = slots_.find(slotId);
        slotIt->second.setStatus(SlotStatus::Occupied);

        auto entryTime = std::chrono::system_clock::now();
        const ParkedVehicle parked(normalized, type, entryTime, slotId);
        activeVehicles_.emplace(normalized, parked);

        const std::string zone = slotIt->second.getZone();
        ParkingRecordFile::appendEntry(parked, zone);

        const std::string displayPlate = formatPlateDisplay(normalized);
        const std::string entryTimeStr = formatTimePoint(entryTime);

        std::cout << "\nVehicle registered successfully!\n"
                  << "Plate: " << displayPlate << '\n'
                  << "Allocated Slot: " << slotId << " (Zone: " << zone << ")\n"
                  << "Entry Time: " << entryTimeStr << '\n'
                  << "Record saved to " << PARKING_RECORDS_FILE << '\n';
    }

    void processVehicleExit(const std::string& plate) {
        const std::string normalized = validatePlateOrThrow(plate);

        auto vehicleIt = activeVehicles_.find(normalized);
        if (vehicleIt == activeVehicles_.end()) {
            throw std::runtime_error(
                "Vehicle " + formatPlateDisplay(normalized) + " is not currently parked.");
        }

        ParkedVehicle vehicle = vehicleIt->second;
        auto exitTime = std::chrono::system_clock::now();

        int hours = billedHours(vehicle.getEntryTime(), exitTime);
        double rate = pricing_->getRate(vehicle.getType());
        double fee = hours * rate;

        auto slotIt = slots_.find(vehicle.getSlotId());
        if (slotIt == slots_.end()) {
            throw std::runtime_error("Allocated slot not found: " + vehicle.getSlotId());
        }

        std::string zone = slotIt->second.getZone();
        slotIt->second.setStatus(SlotStatus::Available);

        ParkingTransaction tx(normalized, vehicle.getType(), vehicle.getSlotId(), zone,
                              vehicle.getEntryTime(), exitTime, hours, rate, fee);
        transactionHistory_.push_back(tx);
        ParkingRecordFile::appendExit(tx);

        activeVehicles_.erase(vehicleIt);

        const std::string displayPlate = formatPlateDisplay(normalized);
        const std::string entryTimeStr = formatTimePoint(vehicle.getEntryTime());
        const std::string exitTimeStr = formatTimePoint(exitTime);

        std::cout << "\n=== Vehicle Exit Processed ===\n"
                  << "Plate: " << displayPlate << '\n'
                  << "Entry: " << entryTimeStr << '\n'
                  << "Exit:  " << exitTimeStr << '\n'
                  << "Duration Billed: " << hours << " hour(s)\n"
                  << "Rate Applied: " << rate << " RWF/hr\n"
                  << "Total Parking Fee: " << fee << " RWF\n"
                  << "Slot " << vehicle.getSlotId() << " is now available.\n"
                  << "Transaction saved to " << PARKING_RECORDS_FILE << '\n';
    }

    void updateParkingPrice(VehicleType type, double newRate) {
        pricing_->setRate(type, newRate);
        std::cout << "Price updated for " << vehicleTypeToString(type)
                  << " to " << newRate << " RWF per hour.\n"
                  << "Note: Completed transactions retain their original rates.\n";
    }

    void displayCurrentPrices() const {
        auto* hourly = dynamic_cast<HourlyPricingStrategy*>(pricing_.get());
        if (hourly) {
            hourly->displayRates();
        }
    }

    void generateReport(const IReport& report) const {
        report.generate();
    }

    const std::unordered_map<std::string, ParkingSlot>& getSlots() const { return slots_; }
    const std::unordered_map<std::string, ParkedVehicle>& getActiveVehicles() const {
        return activeVehicles_;
    }
    const std::vector<ParkingTransaction>& getHistory() const { return transactionHistory_; }

    void seedDemoData() {
        if (!slots_.empty()) return;

        addParkingSlot("M-01", VehicleType::Motorcycle, "Zone A");
        addParkingSlot("M-02", VehicleType::Motorcycle, "Zone A");
        addParkingSlot("C-01", VehicleType::Car, "Zone B");
        addParkingSlot("C-02", VehicleType::Car, "Zone B");
        addParkingSlot("T-01", VehicleType::Truck, "Zone C");

        std::cout << "\n[DEMO] Sample parking slots loaded for testing.\n";
    }
};

// ---------------------------------------------------------------------------
// Console UI helpers
// ---------------------------------------------------------------------------

void clearInputBuffer() {
    std::cin.clear();
    std::cin.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
}

std::string readLine(const std::string& prompt) {
    std::string value;
    std::cout << prompt;
    std::getline(std::cin, value);
    return value;
}

int readInt(const std::string& prompt, int minVal, int maxVal) {
    int value;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value && value >= minVal && value <= maxVal) {
            clearInputBuffer();
            return value;
        }
        std::cout << "Invalid input. Enter a number between " << minVal
                  << " and " << maxVal << ".\n";
        clearInputBuffer();
    }
}

double readPositiveDouble(const std::string& prompt) {
    double value;
    while (true) {
        std::cout << prompt;
        if (std::cin >> value && value > 0) {
            clearInputBuffer();
            return value;
        }
        std::cout << "Invalid input. Enter a positive number.\n";
        clearInputBuffer();
    }
}

std::string readValidatedPlate(const std::string& prompt) {
    while (true) {
        const std::string plate = readLine(prompt);
        if (plate.empty() && (std::cin.eof() || std::cin.fail())) {
            throw std::runtime_error("Plate entry cancelled.");
        }
        try {
            return validatePlateOrThrow(plate);
        } catch (const std::invalid_argument& ex) {
            std::cout << "[Error] " << ex.what() << '\n';
            std::cout << "Please enter a valid Rwanda plate (e.g. RAA 120 H).\n";
        }
    }
}

void printMainMenu() {
    std::cout << "\n========================================\n"
              << "   KIGALI SMART PARKING MANAGEMENT\n"
              << "========================================\n"
              << " 1. Configure Parking Slot (Add)\n"
              << " 2. View All Parking Slots\n"
              << " 3. Register Vehicle Entry\n"
              << " 4. Process Vehicle Exit\n"
              << " 5. Update Parking Price\n"
              << " 6. View Current Parking Prices\n"
              << " 7. Report: Available Slots\n"
              << " 8. Report: Parked Vehicles\n"
              << " 9. Report: Vehicle History\n"
              << "10. Report: Daily Revenue\n"
              << "11. Load Demo Data (for testing)\n"
              << " 0. Exit\n"
              << "========================================\n";
}

// ---------------------------------------------------------------------------
// Main
// ---------------------------------------------------------------------------

int main() {
    SmartParkingSystem system;

    std::cout << "Welcome to Kigali Smart Parking Management System\n"
              << "In-memory DSA implementation (C++)\n\n"
              << "Plate format: RA + letter + 3 digits + letter (e.g. RAA 120 H)\n"
              << "Records file: " << PARKING_RECORDS_FILE << '\n';
    if (system.getLoadedTransactionCount() > 0) {
        std::cout << "Loaded " << system.getLoadedTransactionCount()
                  << " completed transaction(s) from " << PARKING_RECORDS_FILE << ".\n";
    }
    std::cout << "\nTIP: Before registering vehicles, configure slots first:\n"
              << "  - Option 1 : Add your own parking slots\n"
              << "  - Option 11: Load ready-made demo slots for testing\n";

    bool running = true;
    while (running) {
        try {
            printMainMenu();
            int choice = readInt("Select an option: ", 0, 11);

            switch (choice) {
                case 1: {
                    std::string slotId = readLine("Enter Slot ID: ");
                    int typeChoice = readInt(
                        "Vehicle type (1=Motorcycle, 2=Car, 3=Truck): ", 1, 3);
                    std::string zone = readLine("Enter Zone: ");
                    system.addParkingSlot(slotId, parseVehicleType(typeChoice), zone);
                    break;
                }
                case 2:
                    system.displayAllSlots();
                    break;
                case 3: {
                    const std::string plate = readValidatedPlate(
                        "Enter vehicle plate number (e.g. RAA 120 H): ");
                    int typeChoice = readInt(
                        "Vehicle type (1=Motorcycle, 2=Car, 3=Truck): ", 1, 3);
                    system.registerVehicleEntry(plate, parseVehicleType(typeChoice));
                    break;
                }
                case 4: {
                    const std::string plate = readValidatedPlate(
                        "Enter vehicle plate number to exit (e.g. RAA 120 H): ");
                    system.processVehicleExit(plate);
                    break;
                }
                case 5: {
                    int typeChoice = readInt(
                        "Vehicle type to update (1=Motorcycle, 2=Car, 3=Truck): ", 1, 3);
                    double newRate = readPositiveDouble("Enter new hourly rate (RWF): ");
                    system.updateParkingPrice(parseVehicleType(typeChoice), newRate);
                    break;
                }
                case 6:
                    system.displayCurrentPrices();
                    break;
                case 7:
                    system.generateReport(AvailableSlotsReport(system.getSlots()));
                    break;
                case 8:
                    system.generateReport(ParkedVehiclesReport(system.getActiveVehicles()));
                    break;
                case 9:
                    system.generateReport(VehicleHistoryReport(system.getHistory()));
                    break;
                case 10:
                    system.generateReport(DailyRevenueReport(system.getHistory()));
                    break;
                case 11:
                    system.seedDemoData();
                    break;
                case 0:
                    running = false;
                    std::cout << "Thank you. System shutting down.\n";
                    break;
                default:
                    std::cout << "Invalid option.\n";
            }
        } catch (const std::exception& ex) {
            std::cout << "[Error] " << ex.what() << '\n';
        }
    }

    return 0;
}
