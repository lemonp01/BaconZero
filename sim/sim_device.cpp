#include "sim_device.hpp"
#include <algorithm>

namespace baconzero {
std::uint64_t SimDevice::uptime_ms() const {
    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-started_).count());
}
Result SimDevice::tune(Radio radio, std::uint32_t value) {
    if (sleeping_) return Result::unavailable;
    if (radio == Radio::cc1101) {
        if (!((value>=300000000 && value<=348000000) || (value>=387000000 && value<=464000000) ||
              (value>=779000000 && value<=928000000))) return Result::invalid_argument;
    } else if (value>125) return Result::invalid_argument;
    tuning_[static_cast<unsigned>(radio)] = value;
    inbox_[static_cast<unsigned>(radio)].clear();
    return Result::ok;
}
Result SimDevice::address(Radio radio, const std::array<std::uint8_t,5>& value) {
    if (sleeping_) return Result::unavailable;
    if (radio == Radio::cc1101) return Result::invalid_argument;
    addresses_[static_cast<unsigned>(radio)-1] = value;
    inbox_[static_cast<unsigned>(radio)].clear();
    return Result::ok;
}
Result SimDevice::inject(Radio radio, const std::uint8_t* data, std::size_t size) {
    if (sleeping_) return Result::unavailable;
    if (!data || !size || size > (radio == Radio::cc1101 ? 61u : 31u)) return Result::invalid_argument;
    auto& queue = inbox_[static_cast<unsigned>(radio)];
    if (queue.size()>=3) return Result::overflow;
    Packet p{}; p.size=size; std::copy(data,data+size,p.data.begin());
    p.rssi_dbm=-47; p.has_rssi=radio==Radio::cc1101;
    queue.push_back(p); return Result::ok;
}
Result SimDevice::transmit(Radio radio,const std::uint8_t* data,std::size_t size) {
    if (sleeping_) return Result::unavailable;
    if (!data || !size || size > (radio == Radio::cc1101 ? 61u : 31u)) return Result::invalid_argument;
    // Simulator loopback for CC1101, peer delivery for matched nRF instances.
    if (radio == Radio::cc1101) return inject(radio,data,size);
    auto peer = radio==Radio::nrf0 ? Radio::nrf1 : Radio::nrf0;
    if (tuning_[1]==tuning_[2] && addresses_[0]==addresses_[1]) {
        // A full receiver FIFO drops packets; TX completion still succeeds.
        (void)inject(peer,data,size);
    }
    return Result::ok;
}
Result SimDevice::receive(Radio radio,Packet& packet,std::uint32_t timeout_ms) {
    packet={};
    if (sleeping_) return Result::unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result::invalid_argument;
    auto& q=inbox_[static_cast<unsigned>(radio)];
    if (q.empty()) return Result::timeout; // Fast, deterministic simulated timeout.
    packet=q.front(); q.pop_front(); return Result::ok;
}
Result SimDevice::scan(TypeATag& tag,std::uint32_t timeout_ms) {
    tag={};
    if (sleeping_) return Result::unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result::invalid_argument;
    if (!tag_.uid_size) return Result::no_data;
    tag=tag_; return Result::ok;
}
Result SimDevice::ir_transmit(const IrSignal& signal) {
    if (sleeping_) return Result::unavailable;
    if (!signal.count || signal.count>signal.capacity) return Result::invalid_argument;
    ir_=signal; have_ir_=true; return Result::ok;
}
Result SimDevice::ir_receive(IrSignal& signal,std::uint32_t timeout_ms) {
    signal={};
    if (sleeping_) return Result::unavailable;
    if (!timeout_ms || timeout_ms>5000) return Result::invalid_argument;
    if (!have_ir_) return Result::timeout;
    signal=ir_; have_ir_=false; return Result::ok;
}
Result SimDevice::sleep() {
    sleeping_=true; have_ir_=false;
    for (auto& q:inbox_) q.clear();
    return Result::ok;
}
} // namespace baconzero
