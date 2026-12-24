# Bring up the device

## Receiver first

From this directory use Python 3.11 or later. The reference receiver accepts push-to-talk and key frames. Its default is a loopback-only bench test. Use an isolated, trusted LAN for the physical prototype. The audio and events use plain WebSockets without authentication. Never expose this port to the internet.

```sh
python3 -m venv .venv
. .venv/bin/activate
pip install -r receiver/requirements.txt
(cd receiver && python -m unittest)
python receiver/receiver.py --bind YOUR_COMPUTER_LAN_IP
```

Without a model, the receiver reports duration and prints key names. To transcribe, install whisper.cpp with the `whisper-cli` executable in PATH and supply your own local model:

```sh
python receiver/receiver.py --bind YOUR_COMPUTER_LAN_IP --model /path/to/ggml-base.en.bin
```

The receiver writes a temporary mono WAV for the CLI, removes it on normal completion and prints the result in your terminal. It never types into other applications. Keep terminal scrollback private. The original prototype used a separate desktop relay for keyboard output. Here an acknowledgement means the receiver accepted a key. A desktop integration would need to map it to a focused application.

## Firmware

Use ESP-IDF 6.0 with ESP32-S3 tools. The Makefile defaults to an installation under `~/esp/esp-idf`. Set IDF_PATH for another installation. Start with a fresh board or check saved NVS settings first. Stored configuration takes priority over the local header.

```sh
cd firmware
cp main/app/settings.example.h main/app/local_settings.h
# Edit the ignored local header with your 2.4 GHz SSID, password and server.
# The server format is http://YOUR_COMPUTER_LAN_IP:8790 without a path.
make build-wifi-only
./scripts/run_host_tests.sh
# Replace the example port with your ESP32-S3 after checking the device.
make flash-wifi-only PORT=/dev/ttyACM0
```

Build output contains your settings. Never distribute configured binaries or logs. The template alone builds an unconfigured image. No open Wi-Fi setup access point is started. Firmware defaults to push-to-talk. The optional BLE sources are retained for reference. Use the explicit Wi-Fi targets above.

## From a press to a transcript

1. The firmware debounces the mic and emits a session start and an utterance start. I²S samples arrive at 16 kHz. Binary WebSocket frames contain 1,280 bytes of little-endian signed mono PCM each, or 40 ms.
2. Release sends an utterance end and a session stop. The receiver returns a JSON final frame. The ESP32 returns to idle after processing. VAD requires a different receiver.
3. Navigation uses the same connection at `/ws/stream`. Enter + Down is a single frame like `{"type":"key","id":7,"key":"backspace","modifiers":["ctrl"]}`. Only the first combined press fires. Disconnected presses are dropped.
4. The firmware waits 300 ms to distinguish a single tap from a double tap. A hold fires once at 700 ms. The mic uses edges directly. Three rapid mic releases request a restart.

The firmware still supports configuration commands from the connected server. Use only a server you trust. Configuration reports omit both Wi-Fi fields. Host tests use template settings even when a private header exists. For a host-only run, supply `./scripts/run_host_tests.sh -DCJSON_DIR=/path/to/cJSON` with cJSON.c and cJSON.h available.
