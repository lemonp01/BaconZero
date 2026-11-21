#pragma once
#include "baconzero/device.hpp"
#include "baconzero/power.hpp"

namespace baconzero {
class Application {
public:
    static constexpr std::size_t max_line = 192;
    explicit Application(Device& device) : device_(device) {}
    // True for a successful command. Never executes a truncated input line.
    bool execute(const char* line, Output& output);
private:
    Device& device_;
    PowerMonitor power_;
};
} // namespace baconzero
