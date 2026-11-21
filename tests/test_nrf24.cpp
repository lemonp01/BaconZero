#include "baconzero/nrf24.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <vector>

using namespace baconzero;
#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition "\n"; \
    std::exit(1); } } while (false)

class FakeNrf final : public Nrf24Transport {
public:
    std::array<std::uint8_t, 32> registers{};
    std::array<std::uint8_t, 5> rx_address{};
    std::array<std::uint8_t, 5> tx_address{};
    std::vector<std::uint8_t> sent;
    std::vector<std::uint8_t> incoming;
    std::vector<bool> ce_history;
    std::uint64_t now = 0;
    std::uint64_t event_at = 0;
    std::uint32_t pulse_us = 0;
    bool ce = false;
    bool rx_ready = false;
    bool tx_pending = false;
    bool stuck = false;
    bool max_retry = false;
    bool fail_spi = false;
    bool fail_ce = false;
    bool absent = false;
    std::uint8_t status = 0;

    bool transfer(const std::uint8_t* tx, std::uint8_t* rx, std::size_t size) override {
        if (fail_spi) return false;
        std::fill_n(rx, size, 0);
        rx[0] = status;
        if (absent) { std::fill_n(rx, size, 0xFF); return true; }
        if (size == 1) {
            if (tx[0] == 0xE1) tx_pending = false;
            if (tx[0] == 0xE2) rx_ready = false;
            return true;
        }
        if (tx[0] == 0xA0) {
            CHECK(size == 33);
            sent.assign(tx + 1, tx + size); tx_pending = true;
        } else if (tx[0] == 0x61) {
            CHECK(size == 33 && incoming.size() == 32 && rx_ready);
            std::copy(incoming.begin(), incoming.end(), rx + 1);
            rx_ready = false;
        } else if ((tx[0] & 0xE0) == 0x20) {
            const auto reg = tx[0] & 0x1F;
            if (reg == 0x0A || reg == 0x10) {
                CHECK(size == 6);
                auto& address = reg == 0x0A ? rx_address : tx_address;
                std::copy_n(tx + 1, 5, address.begin());
            } else {
                CHECK(size == 2);
                if (reg == 7) status &= static_cast<std::uint8_t>(~tx[1]);
                else registers[reg] = tx[1];
            }
        } else {
            CHECK(size == 2 && tx[0] <= 0x1F);
            rx[1] = tx[0] == 0x17 ? static_cast<std::uint8_t>(rx_ready ? 0x10 : 0x11)
                                  : registers[tx[0]];
        }
        return true;
    }
    bool set_ce(bool high) override {
        if (fail_ce) return false;
        ce = high; ce_history.push_back(high);
        if (high) event_at = now + 2;
        return true;
    }
    std::uint64_t now_ms() const override { return now; }
    void sleep_ms(std::uint32_t ms) override {
        now += ms;
        if (now < event_at || stuck) return;
        if (tx_pending && registers[0] == 0x0E) {
            status |= max_retry ? 0x10 : 0x20; tx_pending = false;
        }
        if (ce && registers[0] == 0x0F && !incoming.empty()) {
            rx_ready = true; status |= 0x40;
        }
    }
    void delay_us(std::uint32_t us) override {
        CHECK(ce); pulse_us = us;
    }
    void packet(std::uint8_t length) {
        incoming.assign(32, 0); incoming[0] = length;
        for (std::size_t i = 1; i < 32; ++i) incoming[i] = static_cast<std::uint8_t>(i);
    }
};

int main() {
    FakeNrf first_bus;
    FakeNrf second_bus;
    Nrf24 first(first_bus);
    Nrf24 second(second_bus);
    Nrf24Packet packet;
    CHECK(first.receive(packet) == Nrf24Error::not_initialized);
    CHECK(first.begin(126) == Nrf24Error::invalid_argument);
    CHECK(first_bus.now == 0);
    CHECK(first.begin() == Nrf24Error::none);
    CHECK(first_bus.now == 102 && !first_bus.ce);
    CHECK(first_bus.registers[0] == 0x0E && first_bus.registers[1] == 0);
    CHECK(first_bus.registers[3] == 3 && first_bus.registers[6] == 6);
    CHECK(first_bus.registers[0x11] == 32 && first_bus.registers[0x1C] == 0);
    CHECK(first_bus.tx_address == Nrf24::default_address);
    CHECK(first_bus.rx_address == Nrf24::default_address);
    const Nrf24::Address second_address{{1, 2, 3, 4, 5}};
    CHECK(second.begin(77, second_address) == Nrf24Error::none);
    CHECK(first.channel() == 40 && second.channel() == 77);
    CHECK(first.address() == Nrf24::default_address && second.address() == second_address);
    CHECK(first.set_channel(125) == Nrf24Error::none && first.channel() == 125);
    CHECK(first.set_channel(126) == Nrf24Error::invalid_argument && first.channel() == 125);
    const std::uint8_t data[]{0xAB, 0xCD};
    CHECK(first.transmit(nullptr, 1) == Nrf24Error::invalid_argument);
    CHECK(first.transmit(data, 0) == Nrf24Error::invalid_argument);
    CHECK(first.transmit(data, 32) == Nrf24Error::invalid_argument);
    CHECK(first.transmit(data, 2, 60001) == Nrf24Error::invalid_argument);
    CHECK(first.transmit(data, 2) == Nrf24Error::none);
    CHECK(first_bus.sent.size() == 32 && first_bus.sent[0] == 2);
    CHECK(first_bus.sent[1] == 0xAB && first_bus.sent[2] == 0xCD);
    CHECK(std::all_of(first_bus.sent.begin() + 3, first_bus.sent.end(), [](std::uint8_t b) { return b == 0; }));
    CHECK(first_bus.pulse_us >= 10 && !first_bus.ce && first_bus.status == 0);
    CHECK(second_bus.sent.empty() && second_bus.registers[5] == 77);
    first_bus.stuck = true;
    const auto before = first_bus.now;
    CHECK(first.transmit(data, 2, 7) == Nrf24Error::timeout);
    CHECK(first_bus.now - before == 7 && !first_bus.ce && !first_bus.tx_pending);
    first_bus.stuck = false; first_bus.max_retry = true;
    CHECK(first.transmit(data, 2) == Nrf24Error::max_retries);
    CHECK(!first_bus.ce && !first_bus.tx_pending && first_bus.status == 0);
    first_bus.max_retry = false;
    first_bus.packet(2);
    CHECK(first.receive(packet) == Nrf24Error::none);
    CHECK(packet.size == 2 && packet.data[0] == 1 && packet.data[1] == 2);
    CHECK(!first_bus.ce && first_bus.registers[0] == 0x0E && !first_bus.rx_ready);
    first_bus.packet(31);
    CHECK(first.receive(packet) == Nrf24Error::none && packet.size == 31 && packet.data[30] == 31);
    first_bus.packet(32);
    CHECK(first.receive(packet) == Nrf24Error::malformed_packet && packet.size == 0);
    first_bus.packet(0);
    CHECK(first.receive(packet) == Nrf24Error::malformed_packet && packet.size == 0);
    first_bus.incoming.clear();
    CHECK(first.receive(packet, 3) == Nrf24Error::timeout && packet.size == 0);
    CHECK(!first_bus.ce && first_bus.registers[0] == 0x0E);
    CHECK(first.sleep() == Nrf24Error::none && first_bus.registers[0] == 0x0C);
    CHECK(first.wake() == Nrf24Error::none && first_bus.registers[0] == 0x0E);
    CHECK(first.sleep() == Nrf24Error::none);
    CHECK(first.transmit(data, 2) == Nrf24Error::none);
    first_bus.fail_ce = true;
    CHECK(first.receive(packet) == Nrf24Error::io && !first.initialized());
    first_bus.fail_ce = false; first_bus.fail_spi = true;
    CHECK(first.begin() == Nrf24Error::io);
    first_bus.fail_spi = false; first_bus.absent = true;
    CHECK(first.begin() == Nrf24Error::device_not_found && !first.initialized());
    std::cout << "nRF24 tests passed\n";
}
