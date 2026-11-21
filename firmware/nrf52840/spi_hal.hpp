#pragma once
#include "baconzero/cc1101.hpp"
#include "baconzero/nrf24.hpp"
namespace baconzero {
bool board_spi_init();
class BoardCc1101Transport final : public Cc1101Transport {
public:
    explicit BoardCc1101Transport(int cs) : cs_(cs) {}
    bool reset() override;
    bool transfer(const std::uint8_t* tx,std::uint8_t* rx,std::size_t size) override;
    std::uint64_t now_ms() const override;
    void sleep_ms(std::uint32_t ms) override;
private:
    int cs_;
};
class BoardNrf24Transport final : public Nrf24Transport {
public:
    BoardNrf24Transport(int cs,int ce) : cs_(cs),ce_(ce) {}
    bool transfer(const std::uint8_t* tx,std::uint8_t* rx,std::size_t size) override;
    bool set_ce(bool high) override;
    std::uint64_t now_ms() const override;
    void sleep_ms(std::uint32_t ms) override;
    void delay_us(std::uint32_t us) override;
private:
    int cs_,ce_;
};
} // namespace baconzero
