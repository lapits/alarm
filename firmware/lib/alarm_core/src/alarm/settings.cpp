#include "alarm/settings.h"

#include "alarm/bytes.h"
#include "alarm/phone.h"
#include "alarm/text.h"

namespace alarmcore {

namespace {

constexpr uint8_t kMagic0 = 'T';
constexpr uint8_t kMagic1 = 'K';

}  // namespace

int Settings::adminCount() const {
    int n = 0;
    for (const auto& c : contacts)
        if (c.admin) ++n;
    return n;
}

int Settings::findContact(const std::string& sender) const {
    for (size_t i = 0; i < contacts.size(); ++i)
        if (phone::senderMatches(contacts[i].phone, sender)) return static_cast<int>(i);
    return -1;
}

std::string Settings::displayName(int index) const {
    if (index < 0 || static_cast<size_t>(index) >= contacts.size()) return "";
    const auto& c = contacts[static_cast<size_t>(index)];
    return c.name.empty() ? c.phone : c.name;
}

bool Settings::valid() const {
    if (timeoutHours < kMinTimeoutHours || timeoutHours > kMaxTimeoutHours) return false;
    if (graceMinutes < kMinGraceMinutes || graceMinutes > kMaxGraceMinutes) return false;
    if (heartbeatDays != 0 && (heartbeatDays < kMinHeartbeatDays || heartbeatDays > kMaxHeartbeatDays)) return false;
    if (static_cast<uint8_t>(mode) > static_cast<uint8_t>(ActivityMode::Both)) return false;
    if (!text::isValidName(deviceName, kMaxNameChars)) return false;
    if (contacts.size() > kMaxContacts) return false;
    for (const auto& c : contacts) {
        auto norm = phone::normalize(c.phone);
        if (!norm || *norm != c.phone) return false;
        if (!c.name.empty() && !text::isValidName(c.name, kMaxNameChars)) return false;
    }
    return true;
}

std::vector<uint8_t> serializeSettings(const Settings& s) {
    ByteWriter w;
    w.u8(kMagic0);
    w.u8(kMagic1);
    w.u8(kSettingsVersion);
    w.u16(static_cast<uint16_t>(s.timeoutHours));
    w.u16(static_cast<uint16_t>(s.graceMinutes));
    w.u8(static_cast<uint8_t>(s.mode));
    w.boolean(s.callOnAlert);
    w.boolean(s.alertSound);
    w.u8(static_cast<uint8_t>(s.heartbeatDays));
    w.str(s.deviceName);
    w.u8(static_cast<uint8_t>(s.contacts.size()));
    for (const auto& c : s.contacts) {
        w.str(c.phone);
        w.str(c.name);
        w.boolean(c.admin);
    }
    return w.data();
}

bool deserializeSettings(const std::vector<uint8_t>& data, Settings& out) {
    ByteReader r(data);
    if (r.u8() != kMagic0 || r.u8() != kMagic1) return false;
    if (r.u8() != kSettingsVersion) return false;

    Settings s;
    s.timeoutHours = r.u16();
    s.graceMinutes = r.u16();
    s.mode = static_cast<ActivityMode>(r.u8());
    s.callOnAlert = r.boolean();
    s.alertSound = r.boolean();
    s.heartbeatDays = r.u8();
    s.deviceName = r.str();
    size_t n = r.u8();
    if (n > Settings::kMaxContacts) return false;
    for (size_t i = 0; i < n; ++i) {
        Contact c;
        c.phone = r.str();
        c.name = r.str();
        c.admin = r.boolean();
        s.contacts.push_back(c);
    }
    if (!r.ok() || !r.atEnd() || !s.valid()) return false;
    out = s;
    return true;
}

Settings loadSettings(Storage& storage) {
    Settings s;
    std::vector<uint8_t> data;
    if (storage.load(kSettingsKey, data)) deserializeSettings(data, s);
    return s;
}

bool saveSettings(Storage& storage, const Settings& s) { return storage.save(kSettingsKey, serializeSettings(s)); }

}  // namespace alarmcore
