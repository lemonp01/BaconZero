#include "baconzero/application.hpp"
#include <cstdio>
#include <cstring>
#include <limits>

namespace baconzero {
namespace {
bool equal(const char* a, const char* b) { return std::strcmp(a, b) == 0; }
bool number(const char* s, std::uint32_t& value) {
    value = 0;
    unsigned base = 10;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    if (!*s) return false;
    for (; *s; ++s) {
        unsigned d = *s >= '0' && *s <= '9' ? static_cast<unsigned>(*s - '0') :
            *s >= 'a' && *s <= 'f' ? static_cast<unsigned>(*s - 'a' + 10) :
            *s >= 'A' && *s <= 'F' ? static_cast<unsigned>(*s - 'A' + 10) : 99;
        if (d >= base || value > (std::numeric_limits<std::uint32_t>::max() - d) / base) return false;
        value = value * base + d;
    }
    return true;
}
int nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}
bool unhex(const char* s, std::uint8_t* bytes, std::size_t capacity, std::size_t& size) {
    const auto n = std::strlen(s);
    if (!n || n % 2 || n / 2 > capacity) return false;
    size = n / 2;
    for (std::size_t i = 0; i < size; ++i) {
        int hi = nibble(s[2*i]), lo = nibble(s[2*i+1]);
        if (hi < 0 || lo < 0) return false;
        bytes[i] = static_cast<std::uint8_t>((hi << 4) | lo);
    }
    return true;
}
void hex(Output& out, const std::uint8_t* data, std::size_t size) {
    char text[3]{};
    for (std::size_t i = 0; i < size; ++i) {
        std::snprintf(text, sizeof(text), "%02X", static_cast<unsigned>(data[i]));
        out.write(text);
    }
}
bool report(Output& out, Result result) {
    out.write(result == Result::ok ? "OK\n" : "ERROR ");
    if (result != Result::ok) { out.write(result_name(result)); out.write("\n"); }
    return result == Result::ok;
}
const char* available(bool b) { return b ? "ready" : "unavailable"; }
}

const char* result_name(Result result) {
    switch (result) {
        case Result::ok: return "ok";
        case Result::invalid_argument: return "invalid argument";
        case Result::unavailable: return "device unavailable";
        case Result::timeout: return "timeout";
        case Result::no_data: return "no data";
        case Result::io: return "I/O failure";
        case Result::checksum: return "checksum failure";
        case Result::overflow: return "buffer overflow";
    }
    return "unknown error";
}

bool Application::execute(const char* line, Output& out) {
    char buffer[max_line + 1];
    std::size_t length = 0;
    if (!line) return report(out, Result::invalid_argument);
    while (length <= max_line && line[length]) ++length;
    if (length > max_line) { out.write("ERROR command too long\n"); return false; }
    std::memcpy(buffer, line, length + 1);
    char* args[8]{};
    std::size_t count = 0;
    char* p = buffer;
    while (*p) {
        while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') ++p;
        if (!*p) break;
        if (count == 8) return report(out, Result::invalid_argument);
        args[count++] = p;
        while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n') ++p;
        if (*p) *p++ = 0;
    }
    if (!count) return true;
    if (equal(args[0], "help") && count == 1) {
        out.write("BaconZero v1.0.0 commands (integers: decimal or 0xHEX)\n"
                  "  status | help | sleep | wake\n"
                  "  cc1101 freq <Hz> | tx <HEX> | rx [1..5000 ms]\n"
                  "  nrf <0|1> channel <0..125> | address <10 hex digits>\n"
                  "  nrf <0|1> tx <HEX> | rx [1..5000 ms]\n"
                  "  nfc scan [1..5000 ms]\n"
                  "  ir tx <address> <command> [extended] | rx [1..5000 ms]\n"
                  "CC1101: <=61 bytes; nRF24: <=31 bytes, length-prefixed in a 32-byte air payload.\n"
                  "sleep puts peripherals in standby; wake restores them.\n");
        return true;
    }
    if (equal(args[0], "status") && count == 1) {
        auto s = device_.status();
        auto b = power_.update(device_.battery_mv());
        char text[256];
        std::snprintf(text, sizeof(text),
            "BaconZero v1.0.0 | %s | uptime=%llu ms | %s\nCC1101=%s nRF24[0]=%s nRF24[1]=%s NFC=%s IR=%s\n",
            device_.name(), static_cast<unsigned long long>(device_.uptime_ms()),
            s.sleeping ? "standby" : "awake", available(s.radios[0]), available(s.radios[1]),
            available(s.radios[2]), available(s.nfc), available(s.infrared));
        out.write(text);
        if (b.valid) {
            std::snprintf(text, sizeof(text), "Battery=%u mV, approximately %u%%, %s\n",
                static_cast<unsigned>(b.millivolts), static_cast<unsigned>(b.percent), battery_level_name(b.level));
            out.write(text);
        } else out.write("Battery=unknown (sensor unconfigured or reading invalid)\n");
        return true;
    }
    if (equal(args[0], "sleep") && count == 1) return report(out, device_.sleep());
    if (equal(args[0], "wake") && count == 1) return report(out, device_.wake());
    if (device_.status().sleeping) { out.write("ERROR in standby; use wake\n"); return false; }
    std::uint32_t timeout = 1000;
    if (equal(args[0], "nfc") && count >= 2 && equal(args[1], "scan")) {
        if (count > 3 || (count == 3 && (!number(args[2], timeout) || !timeout || timeout > 5000)))
            return report(out, Result::invalid_argument);
        TypeATag tag{};
        auto result = device_.scan(tag, timeout);
        if (result != Result::ok) return report(out, result);
        if (tag.uid_size != 4 && tag.uid_size != 7 && tag.uid_size != 10) return report(out, Result::io);
        out.write("NFC Type A UID="); hex(out, tag.uid.data(), tag.uid_size);
        char text[48];
        std::snprintf(text, sizeof(text), " ATQA=%04X SAK=%02X\n", static_cast<unsigned>(tag.atqa), static_cast<unsigned>(tag.sak));
        out.write(text);
        return true;
    }
    if (equal(args[0], "ir") && count >= 2) {
        if (equal(args[1], "tx")) {
            std::uint32_t address{}, command{};
            if ((count != 4 && count != 5) || !number(args[2], address) || !number(args[3], command) ||
                command > 255 || address > 65535 || (count == 5 && !equal(args[4], "extended")) ||
                (count == 4 && address > 255)) return report(out, Result::invalid_argument);
            if (power_.update(device_.battery_mv()).level == BatteryLevel::critical) {
                out.write("ERROR battery critical; recharge before transmit\n"); return false;
            }
            NecFrame frame{static_cast<std::uint16_t>(address), static_cast<std::uint8_t>(command), count == 5, false};
            IrSignal signal{};
            if (encode_nec(frame, signal) != IrStatus::ok) return report(out, Result::invalid_argument);
            return report(out, device_.ir_transmit(signal));
        }
        if (equal(args[1], "rx")) {
            if (count > 3 || (count == 3 && (!number(args[2], timeout) || !timeout || timeout > 5000)))
                return report(out, Result::invalid_argument);
            IrSignal signal{};
            auto result = device_.ir_receive(signal, timeout);
            if (result != Result::ok) return report(out, result);
            NecFrame frame{};
            auto decoded = decode_nec(signal.pulses.data(), signal.count, frame);
            if (decoded != IrStatus::ok) { out.write("ERROR IR "); out.write(ir_status_name(decoded)); out.write("\n"); return false; }
            if (frame.repeat) { out.write("IR NEC repeat (no address or command in this frame)\n"); return true; }
            char text[96];
            std::snprintf(text, sizeof(text), "IR NEC %s address=0x%04X command=0x%02X\n",
                frame.extended ? "extended" : "standard",
                static_cast<unsigned>(frame.address), static_cast<unsigned>(frame.command));
            out.write(text); return true;
        }
        return report(out, Result::invalid_argument);
    }
    Radio radio{};
    std::size_t op = 1;
    if (equal(args[0], "cc1101")) radio = Radio::cc1101;
    else if (equal(args[0], "nrf") && count >= 3) {
        if (equal(args[1], "0")) radio = Radio::nrf0;
        else if (equal(args[1], "1")) radio = Radio::nrf1;
        else return report(out, Result::invalid_argument);
        op = 2;
    } else { out.write("ERROR unknown command; use help\n"); return false; }
    if (count <= op) return report(out, Result::invalid_argument);
    if (equal(args[op], "freq") || equal(args[op], "channel")) {
        std::uint32_t value{};
        if (count != op + 2 || !number(args[op + 1], value) ||
            (radio == Radio::cc1101 ? !equal(args[op], "freq") : !equal(args[op], "channel")))
            return report(out, Result::invalid_argument);
        return report(out, device_.tune(radio, value));
    }
    if (equal(args[op], "address")) {
        std::array<std::uint8_t, 5> value{}; std::size_t size{};
        if (radio == Radio::cc1101 || count != op + 2 || !unhex(args[op+1], value.data(), value.size(), size) || size != 5)
            return report(out, Result::invalid_argument);
        return report(out, device_.address(radio, value));
    }
    if (equal(args[op], "tx")) {
        Packet packet{};
        if (count != op + 2 || !unhex(args[op + 1], packet.data.data(), radio == Radio::cc1101 ? 61 : 31, packet.size))
            return report(out, Result::invalid_argument);
        if (power_.update(device_.battery_mv()).level == BatteryLevel::critical) {
            out.write("ERROR battery critical; recharge before transmit\n"); return false;
        }
        return report(out, device_.transmit(radio, packet.data.data(), packet.size));
    }
    if (equal(args[op], "rx")) {
        if (count > op + 2 || (count == op + 2 && (!number(args[op+1], timeout) || !timeout || timeout > 5000)))
            return report(out, Result::invalid_argument);
        Packet packet{};
        auto result = device_.receive(radio, packet, timeout);
        if (result != Result::ok) return report(out, result);
        if (packet.size > packet.data.size()) return report(out, Result::io);
        out.write("RX "); hex(out, packet.data.data(), packet.size);
        if (packet.has_rssi) {
            char text[40]; std::snprintf(text, sizeof(text), " RSSI=%d dBm", static_cast<int>(packet.rssi_dbm)); out.write(text);
        }
        out.write("\n"); return true;
    }
    return report(out, Result::invalid_argument);
}
} // namespace baconzero
