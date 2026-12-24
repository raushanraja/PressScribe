# PressScribe

**A pocket-sized dictation remote you can correct a word with.** Hold the red mic key to speak. Release it to finish a phrase. Press Enter and Down together to take back the last word without reaching for a keyboard.

[Offline demo source](software/demo/) · [Build the hardware](hardware/) · [Run the firmware and receiver](software/) · [Codex evidence pack](docs/evidence.md)

![PressScribe with three navigation keys and a dedicated mic button](docs/images/demo.png)

## Try it in 30 seconds

Download **PressScribe.html** from the latest GitHub Release, open it locally, and click **Enter + Down**. “Hello beautiful world” becomes “Hello beautiful ”. Reset the text and try J and L together outside the editor. Mic inserts a sample phrase. The demo uses no microphone, account, network or installation. From a checkout, open [software/demo/index.html](software/demo/index.html) in a browser or run `make demo` to bundle it.

## What the device does

An ESP32-S3 reads an INMP441 microphone and four switches. It sends speech frames and key events over the same Wi-Fi WebSocket. The desktop side decides where the transcript and keys go.

| From the mic end | GPIO | Tap | Double | Hold |
| --- | ---: | --- | --- | --- |
| Mic | 2 | Press starts capture | Two push-to-talk cycles | Speak until release |
| Enter | 11 | Enter | Escape | Space |
| Up | 10 | ↑ | Page Up | Home |
| Down | 9 | ↓ | Page Down | End |

**Enter + Down** within 150 ms sends Ctrl+Backspace once. Either press order works. Both switches must overlap. The host editor decides word boundaries. The shortcut is intended for Linux and Windows. Three quick mic releases restart the device.

The original prototype used a desktop keyboard relay. The included [reference receiver](software/receiver/) lets you inspect the messages safely in a terminal and optionally transcribe with your own local whisper.cpp model. It does not inject keys into your operating system. The [offline demo](software/demo/) shows editing behaviour without a board.

## Inside the print

| Assembly | Body | Reinforced lid |
| --- | --- | --- |
| ![Exploded enclosure](docs/images/exploded.png) | ![Mic grille, PCB steps and switch supports](docs/images/body_inside.png) | ![Lid interior with round sleeves](docs/images/lid.png) |

The final lid fits the existing body. The screw sleeves are wider, the openings start on layer one and the catches engage more deeply. Fit coupons let you check the USB port, reset travel and screws before spending material on a complete shell. Use [the individual P1S files](hardware/print/) and measure the mic switch before choosing its cap.

| First switch fit | A failed print that changed the workflow |
| --- | --- |
| <img src="docs/images/switch-prototype.jpg" width="320" alt="Three real switches seated on an early carrier"> | <img src="docs/images/adhesion-test.jpg" width="420" alt="Warped edge and detached small features on the textured build plate"> |
| The switch measurement excludes its carrier. | Print the large flat pieces and tiny parts separately. |

## Reproduce the checks

- [Hardware](hardware/README.md) contains the bill of materials, wiring, print order and FreeCAD checks.
- [Software](software/README.md) explains ESP-IDF 6.0, private settings, the receiver and protocol.
- With the software prerequisites and Chromium installed, run `make check` at the repository root. It builds the Wi-Fi target, runs the C and WebSocket tests, and checks the standalone demo. It never flashes or prints.
- [AGENTS.md](AGENTS.md) covers contribution boundaries. [Evidence](docs/evidence.md) distinguishes prototype results, release tests and work still requiring a physical check.

Use a trusted LAN. Do not publish configured binaries, recordings or private settings. Start with USB power and dry-fit the enclosure before adding a cell.
