# Build the handheld

![Inside the shell](../docs/images/body_inside.png)

## Parts and orientation

Use the [FreeCAD assembly](cad/MainBodyPhase3.FCStd) as the dimensional reference. The shell measures 54 × 53.6 mm in plan. Match the USB position, antenna end, header spacing and the reset switch positions on the actual PCB. ESP32-S3 boards sharing a marketing name can have different footprints.

- ESP32-S3 Super Mini style board with USB-C, 4 MB flash and 2 MB Quad PSRAM for this firmware profile
- INMP441 I²S breakout, three 7.3 mm navigation switches and a separate mic switch
- Two 1.6 mm carrier boards, insulated leads around 1.1 mm outside diameter, four key caps, two plunger pins and two screws matched to the printed posts
- PLA, a 0.4 mm nozzle and textured PEI for the supplied P1S projects
- Start with USB power. The modeled pouch is 25 × 36 × 9.3 mm. Confirm charge circuitry, polarity, cell protection and clearance independently before using a battery. Never clamp a pouch or route a screw through it.

## Print one part at a time

Use the numbered [P1S projects](print/). Open as a project, verify the selected machine and material, then slice locally. Files contain geometry and settings, no live printer connection. Test pieces use the same geometry as the assembly.

| Files | Purpose |
| --- | --- |
| 09 + 10 with 03 + 04 | Try the ESP32 supports, USB plug, reset travel and catches first. |
| 11 + 12 | Test screw fit, switch strip and the reinforced lid edge. |
| 13 + 14 | Plastic PCB templates for checking dimensions. Use the [DXF outlines](pcb/) at 1:1 in mm for actual carriers. Never solder to PLA. |
| 01 + 02 | Body and reinforced lid. The lid prints outer face down with four openings on layer one. Remove temporary support from the screw ledges. |
| 03 + 04 | BOOT and reset plungers. Insert from inside. |
| 05 | Solid mic key for the **5 mm** switch in CAD. For a **7.3 mm** switch use the [slotted cap trials](mic-key/) instead. |
| 06–08 | Three navigation caps. Install before the switch strip. |

![Reinforced lid in print orientation](../docs/images/lid.png)

Use the original screw type only after testing in the coupon. Head recesses are Ø5 × 2 mm, with 2.50 and 2.51 mm pilot diameters in the body. The nominal distance below the seated head to the blind end is 12 mm. Leave tip clearance. Stop if the thread binds or the sleeve starts to flex.

## Assemble and wire

1. With power disconnected, try the board USB end first. All four supports must land on bare PCB without rocking. The USB opening is 9.5 × 3.6 mm. Verify the plug seats without lifting the PCB. Try both reset plungers with the lid flush.
2. Seat the microphone with its acoustic port facing the grille. Keep adhesive outside the sound path. Fit and release each button with the lid off. For the 7.3 mm switch, the expected pressed length is 6.9–7.0 mm.
3. Connect each switch between its GPIO and common ground. Looking along the controls **from the mic end**, use mic 2, Enter 11, Up 10, Down 9. The harness illustration shows mechanical routing. Use this pin order for electrical connections.
4. Connect INMP441 VDD to 3.3 V, GND and L/R to ground, SCK to 4, WS to 5 and SD to 6. Route short leads along the board edges. Keep wires away from the antenna, button travel, reset pins and screw shoulders.
5. Dry-fit the four catches with the case empty. Three engage the USB edge and one engages a long side. Opposing locating pads reduce side play. With electronics fitted, the lid must seat before either screw goes in. If the wires lift it, shorten or reroute them first.

![Switch wiring plan](../docs/images/switch_wiring.png)
![ESP corner support sections](../docs/images/esp_fit_check.png)

## Rebuild CAD

Use a Python environment that imports FreeCAD, Part, MeshPart and the Draft DXF exporter. Start here in the hardware directory. Run in a clean process with the FreeCAD libraries and Draft modules on PYTHONPATH.

```sh
export STTMIC_ROOT="$PWD/build-cad"
mkdir -p "$STTMIC_ROOT"
python3 cad/scripts/build_phase3_live.py
python3 cad/scripts/verify_phase3.py "$STTMIC_ROOT"
```

The generator produces assembly and coupon documents, STL meshes, plain print-oriented 3MFs and DXFs. The P1S projects also carry slicer settings. Reapply those separately after geometry changes. The checks model nominal geometry and the 5 mm mic switch. Test tolerances with the actual components.
