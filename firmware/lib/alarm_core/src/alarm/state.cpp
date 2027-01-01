#include "alarm/state.h"

#include "alarm/bytes.h"

namespace alarmcore {

namespace {

void writeOpt(ByteWriter& w, const std::optional<int64_t>& v) {
    w.boolean(v.has_value());
    w.i64(v.value_or(0));
}

std::optional<int64_t> readOpt(ByteReader& r) {
    bool has = r.boolean();
    int64_t v = r.i64();
    if (!has) return std::nullopt;
    return v;
}

}  // namespace

std::vector<uint8_t> serializeState(const PersistedState& s) {
    ByteWriter w;
    w.u8(kStateVersion);
    writeOpt(w, s.referenceUtc);
    writeOpt(w, s.activityUtc);
    writeOpt(w, s.pauseEndUtc);
    w.boolean(s.alertActive);
    w.u8(static_cast<uint8_t>(s.alertType));
    w.boolean(s.alertAcked);
    w.u16(s.alertRound);
    w.str(s.alertAckedBy);
    writeOpt(w, s.lastHeartbeatDay);
    w.boolean(s.timer.has_value());
    if (s.timer) {
        w.i64(s.timer->elapsed);
        writeOpt(w, s.timer->inactive);
        writeOpt(w, s.timer->pauseLeft);
        writeOpt(w, s.timer->preAlertElapsed);
        writeOpt(w, s.timer->hostUtcMs);
        w.boolean(s.timer->accelerated);
    }
    return w.data();
}

bool deserializeState(const std::vector<uint8_t>& data, PersistedState& out) {
    ByteReader r(data);
    const auto version = r.u8();
    if (version != 1 && version != kStateVersion) return false;
    PersistedState s;
    s.referenceUtc = readOpt(r);
    s.activityUtc = readOpt(r);
    s.pauseEndUtc = readOpt(r);
    s.alertActive = r.boolean();
    uint8_t type = r.u8();
    if (type > static_cast<uint8_t>(AlertType::Sos)) return false;
    s.alertType = static_cast<AlertType>(type);
    s.alertAcked = r.boolean();
    s.alertRound = r.u16();
    s.alertAckedBy = r.str();
    s.lastHeartbeatDay = readOpt(r);
    if (version >= 2 && r.boolean()) {
        TimerCheckpoint t;
        t.elapsed = r.i64();
        t.inactive = readOpt(r);
        t.pauseLeft = readOpt(r);
        t.preAlertElapsed = readOpt(r);
        t.hostUtcMs = readOpt(r);
        t.accelerated = r.boolean();
        constexpr Millis maxAge = 36500 * kDay;
        auto valid = [](Millis v) { return v >= 0 && v <= maxAge; };
        if (!valid(t.elapsed) || !valid(t.inactive.value_or(0)) || !valid(t.preAlertElapsed.value_or(0)) ||
            t.pauseLeft.value_or(0) < 0 || t.pauseLeft.value_or(0) > 30 * kDay ||
            (t.pauseLeft && t.preAlertElapsed) || !valid(t.hostUtcMs.value_or(0))) return false;
        s.timer = t;
    }
    if (!r.ok() || !r.atEnd()) return false;
    out = s;
    return true;
}

PersistedState loadState(Storage& storage) {
    PersistedState s;
    std::vector<uint8_t> data;
    if (storage.load(kStateKey, data)) deserializeState(data, s);
    return s;
}

bool saveState(Storage& storage, const PersistedState& s) { return storage.save(kStateKey, serializeState(s)); }

}  // namespace alarmcore
