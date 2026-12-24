# PressScribe · Codex evidence pack

**I built a battery-powered voice keyboard that fits in one hand.** I wanted to dictate a prompt, fix a word and send it without reaching for my keyboard. The result is an ESP32-S3 handheld with a microphone, a dedicated push-to-talk button and three programmable keys.

[Watch the physical device dictate and send a Codex prompt](https://github.com/raushanraja/PressScribe/releases/download/v1.0.0/PressScribe-Demo.mp4) · [Inspect the hardware](https://github.com/raushanraja/PressScribe/tree/main/hardware/) · [Read the firmware](https://github.com/raushanraja/PressScribe/tree/main/software/firmware/)

**What I built with Codex.** I used Codex to design the enclosure in FreeCAD, generate the 3D files and fit tests, and update the ESP32-S3 firmware. I printed the parts, measured the fit, wired the microphone, battery and switches to the board, and tested the assembled device. I brought photos and measurements back to Codex to revise the parts that failed.

**Existing setup.** I already had a local NVIDIA Parakeet transcription server and a DeskHop keyboard bridge. They explain how speech and button events reach the computer. Their development, tests and model usage are outside this submission. The [connection guide](https://github.com/raushanraja/PressScribe/blob/main/docs/codex.md) and [minimal Docker example](https://github.com/raushanraja/PressScribe/tree/main/software/parakeet/) are included for reference.

## December build log

The Phase 3 handheld was already in development by **15 December 2026**. The earlier two-piece enclosure served as a reference when the printed board supports and screws needed another pass. Dates use India Standard Time. The short CAD revision IDs below come from the original design history, which predates the public export.

| Date | What changed | Evidence |
| --- | --- | --- |
| 15 Dec | Laid out the compact shell and side switches, added the switch carrier and flush reset plungers, then exported an exploded view and individual print files. | CAD `15134ed`, `ef1450f`, `e64ded8`, `2a3ea59`, `46efedb` |
| 17 Dec | Resized the pocket for the ESP32-S3 SuperMini and rotated it to face the USB opening. Corrected the microphone port and switch pin layout, increased key spacing from 6.5 to 9 mm and closed the screw pilots at the outer face. | CAD `760ebb4`, `95284a0`, `677a7e1`, `6602ab7`, `2812e47` |
| 24 Dec, morning | Moved the microphone behind the body grille, separated it from the ESP32, reinforced the carrier and made a side-button test section. A fourth button freed all three original keys for keyboard controls. | CAD `e737377`, `8bde084`, `7430c80`, `acbba22` |
| 24 Dec, afternoon | A failed plate and a misaligned USB port led to separate print jobs and four PCB supports. The measured switches and wires drove a new carrier layout. | CAD `112d035`, `1c97f56` and [fit check](https://github.com/raushanraja/PressScribe/blob/main/docs/images/esp_fit_check.png) |
| 24 Dec, evening | Tested button events over Wi-Fi, remapped Down after a missed input and investigated unstable connectivity. Crowded wiring and a broken screw sleeve prompted a lid-only revision. | [Firmware](https://github.com/raushanraja/PressScribe/tree/main/software/firmware/) and [replacement lid](https://github.com/raushanraja/PressScribe/blob/main/docs/images/lid.png) |
| 25 Dec | Confirmed the revised lid fit, added Enter + Down for deleting a word, and prepared public firmware and CAD files with a browser demo. | CAD `9b663cd`, [button tests](https://github.com/raushanraja/PressScribe/blob/main/software/firmware/host_tests/test_buttons.c) and [demo checks](https://github.com/raushanraja/PressScribe/blob/main/tools/test_demo.py) |

## 1. Understand

I could already turn speech into text on my computer. The awkward part was moving between the microphone, the transcription window and the keyboard. I wanted one hand to control both recording and editing while the cursor stayed in the target app.

## 2. Plan

I reserved GPIO 2 for the microphone switch and kept the other three keys programmable. For the enclosure I needed a clear audio path, room under the ESP32 for solder joints, and enough travel for each switch to click and return. A switch measured 7.3 mm released and 6.9–7.0 mm pressed, excluding its carrier. The wires measured 1.1 mm across.

## 3. Build

Codex helped compare the old and new shells, model board and cable envelopes and lay out independent coupons. Four corner steps support the ESP32. The USB wall locates it. The replacement lid uses four catches, short side locating pads and wider screw sleeves. The three larger changes can be inspected in the [CAD generator](https://github.com/raushanraja/PressScribe/blob/main/hardware/cad/scripts/build_phase3_live.py), [support drawing](https://github.com/raushanraja/PressScribe/blob/main/docs/images/esp_fit_check.png) and [lid preview](https://github.com/raushanraja/PressScribe/blob/main/docs/images/lid.png).

I connected the four switches and microphone to the ESP32-S3 and fitted the battery. Codex updated the [button scanner](https://github.com/raushanraja/PressScribe/blob/main/software/firmware/main/hw/button_scan.c) to recognize Enter + Down in either order and consume both releases. The [controller](https://github.com/raushanraja/PressScribe/blob/main/software/firmware/main/app/app_controller.c) sends Ctrl+Backspace once, so releasing the keys cannot accidentally submit the prompt.

## 4. Test

The public CAD regeneration checked 276 assembly pairs, 66 side-test pairs, 55 ESP-test pairs, 22 print meshes and 10 STLs. The public firmware passed 17 host tests including the [gesture tests](https://github.com/raushanraja/PressScribe/blob/main/software/firmware/host_tests/test_buttons.c) and both controller variants. The [receiver test](https://github.com/raushanraja/PressScribe/blob/main/software/receiver/test_receiver.py) sends one 40 ms silence frame and checks a valid chord and invalid modifier combination. The [browser test](https://github.com/raushanraja/PressScribe/blob/main/tools/test_demo.py) covers both press orders.

**Physical demonstration.** The recording shows me dictating two phrases into the same Codex prompt and pressing Enter on the handheld. The 3D sequence uses the enclosure CAD and simplified component shapes. The live demo runs continuously, with zooms on the prompt and the surrounding conversation blurred. The automated chord checks are separate from this demonstration.

## 5. Review

| Observation from the bench | Change and remaining question |
| --- | --- |
| A lid edge lifted and a small part detached. | Print individual projects and start with coupons. [Failed print](https://github.com/raushanraja/PressScribe/blob/main/docs/images/adhesion-test.jpg) |
| Solder held the PCB above its seat. | Restore four steps and check the USB plug and reset travel with the actual board. |
| A larger sleeve collided at the mic PCB's travel limit. | Trim only the interfering shoulder face and rerun clearance checks. |
| The separate mic key had a longer stem than the CAD assumed. | Keep the 5 mm variant explicit and offer three [slotted cap trials](https://github.com/raushanraja/PressScribe/tree/main/hardware/mic-key/). Verify physically. |
| Down did not register on the expected pin. | Move it to GPIO 9 and disable the second LED. Preserve GPIO 2. |

## 6. Document

I published the [wiring and assembly guide](https://github.com/raushanraja/PressScribe/tree/main/hardware/), [individual print jobs](https://github.com/raushanraja/PressScribe/tree/main/hardware/print/), [firmware setup](https://github.com/raushanraja/PressScribe/tree/main/software/) and [Codex walkthrough](https://github.com/raushanraja/PressScribe/blob/main/docs/codex.md). The [exploded view](https://github.com/raushanraja/PressScribe/blob/main/docs/images/exploded.png) shows where the boards and battery fit. The build log preserves the reasons for each revision.

## 7. Ship

I flashed and tested the Wi-Fi firmware on my own ESP32-S3 and confirmed that the replacement lid fit. I built the public firmware separately with private configuration removed. The recording shows my configured device. The [offline release](https://github.com/raushanraja/PressScribe/releases/tag/v1.0.0) simulates the controls with sample text so reviewers can try them without hardware.

## 8. Automate

The [Makefile](https://github.com/raushanraja/PressScribe/blob/main/Makefile) runs firmware compilation, host tests, the loopback test and browser checks. CAD verification is separate because it needs FreeCAD. The demo packer embeds its render so a downloaded HTML file needs no network.

## Model and effort record

The dates below describe the available Codex turn records. The design history above documents earlier work independently.

| December 2026 | Recorded model | Effort | Work verified in the project session |
| --- | --- | --- | --- |
| 15 and 17 | Unverified | Unverified | CAD revisions establish the work. No corresponding per-turn settings were verified. |
| 24 | `gpt-6.3-astra` | Medium | Microphone grille, carrier reinforcement, ESP32 fit, button mapping and Wi-Fi troubleshooting. Both enclosure review tasks recorded the same settings. |
| 25 | `gpt-6.3-astra` | Medium | Enter + Down, firmware flashing, packaging the handheld and preparing the demo. |

I used the same recorded effort for the mechanical review and firmware work. Measurements, print failures and physical button tests guided the revisions. I have no verified project-only token total. I excluded unrelated sessions, private conversations, credentials and device addresses.
