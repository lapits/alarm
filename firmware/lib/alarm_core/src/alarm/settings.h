#pragma once

// Device settings and contacts in nonvolatile storage.

#include <cstdint>
#include <string>
#include <vector>

#include "alarm/ports.h"

namespace alarmcore {

struct Contact {
    std::string phone;  // E.164
    std::string name;   // may be empty
    bool admin = false;
};

struct Settings {
    static constexpr int kMinTimeoutHours = 1;
    static constexpr int kMaxTimeoutHours = 7 * 24;
    static constexpr int kMinGraceMinutes = 1;
    static constexpr int kMaxGraceMinutes = 120;
    static constexpr int kMinHeartbeatDays = 1;
    static constexpr int kMaxHeartbeatDays = 30;
    static constexpr size_t kMaxContacts = 5;
    static constexpr size_t kMaxNameChars = 20;

    int timeoutHours = 24;
    int graceMinutes = 15;
    bool motionSensor = false;  // count motion as activity in addition to button presses
    bool callOnAlert = false;
    bool alertSound = false;
    int heartbeatDays = 7;  // 0 disables heartbeats
    std::string deviceName = "Alarm button";
    std::vector<Contact> contacts;

    Millis timeoutMs() const { return timeoutHours * kHour; }
    Millis graceMs() const { return graceMinutes * kMinute; }

    int adminCount() const;
    bool configured() const { return adminCount() > 0; }

    // Index of the contact matching the sender, or -1.
    int findContact(const std::string& sender) const;

    // Use the contact name if available, otherwise the phone number.
    std::string displayName(int index) const;

    // Check that all values fall within their allowed ranges.
    bool valid() const;
};

constexpr uint8_t kSettingsVersion = 2;
constexpr const char* kSettingsKey = "cfg";

std::vector<uint8_t> serializeSettings(const Settings& s);

// Return false on corrupted data, schema mismatch or out-of-range values. Leave out unchanged.
bool deserializeSettings(const std::vector<uint8_t>& data, Settings& out);

// Missing or invalid data restores the defaults
// without contacts, leaving the device unconfigured.
Settings loadSettings(Storage& storage);
bool saveSettings(Storage& storage, const Settings& s);

}  // namespace alarmcore
