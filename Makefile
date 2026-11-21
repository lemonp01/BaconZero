CXX ?= c++
CXXFLAGS ?= -std=c++17 -O2 -g -Wall -Wextra -Wpedantic -Werror
CPPFLAGS += -Iinclude -Isim
CORE := $(wildcard src/*.cpp)
HEADERS := $(wildcard include/baconzero/*.hpp) sim/sim_device.hpp
TESTS := $(patsubst tests/%.cpp,build/host/%,$(wildcard tests/test_*.cpp))

.PHONY: all test sanitize demo firmware clean
all: build/host/baconzero
build/host:
	mkdir -p $@
build/host/baconzero: $(CORE) sim/main.cpp sim/sim_device.cpp $(HEADERS) | build/host
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CORE) sim/sim_device.cpp sim/main.cpp -o $@
build/host/test_%: tests/test_%.cpp $(CORE) sim/sim_device.cpp $(HEADERS) | build/host
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(CORE) sim/sim_device.cpp $< -o $@
test: $(TESTS) build/host/baconzero
	@set -e; for test in $(TESTS); do echo "Running $$test"; $$test; done
	python3 tests/test_cli.py build/host/baconzero
sanitize:
	$(MAKE) clean
	$(MAKE) test CXXFLAGS='-std=c++17 -O1 -g -Wall -Wextra -Wpedantic -Werror -fsanitize=address,undefined -fno-omit-frame-pointer'
demo: build/host/baconzero
	build/host/baconzero --script examples/demo.txt
firmware:
	python3 tools/build_firmware.py $(FIRMWARE_ARGS)
clean:
	rm -rf build/host
