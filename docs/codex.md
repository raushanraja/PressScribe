# Dictate a prompt into Codex

PressScribe works with Codex through ordinary keyboard input. It does not need a Codex extension or an API key for transcription. The local Parakeet server recognizes speech. DeskHop handles typing. Codex receives the prompt when you submit it, just as it would if you typed it yourself.

## A working session

1. Open your project in Codex and focus the prompt box. Check which computer DeskHop is controlling. Test first in an empty scratch document.
2. **Hold Mic** and say “Review the lid model and tell me where the wires might get pinched.”
3. **Release Mic** and wait for the words to appear. The ESP32-S3 sends audio over Wi-Fi to the local server. NVIDIA Parakeet turns the phrase into text. With the keyboard relay enabled, DeskHop types the result at the cursor.
4. Review names, numbers and file paths. Use **Enter + Down** to delete the previous word in an editor that supports Ctrl+Backspace. Use **Up** and **Down** for normal arrow-key navigation. These key events bypass Parakeet.
5. **Tap Enter** to submit if that is the submit shortcut in your client. Releasing Mic alone does not send the prompt. Keep the target window focused until typing finishes.

Speech recognition runs locally in this setup. Submitting a prompt still sends it to the selected Codex service under that service’s settings. Review the text before submitting anything sensitive.

## What connects to what

| Component | Responsibility |
| --- | --- |
| [PressScribe](../hardware/) | Battery-powered ESP32-S3, microphone, Mic button and three configurable keys |
| [Parakeet Docker server](../software/parakeet/) | Accepts audio on `/ws/stream` and forwards recognized text and separate key events |
| Desktop relay | Accepts HTTP requests at `/deskhop/send` and `/deskhop/key` and translates them into bridge messages |
| [DeskHop ESP32-C3 bridge](https://github.com/raushanraja/deskhop/blob/15c4f741a0214128449b37c2a62b32c8beaff63a/docs/esp32c3-wifi-bridge.md) | Receives the sender’s TCP messages and passes them over UART to the Pico for USB keyboard output |
| Codex | Receives ordinary text and keystrokes in the active prompt box |

The handheld’s ESP32-S3 and DeskHop’s ESP32-C3 are separate boards. See the [bridge firmware](https://github.com/raushanraja/deskhop/tree/15c4f741a0214128449b37c2a62b32c8beaff63a/esp32c3) and [wire protocol](https://github.com/raushanraja/deskhop/blob/15c4f741a0214128449b37c2a62b32c8beaff63a/shared/deskhop_wire.h) on the public bridge branch. The desktop HTTP relay is a separate component. The bridge’s TCP port cannot be used as an HTTP relay URL.

The [offline demo](../software/demo/) and [terminal receiver](../software/receiver/) let you try the controls without sending keystrokes into Codex. They do not control your computer.
