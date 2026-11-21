#include "baconzero/application.hpp"
#include "sim_device.hpp"

#include <cstdlib>
#include <iostream>
#include <string>

using namespace baconzero;

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    std::exit(1); } } while (false)

class Capture final : public Output {
public:
    void write(const char* text) override { value += text; }
    std::string value;
};

struct Harness {
    SimDevice device;
    Application application{device};
    Capture output;
    bool execute(const std::string& line) {
        output.value.clear();
        return application.execute(line.c_str(), output);
    }
    bool contains(const std::string& text) const { return output.value.find(text) != std::string::npos; }
};

int main() {
    Harness h;
    CHECK(h.execute(" \t\r\n") && h.output.value.empty());
    CHECK(h.execute("help") && h.contains("BaconZero v1"));
    CHECK(h.execute("status") && h.contains("desktop simulator") && h.contains("approximately 75%"));
    CHECK(!h.application.execute(nullptr, h.output));
    CHECK(!h.execute("help ignored"));
    CHECK(!h.execute("status ignored"));
    CHECK(!h.execute("unknown"));
    CHECK(!h.execute("a b c d e f g h i"));

    // Long commands must be rejected atomically, even with a valid prefix.
    CHECK(h.execute("cc1101 freq 433920000"));
    CHECK(!h.execute("cc1101 freq 315000000" + std::string(Application::max_line, ' ')));
    CHECK(h.device.tuning()[0] == 433920000);
    CHECK(h.execute("help" + std::string(Application::max_line - 4, ' ')));
    CHECK(!h.execute("help" + std::string(Application::max_line - 3, ' ')) && h.contains("too long"));

    for (const auto* bad : {"cc1101 freq -1", "cc1101 freq +315000000", "cc1101 freq 4294967296",
             "cc1101 freq 0x100000000", "cc1101 freq 0x", "cc1101 freq 315000000x",
             "cc1101 freq 500000000", "cc1101 channel 20", "nrf 0 freq 433920000",
             "nrf 0 channel 126", "nrf 2 channel 20", "nrf -1 channel 20", "nrf 0 channel 20 extra"}) {
        CHECK(!h.execute(bad));
    }
    CHECK(h.device.tuning()[0] == 433920000 && h.device.tuning()[1] == 40);
    CHECK(h.execute("\tcc1101\t freq\t315000000\r\n"));
    CHECK(h.device.tuning()[0] == 315000000);
    CHECK(h.execute("nrf 0 channel 0x7D") && h.device.tuning()[1] == 125);
    CHECK(h.execute("nrf 0 channel 40"));

    for (const auto* bad : {"cc1101 tx", "cc1101 tx A", "cc1101 tx ZZ", "cc1101 tx 0xAA",
             "cc1101 tx AA more", "nrf 0 tx GG", "nrf 0 address AABBCCDD",
             "nrf 0 address AABBCCDDEEFF", "nrf 0 address AABBCCDDEX", "cc1101 address AABBCCDDEE"}) {
        CHECK(!h.execute(bad));
    }
    CHECK(!h.execute("cc1101 tx " + std::string(124, 'A'))); // 62 bytes > FIFO packet bound.
    CHECK(!h.execute("nrf 0 tx " + std::string(64, 'A')));  // 32 bytes > length-prefixed bound.
    CHECK(h.execute("cc1101 tx " + std::string(122, 'A')));
    CHECK(h.execute("cc1101 rx 1") && h.contains("RX " + std::string(122, 'A')) && h.contains("RSSI=-47"));
    CHECK(!h.execute("cc1101 rx 1") && h.contains("timeout"));
    for (const auto* bad : {"cc1101 rx 0", "cc1101 rx 5001", "cc1101 rx -1", "cc1101 rx 1 extra",
             "nrf 0 rx 0", "nrf 1 rx 4294967296", "nfc scan 0", "nfc scan 5001",
             "nfc scan 100 extra", "ir rx 0", "ir rx 5001", "ir rx 1 extra"}) CHECK(!h.execute(bad));

    // Independent nRF instances only exchange packets when channel/address match.
    CHECK(h.execute("nrf 0 tx 0123ABCD"));
    CHECK(h.execute("nrf 1 rx 1") && h.contains("RX 0123ABCD"));
    CHECK(!h.execute("nrf 0 rx 1") && h.contains("timeout"));
    CHECK(h.execute("nrf 0 channel 41"));
    CHECK(h.execute("nrf 0 tx AABB"));
    CHECK(!h.execute("nrf 1 rx 1"));
    CHECK(h.execute("nrf 1 channel 41"));
    CHECK(h.execute("nrf 1 address 0102030405"));
    CHECK(h.execute("nrf 0 tx AABB"));
    CHECK(!h.execute("nrf 1 rx 1"));
    CHECK(h.execute("nrf 0 address 0102030405"));
    CHECK(h.execute("nrf 1 tx " + std::string(62, 'F')));
    CHECK(h.execute("nrf 0 rx 5000") && h.contains("RX " + std::string(62, 'F')));

    CHECK(h.execute("nfc scan 1") && h.contains("UID=04BAC001") && h.contains("ATQA=0004 SAK=08"));
    TypeATag absent{};
    h.device.set_tag(absent);
    CHECK(!h.execute("nfc scan 1") && h.contains("no data"));
    TypeATag malformed{};
    malformed.uid_size = 11;
    h.device.set_tag(malformed);
    CHECK(!h.execute("nfc scan 1") && h.contains("I/O failure"));

    CHECK(h.execute("ir tx 0x10 0xEF"));
    CHECK(h.execute("ir rx 1") && h.contains("standard address=0x0010 command=0xEF"));
    CHECK(!h.execute("ir rx 1") && h.contains("timeout"));
    CHECK(h.execute("ir tx 0x1234 0xAB extended"));
    CHECK(h.execute("ir rx 1") && h.contains("extended address=0x1234 command=0xAB"));
    for (const auto* bad : {"ir tx 256 1", "ir tx 65536 1 extended", "ir tx 1 256", "ir tx 1 -1",
             "ir tx 1 1 unknown", "ir tx 1 1 extended extra", "ir tx 1", "ir unknown"}) CHECK(!h.execute(bad));

    // Transmission is blocked at critical battery; hysteresis avoids rapid
    // toggling. Receiving/status remain available while charging is needed.
    h.device.set_battery(3300);
    CHECK(h.execute("status") && h.contains("critical"));
    CHECK(!h.execute("cc1101 tx AA") && h.contains("battery critical"));
    CHECK(!h.execute("nrf 0 tx AA") && h.contains("battery critical"));
    CHECK(!h.execute("ir tx 1 1") && h.contains("battery critical"));
    CHECK(!h.execute("cc1101 rx 1") && h.contains("timeout"));
    h.device.set_battery(3400);
    CHECK(!h.execute("ir tx 1 1"));
    h.device.set_battery(3450);
    CHECK(h.execute("ir tx 1 1"));
    h.device.set_battery(0);
    CHECK(h.execute("status") && h.contains("Battery=unknown"));

    CHECK(h.execute("cc1101 tx FF"));
    CHECK(!h.execute("sleep extra"));
    CHECK(!h.device.status().sleeping);
    CHECK(h.execute("sleep"));
    CHECK(h.execute("status") && h.contains("standby"));
    CHECK(h.execute("help"));
    CHECK(!h.execute("cc1101 tx AA") && h.contains("standby"));
    CHECK(!h.execute("nfc scan 1") && h.contains("standby"));
    CHECK(h.execute("wake"));
    CHECK(!h.device.status().sleeping);
    CHECK(!h.execute("cc1101 rx 1") && h.contains("timeout")); // Queues flushed on sleep.
    CHECK(!h.execute("ir rx 1") && h.contains("timeout"));
    CHECK(h.device.tuning()[1] == 41 && h.device.tuning()[2] == 41);
    std::cout << "application tests passed\n";
}
