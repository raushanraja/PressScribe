# Bring up the device

## Working system and public receiver

The working handheld sends two kinds of input over one connection. The receiving computer runs the speech model and handles keyboard output. The ESP32-S3 captures audio and detects gestures.

![PressScribe system diagram](../docs/images/signal-flow.svg)

| Input | Working Parakeet and DeskHop setup | Included reference receiver |
| --- | --- | --- |
| Hold and release Mic | The gateway buffers 16 kHz mono audio for the utterance. NVIDIA NeMo runs `nvidia/parakeet-tdt-0.6b-v2` locally. The gateway returns a final transcript and forwards nonempty text to `/deskhop/send`. | Reports audio duration by default. With a local whisper.cpp model, it prints the transcript and returns a final frame. |
| Navigation or editing | The gateway forwards a named key and modifiers to `/deskhop/key`. With the sender enabled, DeskHop delivers keyboard input to the focused app. | Prints the key and acknowledges accepted frames. It never changes the active app. |

Choose the [minimal Parakeet Docker service](parakeet/) for local GPU transcription or the reference receiver below for terminal testing. Run only one on port 8790. Model weights, the desktop HTTP relay and the [DeskHop hardware](../docs/codex.md) are separate. A compatible integration should handle the [wire protocol](#from-a-press-to-a-transcript) and keep text output opt-in. Wait for the transcript to appear before sending Enter. The application that has focus when input arrives will receive it.

## Remap a key

Each physical control accepts `single`, `double` and `long`. A compatible server can send this partial configuration to the device on its existing WebSocket connection to change just the Enter key’s double tap:

```json
{"type":"config_set","config":{"buttons":{"11":{"double":"backspace"}}}}
```

Send the same message with `escape` to restore the default. Neither included server sends configuration commands. For a fresh build you can also change the defaults in [config.c](firmware/main/app/config.c). Saved settings override those defaults.

Supported actions are `up`, `down`, `left`, `right`, `enter`, `escape`, `tab`, `space`, `backspace`, `delete`, `home`, `end`, `page_up`, `page_down` and `none`. Other actions require firmware or receiver changes. The mic edges and the Enter + Down chord are independent of these mappings.

## Run the reference receiver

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
