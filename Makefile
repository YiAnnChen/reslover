BUILD_DIR = build
TARGET := STM32F446RE
BUILD_TYPE := Debug
FIRMWARE := $(BUILD_DIR)/easyresolver.elf

all:
	mkdir -p $(BUILD_DIR)
	- ./run_clang-format.sh 2> /dev/null &
	cd $(BUILD_DIR) && cmake .. -GNinja -DCMAKE_BUILD_TYPE=$(BUILD_TYPE) \
		-DCMAKE_TOOLCHAIN_FILE=$(CURDIR)/cmake/gcc-arm-none-eabi.cmake
	cd $(BUILD_DIR) && ninja
	@-mv $(BUILD_DIR)/compile_commands.json .

clean:
	rm -rf $(BUILD_DIR)

flash:
	@-pyocd flash -t $(TARGET) $(FIRMWARE)

monitor:
	@rtt_addr=$$(arm-none-eabi-nm --defined-only "$(FIRMWARE)" | awk '{ sub(/\r$$/, "") } $$3 == "_SEGGER_RTT" { print "0x" $$1 }'); \
	if [ -z "$$rtt_addr" ]; then \
		printf '%s\n' 'RTT symbol not found. Build the firmware with make first.' >&2; \
		exit 1; \
	fi; \
	pyocd rtt -t $(TARGET) -a "$$rtt_addr"

debug:
	@-pyocd gdbserver -t $(TARGET) --persist

.PHONY: all clean flash monitor
