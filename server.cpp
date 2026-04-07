#define CROW_USE_BOOST
#include "crow.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

struct VehicleRecord {
    std::string ownerName;
    std::string vehicleNumber;
    std::string vehicleType;  // CAR or BIKE
    int slotNumber;
    std::string timestamp;
    std::string status;  // ACTIVE or REMOVED
};

std::string readFileContent(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        return "";
    }

    std::ostringstream content;
    content << file.rdbuf();
    return content.str();
}

void initializeFreshDataFile(const std::string& filePath) {
    // Always start with a fresh data file so old formats/slot history do not leak into runtime state.
    std::ofstream out(filePath, std::ios::trunc);
    out.close();
}

class SmartParkingSystem {
public:
    static constexpr int kCarSlots = 30;
    static constexpr int kBikeSlots = 30;

    explicit SmartParkingSystem(const std::string& dataFile)
        : totalCarSlots(kCarSlots),
          totalBikeSlots(kBikeSlots),
          dataFilePath(dataFile),
          carSlots(kCarSlots + 1, ""),
          bikeSlots(kBikeSlots + 1, "") {
        loadFromFile();
    }

    std::string park(const std::string& inputOwner, const std::string& inputVehicle, const std::string& inputType) {
        std::string owner = normalizeOwner(inputOwner);
        std::string vehicle = normalizeVehicle(inputVehicle);
        std::string type = normalizeType(inputType);
        if (owner.empty() || vehicle.empty() || type.empty()) {
            return "Owner name, vehicle number, and vehicle type are required.";
        }

        int existingSlot = findActiveVehicleSlot(vehicle, type);
        if (existingSlot != -1) {
            return "Vehicle " + vehicle + " is already parked at " + type + " slot " + std::to_string(existingSlot) + ".";
        }

        int nearestSlot = nearestEmptySlot(type);
        if (nearestSlot == -1) {
            return type + " parking full. No available slots.";
        }

        occupySlot(type, nearestSlot, vehicle);
        VehicleRecord record{owner, vehicle, type, nearestSlot, currentTimestamp(), "ACTIVE"};
        history.push_back(record);
        persistAll();

        return "Parked " + type + " " + vehicle + " (" + owner + ") at slot " + std::to_string(nearestSlot) + ".";
    }

    std::string removeVehicle(const std::string& inputVehicle) {
        std::string vehicle = normalizeVehicle(inputVehicle);
        if (vehicle.empty()) {
            return "Invalid vehicle number.";
        }

        int activeIndex = findLatestActiveRecordIndex(vehicle);
        if (activeIndex == -1) {
            return "Vehicle " + vehicle + " is not currently parked.";
        }

        int slot = history[activeIndex].slotNumber;
        std::string type = history[activeIndex].vehicleType;
        history[activeIndex].status = "REMOVED";
        clearSlot(type, slot);
        persistAll();

        return "Removed vehicle " + vehicle + " from " + type + " slot " + std::to_string(slot) + ".";
    }

    std::string status() const {
        std::ostringstream out;
        out << "Car Parking (" << totalCarSlots << " slots)\n";
        out << "-----------------------------\n";
        for (int i = 1; i <= totalCarSlots; ++i) {
            out << "Car Slot " << i << ": ";
            if (carSlots[i].empty()) {
                out << "EMPTY";
            } else {
                out << "OCCUPIED (" << carSlots[i] << "|" << ownerForVehicle(carSlots[i]) << ")";
            }
            out << "\n";
        }
        out << "Bike Parking (" << totalBikeSlots << " slots)\n";
        out << "------------------------------\n";
        for (int i = 1; i <= totalBikeSlots; ++i) {
            out << "Bike Slot " << i << ": ";
            if (bikeSlots[i].empty()) {
                out << "EMPTY";
            } else {
                out << "OCCUPIED (" << bikeSlots[i] << "|" << ownerForVehicle(bikeSlots[i]) << ")";
            }
            out << "\n";
        }
        return out.str();
    }

    std::string findVehicle(const std::string& inputVehicle) const {
        std::string vehicle = normalizeVehicle(inputVehicle);
        if (vehicle.empty()) {
            return "Invalid vehicle number.";
        }

        int recordIndex = findLatestActiveRecordIndex(vehicle);
        int slot = -1;
        std::string type = "UNKNOWN";
        if (recordIndex != -1) {
            slot = history[recordIndex].slotNumber;
            type = history[recordIndex].vehicleType;
        }
        if (slot == -1) {
            return "Vehicle " + vehicle + " not found in active parking.";
        }

        return "Vehicle " + vehicle + " (" + ownerForVehicle(vehicle) + ") is parked at " + type + " slot " + std::to_string(slot) + ".";
    }

    std::string reportVehicle(const std::string& inputVehicle) const {
        std::string vehicle = normalizeVehicle(inputVehicle);
        if (vehicle.empty()) {
            return "Invalid vehicle number.";
        }

        int latestIndex = findLatestRecordIndex(vehicle);
        if (latestIndex == -1) {
            return "No history found for vehicle " + vehicle + ".";
        }

        const VehicleRecord& r = history[latestIndex];
        std::ostringstream out;
        out << "Vehicle Traceability Report\n";
        out << "---------------------------\n";
        out << "Owner Name: " << r.ownerName << "\n";
        out << "Vehicle Number: " << r.vehicleNumber << "\n";
        out << "Vehicle Type: " << r.vehicleType << "\n";
        out << "Slot Number: " << r.slotNumber << "\n";
        out << "Entry Time: " << r.timestamp << "\n";
        out << "Status: " << r.status << "\n";
        return out.str();
    }

private:
    int totalCarSlots;
    int totalBikeSlots;
    std::string dataFilePath;
    std::vector<std::string> carSlots;   // 1-based index
    std::vector<std::string> bikeSlots;  // 1-based index
    std::vector<VehicleRecord> history;

    static std::string normalizeVehicle(const std::string& raw) {
        std::string result;
        result.reserve(raw.size());
        for (char c : raw) {
            if (!std::isspace(static_cast<unsigned char>(c))) {
                result.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            }
        }
        return result;
    }

    static std::string normalizeOwner(const std::string& raw) {
        std::string cleaned;
        cleaned.reserve(raw.size());
        bool lastWasSpace = false;
        for (char c : raw) {
            if (c == ',') {
                c = ' ';
            }
            if (std::isspace(static_cast<unsigned char>(c))) {
                if (!cleaned.empty() && !lastWasSpace) {
                    cleaned.push_back(' ');
                    lastWasSpace = true;
                }
            } else {
                cleaned.push_back(c);
                lastWasSpace = false;
            }
        }
        if (!cleaned.empty() && cleaned.back() == ' ') {
            cleaned.pop_back();
        }
        return cleaned;
    }

    static std::string normalizeType(const std::string& raw) {
        std::string type;
        for (char c : raw) {
            if (!std::isspace(static_cast<unsigned char>(c))) {
                type.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
            }
        }
        if (type == "CAR" || type == "BIKE") {
            return type;
        }
        return "";
    }

    static std::string currentTimestamp() {
        auto now = std::chrono::system_clock::now();
        std::time_t nowTime = std::chrono::system_clock::to_time_t(now);
        std::tm localTime;
#ifdef _WIN32
        localtime_s(&localTime, &nowTime);
#else
        localtime_r(&nowTime, &localTime);
#endif
        std::ostringstream ss;
        ss << std::put_time(&localTime, "%Y-%m-%d %H:%M");
        return ss.str();
    }

    static bool parseRecordLine(const std::string& line, VehicleRecord& outRecord) {
        std::stringstream ss(line);
        std::vector<std::string> fields;
        std::string field;
        while (std::getline(ss, field, ',')) {
            fields.push_back(field);
        }

        std::string owner;
        std::string vehicle;
        std::string type;
        std::string slotStr;
        std::string timestamp;
        std::string status;
        if (fields.size() >= 6) {
            owner = fields[0];
            vehicle = fields[1];
            type = fields[2];
            slotStr = fields[3];
            timestamp = fields[4];
            status = fields[5];
        } else if (fields.size() == 5) {
            owner = fields[0];
            vehicle = fields[1];
            type = "UNKNOWN";
            slotStr = fields[2];
            timestamp = fields[3];
            status = fields[4];
        } else if (fields.size() == 4) {
            owner = "Unknown";
            vehicle = fields[0];
            type = "UNKNOWN";
            slotStr = fields[1];
            timestamp = fields[2];
            status = fields[3];
        } else {
            return false;
        }

        try {
            int slot = std::stoi(slotStr);
            outRecord.ownerName = normalizeOwner(owner);
            outRecord.vehicleNumber = normalizeVehicle(vehicle);
            outRecord.vehicleType = normalizeType(type);
            if (outRecord.vehicleType.empty()) {
                outRecord.vehicleType = "UNKNOWN";
            }
            outRecord.slotNumber = slot;
            outRecord.timestamp = timestamp;
            outRecord.status = status;
            return true;
        } catch (...) {
            return false;
        }
    }

    static std::string recordToLine(const VehicleRecord& r) {
        return r.ownerName + "," + r.vehicleNumber + "," + r.vehicleType + "," +
               std::to_string(r.slotNumber) + "," + r.timestamp + "," + r.status;
    }

    void loadFromFile() {
        std::ifstream file(dataFilePath);
        if (!file.is_open()) {
            // Create file if it does not exist yet.
            std::ofstream createFile(dataFilePath);
            return;
        }

        history.clear();
        for (int i = 1; i <= totalCarSlots; ++i) carSlots[i].clear();
        for (int i = 1; i <= totalBikeSlots; ++i) bikeSlots[i].clear();

        std::string line;
        while (std::getline(file, line)) {
            if (line.empty()) continue;
            VehicleRecord rec{};
            if (!parseRecordLine(line, rec)) continue;
            if (rec.vehicleType == "CAR" && (rec.slotNumber < 1 || rec.slotNumber > totalCarSlots)) continue;
            if (rec.vehicleType == "BIKE" && (rec.slotNumber < 1 || rec.slotNumber > totalBikeSlots)) continue;
            history.push_back(rec);
        }

        rebuildActiveSlots();
    }

    void rebuildActiveSlots() {
        for (int i = 1; i <= totalCarSlots; ++i) carSlots[i].clear();
        for (int i = 1; i <= totalBikeSlots; ++i) bikeSlots[i].clear();

        // Only the latest record of a vehicle should decide current active status.
        std::vector<int> latestIndexes;
        std::set<std::string> seenVehicles;
        for (int i = static_cast<int>(history.size()) - 1; i >= 0; --i) {
            const auto& rec = history[i];
            if (seenVehicles.find(rec.vehicleNumber) != seenVehicles.end()) {
                continue;
            }
            seenVehicles.insert(rec.vehicleNumber);
            latestIndexes.push_back(i);
        }

        for (int idx : latestIndexes) {
            const auto& rec = history[idx];
            if (rec.status == "ACTIVE" && rec.vehicleType == "CAR" &&
                rec.slotNumber >= 1 && rec.slotNumber <= totalCarSlots) {
                carSlots[rec.slotNumber] = rec.vehicleNumber;
            }
            if (rec.status == "ACTIVE" && rec.vehicleType == "BIKE" &&
                rec.slotNumber >= 1 && rec.slotNumber <= totalBikeSlots) {
                bikeSlots[rec.slotNumber] = rec.vehicleNumber;
            }
        }
    }

    void persistAll() const {
        std::ofstream file(dataFilePath, std::ios::trunc);
        for (const auto& rec : history) {
            file << recordToLine(rec) << "\n";
        }
    }

    int findActiveVehicleSlot(const std::string& vehicle, const std::string& type) const {
        if (type == "CAR") {
            for (int i = 1; i <= totalCarSlots; ++i) if (carSlots[i] == vehicle) return i;
        } else if (type == "BIKE") {
            for (int i = 1; i <= totalBikeSlots; ++i) if (bikeSlots[i] == vehicle) return i;
        } else {
            for (int i = 1; i <= totalCarSlots; ++i) if (carSlots[i] == vehicle) return i;
            for (int i = 1; i <= totalBikeSlots; ++i) if (bikeSlots[i] == vehicle) return i;
        }
        return -1;
    }

    int findLatestRecordIndex(const std::string& vehicle) const {
        for (int i = static_cast<int>(history.size()) - 1; i >= 0; --i) {
            if (history[i].vehicleNumber == vehicle) {
                return i;
            }
        }
        return -1;
    }

    int findLatestActiveRecordIndex(const std::string& vehicle) const {
        for (int i = static_cast<int>(history.size()) - 1; i >= 0; --i) {
            if (history[i].vehicleNumber == vehicle && history[i].status == "ACTIVE") {
                return i;
            }
        }
        return -1;
    }

    int nearestEmptySlot(const std::string& type) const {
        if (type == "CAR") {
            for (int i = 1; i <= totalCarSlots; ++i) if (carSlots[i].empty()) return i;
            return -1;
        }
        if (type == "BIKE") {
            for (int i = 1; i <= totalBikeSlots; ++i) if (bikeSlots[i].empty()) return i;
            return -1;
        }
        return -1;
    }

    void occupySlot(const std::string& type, int slot, const std::string& vehicle) {
        if (type == "CAR" && slot >= 1 && slot <= totalCarSlots) carSlots[slot] = vehicle;
        if (type == "BIKE" && slot >= 1 && slot <= totalBikeSlots) bikeSlots[slot] = vehicle;
    }

    void clearSlot(const std::string& type, int slot) {
        if (type == "CAR" && slot >= 1 && slot <= totalCarSlots) carSlots[slot].clear();
        if (type == "BIKE" && slot >= 1 && slot <= totalBikeSlots) bikeSlots[slot].clear();
    }

    std::string ownerForVehicle(const std::string& vehicle) const {
        for (int i = static_cast<int>(history.size()) - 1; i >= 0; --i) {
            if (history[i].vehicleNumber == vehicle && history[i].status == "ACTIVE") {
                return history[i].ownerName;
            }
        }
        return "Unknown";
    }
};

int main() {
    initializeFreshDataFile("data.txt");
    SmartParkingSystem parking("data.txt");

    crow::SimpleApp app;

    CROW_ROUTE(app, "/")
    ([]() {
        const std::string content = readFileContent("index.html");
        if (content.empty()) {
            return crow::response(404, "index.html not found");
        }
        crow::response res(200, content);
        res.set_header("Content-Type", "text/html");
        return res;
    });

    CROW_ROUTE(app, "/style.css")
    ([]() {
        const std::string content = readFileContent("style.css");
        if (content.empty()) {
            return crow::response(404, "style.css not found");
        }
        crow::response res(200, content);
        res.set_header("Content-Type", "text/css");
        return res;
    });

    CROW_ROUTE(app, "/script.js")
    ([]() {
        const std::string content = readFileContent("script.js");
        if (content.empty()) {
            return crow::response(404, "script.js not found");
        }
        crow::response res(200, content);
        res.set_header("Content-Type", "application/javascript");
        return res;
    });

    CROW_ROUTE(app, "/park/<string>/<string>/<string>")
    ([&parking](const std::string& owner, const std::string& vehicle, const std::string& type) {
        return crow::response(200, parking.park(owner, vehicle, type));
    });

    CROW_ROUTE(app, "/remove/<string>")
    ([&parking](const std::string& vehicle) {
        return crow::response(200, parking.removeVehicle(vehicle));
    });

    CROW_ROUTE(app, "/status")
    ([&parking]() {
        return crow::response(200, parking.status());
    });

    CROW_ROUTE(app, "/find/<string>")
    ([&parking](const std::string& vehicle) {
        return crow::response(200, parking.findVehicle(vehicle));
    });

    CROW_ROUTE(app, "/report/<string>")
    ([&parking](const std::string& vehicle) {
        return crow::response(200, parking.reportVehicle(vehicle));
    });

    app.port(18080).multithreaded().run();
    return 0;
}
