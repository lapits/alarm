#pragma once

// Простая двоичная сериализация для энергонезависимой памяти.

#include <cstdint>
#include <string>
#include <vector>

namespace alarmcore {

class ByteWriter {
public:
    void u8(uint8_t v) { buf_.push_back(v); }
    void boolean(bool v) { u8(v ? 1 : 0); }
    void u16(uint16_t v) {
        u8(static_cast<uint8_t>(v & 0xFF));
        u8(static_cast<uint8_t>(v >> 8));
    }
    void i64(int64_t v) {
        uint64_t u = static_cast<uint64_t>(v);
        for (int i = 0; i < 8; ++i) u8(static_cast<uint8_t>((u >> (8 * i)) & 0xFF));
    }
    void i32(int32_t v) {
        uint32_t u = static_cast<uint32_t>(v);
        for (int i = 0; i < 4; ++i) u8(static_cast<uint8_t>((u >> (8 * i)) & 0xFF));
    }
    void str(const std::string& s) {
        u8(static_cast<uint8_t>(s.size() > 255 ? 255 : s.size()));
        for (size_t i = 0; i < s.size() && i < 255; ++i) u8(static_cast<uint8_t>(s[i]));
    }
    const std::vector<uint8_t>& data() const { return buf_; }

private:
    std::vector<uint8_t> buf_;
};

// Читает с проверкой границ: при выходе за конец ok() становится false.
class ByteReader {
public:
    explicit ByteReader(const std::vector<uint8_t>& data) : data_(data) {}

    uint8_t u8() {
        if (pos_ >= data_.size()) {
            ok_ = false;
            return 0;
        }
        return data_[pos_++];
    }
    bool boolean() { return u8() != 0; }
    uint16_t u16() {
        uint16_t lo = u8();
        uint16_t hi = u8();
        return static_cast<uint16_t>(lo | (hi << 8));
    }
    int64_t i64() {
        uint64_t u = 0;
        for (int i = 0; i < 8; ++i) u |= static_cast<uint64_t>(u8()) << (8 * i);
        return static_cast<int64_t>(u);
    }
    int32_t i32() {
        uint32_t u = 0;
        for (int i = 0; i < 4; ++i) u |= static_cast<uint32_t>(u8()) << (8 * i);
        return static_cast<int32_t>(u);
    }
    std::string str() {
        size_t n = u8();
        std::string s;
        for (size_t i = 0; i < n && ok_; ++i) s.push_back(static_cast<char>(u8()));
        return s;
    }
    bool ok() const { return ok_; }
    bool atEnd() const { return pos_ == data_.size(); }

private:
    const std::vector<uint8_t>& data_;
    size_t pos_ = 0;
    bool ok_ = true;
};

}  // namespace alarmcore
