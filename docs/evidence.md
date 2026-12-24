# Codex evidence pack

This is a retrospective of the prototype and a record of the public packaging work. The eight headings are our mapping of the work to the lifecycle. The public commit history begins with the sanitized export. It does not reproduce the dates or contents of private development sessions.

## 1. Understand

The goal was to dictate into the application already in focus and keep control of the next action. A separate transcription window would still leave the user copying text, returning to the app and reaching for the keyboard to edit or send. The builder put a dedicated microphone button and three programmable controls on one edge of a battery-powered remote.

The working setup used local NVIDIA Parakeet for speech and the DeskHop bridge for keyboard output. We traced the two paths in the original gateway and relay code. The [architecture diagram](images/signal-flow.svg) distinguishes speech recognition from direct key input. One acceptance test was to dictate a phrase, remove its last word with Enter + Down and continue speaking without moving back to the keyboard.

## 2. Define

The builder asked to keep the existing printed body, preserve the mic behaviour and use Enter plus Down. The switches measured 7.3 mm at rest and 6.9–7.0 mm pressed, excluding the carrier. The wire diameter was 1.1 mm. Those measurements constrain the fit more than nominal switch labels.

## 3. Design

Codex helped compare the old and new shells, model board and cable envelopes and lay out independent coupons. Four corner steps support the ESP32. The USB wall locates it. The replacement lid uses four catches, short side locating pads and wider screw sleeves. The three larger changes can be inspected in the [CAD generator](../hardware/cad/scripts/build_phase3_live.py), [support drawing](images/esp_fit_check.png) and [lid preview](images/lid.png).

## 4. Build

The user printed, wired and tested the prototype. Codex edited the mechanical scripts, generated parts and implemented the firmware changes. The [scanner](../software/firmware/main/hw/button_scan.c) consumes both releases after a chord. The [controller](../software/firmware/main/app/app_controller.c) sends one Backspace frame with Ctrl. No repeat is intentional.

## 5. Test

The public CAD regeneration checked 276 assembly pairs, 66 side-test pairs, 55 ESP-test pairs, 22 print meshes and 10 STLs. The public firmware passed 17 host tests including the [gesture tests](../software/firmware/host_tests/test_buttons.c) and both controller variants. The [receiver test](../software/receiver/test_receiver.py) sends one 40 ms silence frame and checks a valid chord and invalid modifier combination. The [browser test](../tools/test_demo.py) covers both press orders.

## 6. Debug

| Observation from the bench | Change and remaining question |
| --- | --- |
| A lid edge lifted and a small part detached. | Print individual projects and start with coupons. [Failed print](images/adhesion-test.jpg) |
| Solder held the PCB above its seat. | Restore four steps and check the USB plug and reset travel with the actual board. |
| A larger sleeve collided at the mic PCB's travel limit. | Trim only the interfering shoulder face and rerun clearance checks. |
| The separate mic key had a longer stem than the CAD assumed. | Keep the 5 mm variant explicit and offer three [slotted cap trials](../hardware/mic-key/). Verify physically. |
| Down did not register on the expected pin. | Move it to GPIO 9 and disable the second LED. Preserve GPIO 2. |

## 7. Release

The original Wi-Fi build was flashed to an ESP32-S3, verified by the flashing tool and queried through the local backend. The builder reported the revised lid worked. The public edition removes local credentials and the original provisioning portal, redacts configuration reports, and supplies a small receiver instead of publishing the private desktop stack. The public image was built separately. No claim is made that this exact release was flashed or that a local speech model was benchmarked. The single-file demo is simulated.

### Follow-up on main

The builder uses the handheld to [dictate prompts into Codex](codex.md). The public [Docker service](../software/parakeet/) extracts just the push-to-talk and key-forwarding path from the original deployment. The branch containing the separate DeskHop Wi-Fi bridge was checked against its public documentation. The desktop HTTP relay is still external.

The Compose configuration validated. Two isolated tests exercised phrase framing, the editing chord, disabled forwarding and timeout handling. In the existing local NeMo runtime, the extracted server loaded Parakeet TDT 0.6B v2 on an NVIDIA GPU and processed one second of synthetic silence offline. This checks GPU inference, not recognition accuracy. A clean image build and end-to-end typing through the new container remain unverified.

## 8. Automate

The [Makefile](../Makefile) runs firmware compilation, host tests, the loopback test and browser checks. CAD verification is separate because it needs FreeCAD. The demo packer embeds its render so a downloaded HTML file needs no network.

## Model and effort record

Codex assisted with code, shell commands, CAD inspection, debugging, tests and packaging. The builder provided measurements, photographs, hardware decisions and physical feedback. The publication session identifies the assistant as GPT-6-based Codex. Exact earlier model IDs, per-turn reasoning settings, token use and costs were not captured in the available project evidence. No effort labels are inferred from task difficulty. For future sessions, record the selected model, effort, reason for selection and observed result at the time of the run.
