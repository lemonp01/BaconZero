CC ?= cc
CFLAGS ?= -std=c11 -O2 -g -Wall -Wextra -Wpedantic -Wstrict-prototypes -Werror
CPPFLAGS += -Iinclude -Isim
CORE := $(wildcard src/*.c)
EXAMPLE := examples/wifi_reader/wifi_commands.c examples/function_template/my_app.c
HEADERS := $(wildcard include/baconzero/*.h) sim/sim_device.h examples/wifi_reader/wifi_commands.h examples/function_template/my_app.h tests/test_support.h
TESTS := $(patsubst tests/%.c,build/host/%,$(wildcard tests/test_*.c))

.PHONY: all test sanitize demo ui wifi-example firmware clean
all: build/host/baconzero
build/host:
	mkdir -p $@
build/host/baconzero: $(CORE) sim/main.c sim/sim_device.c $(HEADERS) | build/host
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) sim/sim_device.c sim/main.c -o $@
build/host/test_%: tests/test_%.c $(CORE) $(EXAMPLE) sim/sim_device.c $(HEADERS) | build/host
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) $(EXAMPLE) sim/sim_device.c $< -o $@
test: $(TESTS) build/host/baconzero
	@set -e; for test in $(TESTS); do echo "Running $$test"; $$test; done
	python3 tests/test_cli.py build/host/baconzero
	python3 tests/test_board_config.py "$(CC)"
sanitize:
	$(MAKE) clean
	$(MAKE) test CFLAGS='-std=c11 -O1 -g -Wall -Wextra -Wpedantic -Wstrict-prototypes -Werror -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer'
demo: build/host/baconzero
	build/host/baconzero --script examples/demo.txt
ui: build/host/baconzero
	build/host/baconzero --ui
build/host/wifi-example: examples/wifi_reader/demo.c $(EXAMPLE) examples/wifi_reader/wifi_commands.h $(CORE) sim/sim_device.c $(HEADERS) | build/host
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CORE) sim/sim_device.c $(EXAMPLE) examples/wifi_reader/demo.c -o $@
wifi-example: build/host/wifi-example
	build/host/wifi-example
firmware:
	python3 tools/build_firmware.py $(FIRMWARE_ARGS)
clean:
	rm -rf build/host
