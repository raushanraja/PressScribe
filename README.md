# PressScribe

**A battery-powered voice keyboard for the app you’re already using.**

Hold the large mic button and speak. Release it, and the words appear where your cursor is. Three keys under the same thumb let you move through text, correct a word, or press Enter without reaching for the keyboard.

[![Watch the PressScribe handheld demo](docs/images/demo-cover.jpg)](https://github.com/raushanraja/PressScribe/releases/download/v1.0.0/PressScribe-Demo.mp4)

**[Watch the 1 min 43 sec hardware demo](https://github.com/raushanraja/PressScribe/releases/download/v1.0.0/PressScribe-Demo.mp4)** · Two spoken phrases appear in Codex. I press Enter on the device to send them.

## What I built

I used Codex to design the enclosure in FreeCAD, generate printable parts and revise the ESP32-S3 firmware. I printed and fitted the parts, wired the microphone, battery and four switches, and tested the handheld. A lifted lid edge, blocked USB-C port and broken screw sleeve all led to design changes.

My existing Parakeet server and DeskHop bridge handle transcription and typing. I’ve included their connection details and a minimal server example as references for anyone rebuilding the handheld.

<p align="center">
  <img src="docs/images/side_buttons.png" width="44%" alt="PressScribe from the control side. A larger red mic button sits beside three orange keyboard controls.">
  <img src="docs/images/exploded.png" width="44%" alt="Exploded view showing the battery and ESP32-S3 under the removable lid.">
</p>

<p align="center"><a href="hardware/">Build the handheld</a> · <a href="software/">Firmware</a> · <a href="software/parakeet/">Parakeet in Docker</a> · <a href="#try-it-without-hardware">Try the demo</a> · <a href="docs/evidence.md">Codex evidence</a></p>

## How I use it with Codex

I keep the cursor in the Codex prompt box, hold Mic and say **“Review the lid model and tell me where the wires might get pinched.”** When I release the button, Parakeet transcribes the prompt on my computer and DeskHop types it into Codex. I can correct the text before I press Enter to submit it.

[Follow the Codex walkthrough](docs/codex.md) · [See the DeskHop Wi-Fi bridge](https://github.com/raushanraja/deskhop/blob/15c4f741a0214128449b37c2a62b32c8beaff63a/docs/esp32c3-wifi-bridge.md)

## A message from start to send

Imagine the cursor is already in a chat window.

1. **Hold Mic** and say “I’ll be there at five”
2. **Release Mic.** The computer transcribes the audio locally and types the message into the chat box. You can read it before sending.
3. **Change your mind?** Press **Enter + Down** together to delete the last word, then dictate “six” instead.
4. **Tap Enter** when you’re ready. In an editor, that same key starts a new line.

The important part is where the text lands. The app receives ordinary keyboard input, so it doesn’t need its own dictation feature or a PressScribe extension.

## How it works

![Audio travels over Wi-Fi to NVIDIA Parakeet. Key presses go directly to DeskHop. Both paths deliver keyboard input to the focused application.](docs/images/signal-flow.svg)

**In your hand** — An ESP32-S3, an INMP441 digital microphone, a battery and four switches fit inside a 54 × 53.6 mm printed enclosure. Holding Mic starts capture on the handheld. It streams audio over Wi-Fi to the computer.

**On the computer** — A local server runs NVIDIA Parakeet TDT 0.6B v2 on the GPU. When you release Mic, the server transcribes the recorded phrase and passes the text to the DeskHop keyboard bridge. The bridge types it into the focused window. The working setup keeps speech recognition on the local network.

**Under your thumb** — Enter, Up and Down travel over the same Wi-Fi connection as keyboard events. They skip speech recognition, so you can use them even when you aren’t dictating.

### Run it on your computer

The [minimal Parakeet Docker backend](software/parakeet/) accepts the ESP32 stream and returns local transcripts. To type into Codex or another app, connect an HTTP keyboard relay and the [DeskHop bridge](docs/codex.md#what-connects-to-what). Keyboard forwarding is off by default. The relay, bridge firmware and model weights are separate.

For a hardware check without an NVIDIA GPU, the [terminal receiver](software/receiver/) displays key events and audio duration. It can also use a local whisper.cpp model.

## Four buttons, nine configurable gestures

The red button stays dedicated to speech. Each orange key has a tap, double-tap and hold action. These are the defaults, starting from the mic end.

| Physical order | GPIO | Tap | Double-tap | Hold |
| --- | ---: | --- | --- | --- |
| 🔴 Mic | 2 | Press to start, release to finish | Two short recordings | Keep recording while held |
| 🟠 Enter | 11 | Enter | Escape | Space |
| 🟠 Up | 10 | ↑ | Page Up | Home |
| 🟠 Down | 9 | ↓ | Page Down | End |

**Enter + Down** sends Ctrl+Backspace once. Press the two keys within 150 ms in either order and let them overlap. Holding them together won’t keep deleting. Word boundaries depend on the receiving app. Three rapid mic releases restart the device.

For example, you can change double-tap Enter to Backspace for single-character corrections while keeping the two-key shortcut for whole words. [See the mapping example and supported actions](software/README.md#remap-a-key).

## Try it without hardware

Download **PressScribe.html** from the latest GitHub Release and open it locally. Click **Enter + Down**, or press **J + L** together outside the text box. Click **Mic** to insert sample text. This offline simulation demonstrates the controls without accessing a microphone or sending anything over the network.

[Open the demo source](software/demo/) or run `make demo` to build the single-file version.

<details>
<summary>Preview the offline demo</summary>

![Offline demo with editable scratchpad](docs/images/demo.png)

</details>

## From prototype to a working enclosure

| Printed switch carrier | Early print with a lifted lid edge |
| --- | --- |
| <img src="docs/images/switch-prototype.jpg" width="300" alt="Three physical switches installed in an early white shell"> | <img src="docs/images/adhesion-test.jpg" width="400" alt="Lid edge separating from the textured print bed"> |
| Measuring the switch separately from its carrier revealed why the caps were binding. | A failed small part could spoil the rest of a full plate. The print set now separates the parts. |

Four corner supports lift the ESP32 above its solder joints so the USB-C plug can seat. The microphone faces a grille in the body. Four catches and two reinforced screw sleeves hold the lid against the existing shell. The [build guide](hardware/) includes wiring, switch variants, test sections and [individual P1S projects](hardware/print/).

## Verify the build

With the [software prerequisites](software/) and Chromium installed, run `make check` to build the Wi-Fi firmware, run the C and WebSocket tests and exercise the demo. [FreeCAD checks](hardware/README.md#rebuild-cad) cover the enclosure separately. Neither command starts a print or flashes a device.

Read the [Codex evidence pack](docs/evidence.md) for design decisions, failures and test results, and [AGENTS.md](AGENTS.md) for contributor guidance.
