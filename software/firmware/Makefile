IDF_PATH ?= $(HOME)/esp/esp-idf
PORT ?= /dev/ttyACM0
BAUD ?= 460800
WIFI_ONLY_BUILD_DIR ?= build-wifi-only

export IDF_PATH

.PHONY: all build build-wifi-only flash flash-wifi-only monitor clean test menuconfig size erase help

all: build

build:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py build'

build-wifi-only:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py -B $(WIFI_ONLY_BUILD_DIR) -DDICTATION_WIFI_ONLY=ON build'

flash:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py -p $(PORT) -b $(BAUD) flash'

flash-wifi-only:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py -B $(WIFI_ONLY_BUILD_DIR) -DDICTATION_WIFI_ONLY=ON -p $(PORT) -b $(BAUD) flash'

monitor:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py -p $(PORT) monitor'

flash-monitor: flash monitor

test:
	./scripts/run_host_tests.sh

clean:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py fullclean'
	rm -rf host_tests/build sdkconfig $(WIFI_ONLY_BUILD_DIR)

menuconfig:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py menuconfig'

size:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py size'

erase:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py -p $(PORT) erase-flash'

set-target:
	bash -c 'source $(IDF_PATH)/export.sh >/dev/null 2>&1 && idf.py set-target esp32s3'

help:
	@echo "ESP32 Dictation Keyboard — Makefile targets"
	@echo ""
	@echo "  build          Build firmware (default)"
	@echo "  build-wifi-only Build firmware without BLE HID (WiFi-only)"
	@echo "  flash          Flash to device on PORT (default $(PORT))"
	@echo "  flash-wifi-only Flash the WiFi-only build to device on PORT"
	@echo "  monitor        Serial monitor on PORT"
	@echo "  flash-monitor  Flash then open monitor"
	@echo "  test           Run host-side unit tests (no hardware)"
	@echo "  clean          Full clean (build + host_tests)"
	@echo "  menuconfig     Open IDF menuconfig"
	@echo "  size           Show binary size breakdown"
	@echo "  erase          Erase entire flash"
	@echo "  set-target     Set target to esp32s3"
	@echo ""
	@echo "Variables:"
	@echo "  PORT=/dev/ttyACM0   Serial port"
	@echo "  BAUD=460800         Flash baud rate"
	@echo "  IDF_PATH=~/esp/esp-idf"
