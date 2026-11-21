#include "baconzero/pn532.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <vector>

using namespace baconzero;
using Bytes = std::vector<std::uint8_t>;

#define CHECK(expression) do { if (!(expression)) { \
    std::cerr << __FILE__ << ':' << __LINE__ << ": " #expression " failed\n"; \
    std::exit(1); } } while (false)

namespace {
const Bytes ack{0x00, 0x00, 0xff, 0x00, 0xff, 0x00};

Bytes reply(std::uint8_t command, Bytes data = {}) {
    Bytes out{0, 0, 0xff, static_cast<std::uint8_t>(data.size() + 2),
              static_cast<std::uint8_t>(0 - static_cast<std::uint8_t>(data.size() + 2)),
              0xd5, static_cast<std::uint8_t>(command + 1)};
    out.insert(out.end(), data.begin(), data.end());
    std::uint8_t sum = 0;
    for (std::size_t i = 5; i < out.size(); ++i) sum = static_cast<std::uint8_t>(sum + out[i]);
    out.push_back(static_cast<std::uint8_t>(0 - sum));
    out.push_back(0);
    return out;
}

struct FakeClock final : Pn532Clock {
    std::uint64_t time = 0;
    std::uint64_t now_ms() const override { return time; }
    void sleep_ms(std::uint32_t ms) override { time += ms; }
};

struct FakeBus final : Pn532Transport {
    struct Read { Pn532ReadResult result; Bytes data; };
    std::deque<Read> reads;
    std::vector<Bytes> writes;
    bool write_ok = true;

    bool write_frame(const std::uint8_t* data, std::size_t size,
                     std::uint32_t timeout_ms) override {
        CHECK(timeout_ms > 0);
        writes.emplace_back(data, data + size);
        return write_ok;
    }
    Pn532ReadResult read_frame(std::uint8_t* data, std::size_t capacity,
                              std::size_t& size, std::uint32_t timeout_ms) override {
        CHECK(timeout_ms > 0);
        size = 0;
        if (reads.empty()) return Pn532ReadResult::NotReady;
        const auto next = reads.front();
        reads.pop_front();
        if (next.result != Pn532ReadResult::Ready) return next.result;
        if (next.data.size() > capacity) return Pn532ReadResult::Overflow;
        std::copy(next.data.begin(), next.data.end(), data);
        size = next.data.size();
        return Pn532ReadResult::Ready;
    }
    void response(std::uint8_t command, Bytes data = {}) {
        reads.push_back({Pn532ReadResult::Ready, ack});
        reads.push_back({Pn532ReadResult::Ready, reply(command, std::move(data))});
    }
    void initialization() {
        response(0x14);
        response(0x02, {0x32, 0x01, 0x06, 0x07});
        response(0x12);
        response(0x32);
    }
};

struct Fixture {
    FakeClock clock;
    FakeBus bus;
    Pn532 reader{bus, clock};
    void begin() { bus.initialization(); CHECK(reader.begin() == Pn532Status::Ok); }
};

void test_initialization_and_wire_commands() {
    Fixture f;
    f.begin();
    CHECK(f.reader.initialized());
    CHECK(f.reader.firmware().major == 1);
    CHECK(f.reader.firmware().minor == 6);
    CHECK(f.bus.writes.size() == 4);
    CHECK(f.bus.writes[0] == Bytes({0, 0, 0xff, 5, 0xfb, 0xd4, 0x14, 1, 0, 1, 0x16, 0}));
    CHECK(f.bus.writes[1] == Bytes({0, 0, 0xff, 2, 0xfe, 0xd4, 2, 0x2a, 0}));
    CHECK(f.bus.writes[2] == Bytes({0, 0, 0xff, 3, 0xfd, 0xd4, 0x12, 4, 0x16, 0}));
    CHECK(f.bus.writes[3] == Bytes({0, 0, 0xff, 6, 0xfa, 0xd4, 0x32, 5, 0, 0, 1, 0xf4, 0}));
    CHECK(Pn532Transport::i2c_address == 0x24);
}

void test_all_uid_lengths_and_field_cycle() {
    Fixture f;
    f.begin();
    for (const std::uint8_t length : {4, 7, 10}) {
        Bytes data{1, 1, 0, 4, 8, length};
        for (std::uint8_t i = 0; i < length; ++i) data.push_back(static_cast<std::uint8_t>(i + 1));
        f.bus.response(0x4a, data);
        TypeATag tag;
        CHECK(f.reader.scan(tag) == Pn532Status::Ok);
        CHECK(tag.uid_size == length);
        CHECK(tag.atqa == 4 && tag.sak == 8);
        CHECK(tag.uid[length - 1] == length);
        CHECK(f.bus.writes.back() == Bytes({0, 0, 0xff, 4, 0xfc, 0xd4, 0x4a, 1, 0, 0xe1, 0}));
        f.bus.response(0x32);
        CHECK(f.reader.field_off() == Pn532Status::Ok);
        CHECK(f.bus.writes.back() == Bytes({0, 0, 0xff, 4, 0xfc, 0xd4, 0x32, 1, 0, 0xf9, 0}));
    }
}

void test_no_target_clears_previous_result() {
    Fixture f;
    f.begin();
    f.bus.response(0x4a, {0});
    TypeATag tag;
    tag.uid_size = 4;
    tag.uid[0] = 0xab;
    CHECK(f.reader.scan(tag) == Pn532Status::NoTarget);
    CHECK(tag.uid_size == 0 && tag.uid[0] == 0);
}

void test_busy_poll_and_timeout_abort_recovery() {
    Fixture f;
    f.begin();
    f.bus.reads.push_back({Pn532ReadResult::NotReady, {}});
    f.bus.response(0x4a, {0});
    TypeATag tag;
    CHECK(f.reader.scan(tag, 20) == Pn532Status::NoTarget);
    CHECK(f.clock.time == 5);
    f.bus.reads.push_back({Pn532ReadResult::Ready, ack});
    CHECK(f.reader.scan(tag, 13) == Pn532Status::Timeout);
    CHECK(f.clock.time == 18);
    CHECK(f.bus.writes.back() == ack);
    // A subsequent command succeeds after a timeout without carrying stale tag data.
    f.bus.response(0x4a, {0});
    CHECK(f.reader.scan(tag) == Pn532Status::NoTarget);
}

void test_bad_ack_and_io_errors() {
    Fixture f;
    f.begin();
    f.bus.reads.push_back({Pn532ReadResult::Ready, {0, 0, 0xff, 0xff, 0, 0}});
    TypeATag tag;
    CHECK(f.reader.scan(tag) == Pn532Status::InvalidFrame);
    CHECK(f.bus.writes.back() == ack);
    f.bus.reads.push_back({Pn532ReadResult::IoError, {}});
    CHECK(f.reader.scan(tag) == Pn532Status::IoError);
    CHECK(f.bus.writes.back() == ack);
    f.bus.reads.push_back({Pn532ReadResult::Overflow, {}});
    CHECK(f.reader.scan(tag) == Pn532Status::Overflow);
    f.bus.write_ok = false;
    CHECK(f.reader.scan(tag) == Pn532Status::IoError);
    CHECK(!f.reader.initialized());
}

void check_frame_failure(Bytes frame, Pn532Status expected) {
    Fixture f;
    f.begin();
    f.bus.reads.push_back({Pn532ReadResult::Ready, ack});
    f.bus.reads.push_back({Pn532ReadResult::Ready, std::move(frame)});
    TypeATag tag;
    CHECK(f.reader.scan(tag) == expected);
    CHECK(tag.uid_size == 0);
}

void test_frame_validation() {
    auto bad = reply(0x4a, {0});
    bad[4] ^= 1;
    check_frame_failure(bad, Pn532Status::ChecksumError);
    bad = reply(0x4a, {0});
    bad[bad.size() - 2] ^= 1;
    check_frame_failure(bad, Pn532Status::ChecksumError);
    bad = reply(0x4a, {0});
    bad.pop_back();
    check_frame_failure(bad, Pn532Status::InvalidFrame);
    bad = reply(0x4a, {0});
    bad[0] = 1;
    check_frame_failure(bad, Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x40, {0}), Pn532Status::InvalidFrame);
    check_frame_failure({0, 0, 0xff, 1, 0xff, 0x7f, 0x81, 0}, Pn532Status::Unsupported);
    check_frame_failure({0, 0, 0xff, 0xff, 0xff, 1, 0, 0xff}, Pn532Status::Unsupported);
    check_frame_failure(reply(0x4a, Bytes(17, 0)), Pn532Status::Overflow);
}

void test_invalid_target_lengths() {
    check_frame_failure(reply(0x4a, {}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {0, 0}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {2, 1, 0, 4, 8, 4, 1, 2, 3, 4}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {1, 2, 0, 4, 8, 4, 1, 2, 3, 4}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {1, 1, 0, 4, 8, 5, 1, 2, 3, 4, 5}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {1, 1, 0, 4, 8, 7, 1, 2, 3, 4}), Pn532Status::InvalidFrame);
    check_frame_failure(reply(0x4a, {1, 1, 0, 4, 8, 255}), Pn532Status::InvalidFrame);
}

void test_preconditions_and_unsupported_chip() {
    Fixture f;
    TypeATag tag;
    CHECK(f.reader.scan(tag) == Pn532Status::NotInitialized);
    CHECK(f.reader.field_off() == Pn532Status::NotInitialized);
    CHECK(f.reader.begin(0) == Pn532Status::InvalidArgument);
    CHECK(f.bus.writes.empty());
    f.bus.response(0x14);
    f.bus.response(0x02, {0x33, 1, 6, 7});
    CHECK(f.reader.begin() == Pn532Status::Unsupported);
    CHECK(!f.reader.initialized());
    f.bus.initialization();
    CHECK(f.reader.begin() == Pn532Status::Ok);
    CHECK(f.reader.scan(tag, 0) == Pn532Status::InvalidArgument);
}
}

int main() {
    test_initialization_and_wire_commands();
    test_all_uid_lengths_and_field_cycle();
    test_no_target_clears_previous_result();
    test_busy_poll_and_timeout_abort_recovery();
    test_bad_ack_and_io_errors();
    test_frame_validation();
    test_invalid_target_lengths();
    test_preconditions_and_unsupported_chip();
    std::cout << "PN532: 8 test groups passed\n";
}
