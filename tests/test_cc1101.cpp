#include "baconzero/cc1101.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace baconzero;
#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    std::exit(1); } } while (false)

class FakeRadio final : public Cc1101Transport {
public:
    enum class Rx { none, good, crc_bad, overflow, malformed, maximum };
    std::array<std::uint8_t, 64> registers{};
    std::vector<std::uint8_t> fifo;
    std::vector<std::uint8_t> sent;
    std::vector<std::uint8_t> strobes;
    std::uint64_t now = 0;
    std::uint64_t event_at = 0;
    std::uint8_t state = 1;
    std::uint8_t version = 0x14;
    Rx incoming = Rx::none;
    bool fail = false;
    bool tx_stuck = false;
    bool underflow = false;
    bool overflow_flag = false;
    bool unstable = false;
    unsigned status_reads = 0;
    unsigned reset_count = 0;
    unsigned tx_bytes = 0;

    bool reset() override {
        ++reset_count; state = 1; registers.fill(0); fifo.clear();
        return !fail;
    }
    bool transfer(const std::uint8_t* tx, std::uint8_t* rx, std::size_t size) override {
        if (fail) return false;
        std::fill_n(rx, size, 0);
        if (size == 1) {
            const auto command = tx[0];
            strobes.push_back(command);
            if (command == 0x36 || command == 0x3D) state = 1;
            if (command == 0x39) state = 0;
            if (command == 0x3A) { fifo.clear(); overflow_flag = false; }
            if (command == 0x3B) tx_bytes = 0;
            if (command == 0x34) { state = 0x0D; event_at = now + 2; }
            if (command == 0x35) { state = 0x13; event_at = now + 2; }
            return true;
        }
        if (tx[0] == 0x7F) {
            sent.assign(tx + 1, tx + size); tx_bytes = static_cast<unsigned>(size - 1);
        } else if (tx[0] == 0xFF) {
            CHECK(size - 1 <= fifo.size());
            std::copy_n(fifo.begin(), size - 1, rx + 1);
            fifo.erase(fifo.begin(), fifo.begin() + static_cast<std::ptrdiff_t>(size - 1));
        } else if ((tx[0] & 0xC0) == 0xC0) {
            CHECK(size == 2);
            switch (tx[0] & 0x3F) {
            case 0x30: rx[1] = 0; break;
            case 0x31: rx[1] = version; break;
            case 0x35:
                rx[1] = unstable ? static_cast<std::uint8_t>((++status_reads % 2) + 1) : state;
                break;
            case 0x3A: rx[1] = static_cast<std::uint8_t>(tx_bytes | (underflow ? 0x80 : 0)); break;
            case 0x3B: rx[1] = static_cast<std::uint8_t>(fifo.size() | (overflow_flag ? 0x80 : 0)); break;
            default: CHECK(false);
            }
        } else {
            CHECK(!(tx[0] & 0x80));
            auto address = tx[0] & 0x3F;
            for (std::size_t i = 1; i < size; ++i) registers[address++] = tx[i];
        }
        return true;
    }
    std::uint64_t now_ms() const override { return now; }
    void sleep_ms(std::uint32_t ms) override {
        now += ms;
        if (now < event_at) return;
        if (state == 0x13 && !tx_stuck) { state = underflow ? 0x16 : 1; tx_bytes = 0; }
        if (state == 0x0D && incoming != Rx::none) {
            if (incoming == Rx::overflow) {
                state = 0x11; overflow_flag = true; return;
            }
            state = 1;
            fifo = {2, 0xAB, 0xCD, 0xD8, static_cast<std::uint8_t>(incoming == Rx::crc_bad ? 0x22 : 0xA2)};
            if (incoming == Rx::malformed) fifo[0] = 61;
            if (incoming == Rx::maximum) {
                fifo.assign(64, 0x5A); fifo[0] = 61; fifo[62] = 0xD8; fifo[63] = 0xA2;
            }
        }
    }
};

int main() {
    FakeRadio bus;
    Cc1101 radio(bus);
    Cc1101Packet packet;
    CHECK(radio.receive(packet) == Cc1101Error::not_initialized);
    CHECK(radio.begin(500000000) == Cc1101Error::invalid_argument);
    CHECK(bus.reset_count == 0);
    CHECK(radio.begin() == Cc1101Error::none);
    CHECK(radio.frequency_hz() == 433920000);
    CHECK(bus.registers[0x06] == 61 && bus.registers[0x08] == 0x05);
    CHECK(bus.registers[0x0D] == 0x10 && bus.registers[0x0E] == 0xB0 && bus.registers[0x0F] == 0x71);
    CHECK(bus.registers[0x3E] == 0x60);
    CHECK(radio.set_frequency(915000000) == Cc1101Error::none);
    CHECK(bus.registers[0x3E] == 0x8E);
    CHECK(radio.set_frequency(700000000) == Cc1101Error::invalid_argument);
    CHECK(radio.frequency_hz() == 915000000);
    for (const auto hz : {300000000u, 348000000u, 387000000u, 464000000u, 779000000u, 928000000u}) {
        CHECK(Cc1101::valid_frequency(hz));
    }
    for (const auto hz : {0u, 299999999u, 348000001u, 386999999u, 464000001u, 778999999u, 928000001u}) {
        CHECK(!Cc1101::valid_frequency(hz));
    }
    const std::uint8_t bytes[] = {0xAB, 0xCD};
    CHECK(radio.transmit(nullptr, 2) == Cc1101Error::invalid_argument);
    CHECK(radio.transmit(bytes, 62) == Cc1101Error::invalid_argument);
    CHECK(radio.transmit(bytes, 2, 0) == Cc1101Error::invalid_argument);
    CHECK(radio.transmit(bytes, 2) == Cc1101Error::none);
    CHECK((bus.sent == std::vector<std::uint8_t>{2, 0xAB, 0xCD}));
    CHECK(bus.state == 1);
    bus.tx_stuck = true;
    const auto before = bus.now;
    CHECK(radio.transmit(bytes, 2, 5) == Cc1101Error::timeout);
    CHECK(bus.now - before == 5 && bus.tx_bytes == 0 && bus.state == 1);
    bus.tx_stuck = false;
    bus.underflow = true;
    CHECK(radio.transmit(bytes, 2) == Cc1101Error::overflow);
    bus.underflow = false;
    bus.incoming = FakeRadio::Rx::good;
    CHECK(radio.receive(packet) == Cc1101Error::none);
    CHECK(packet.size == 2 && packet.data[0] == 0xAB && packet.data[1] == 0xCD);
    CHECK(packet.rssi_dbm == -94 && packet.lqi == 0x22);
    bus.incoming = FakeRadio::Rx::maximum;
    CHECK(radio.receive(packet) == Cc1101Error::none && packet.size == 61);
    bus.incoming = FakeRadio::Rx::crc_bad;
    CHECK(radio.receive(packet) == Cc1101Error::crc_mismatch && packet.size == 0);
    bus.incoming = FakeRadio::Rx::overflow;
    CHECK(radio.receive(packet) == Cc1101Error::overflow && packet.size == 0);
    CHECK(bus.fifo.empty() && !bus.overflow_flag && bus.state == 1);
    bus.incoming = FakeRadio::Rx::malformed;
    CHECK(radio.receive(packet) == Cc1101Error::overflow && packet.size == 0);
    bus.incoming = FakeRadio::Rx::none;
    CHECK(radio.receive(packet, 4) == Cc1101Error::timeout && packet.size == 0);
    CHECK(radio.sleep() == Cc1101Error::none && bus.state == 0);
    CHECK(radio.wake() == Cc1101Error::none && bus.state == 1);
    CHECK(radio.sleep() == Cc1101Error::none);
    CHECK(radio.transmit(bytes, 2) == Cc1101Error::none && bus.state == 1);
    bus.unstable = true;
    CHECK(radio.transmit(bytes, 2) == Cc1101Error::timeout);
    CHECK(!radio.initialized());
    bus.unstable = false;
    bus.version = 0xFF;
    CHECK(radio.begin() == Cc1101Error::device_not_found);
    bus.fail = true;
    CHECK(radio.begin() == Cc1101Error::io);
    std::cout << "CC1101 tests passed\n";
}
