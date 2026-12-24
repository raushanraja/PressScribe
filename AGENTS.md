# Working on PressScribe

This is a hardware project with a Wi-Fi firmware, an optional local receiver and a browser simulation. Keep the boundaries visible in documentation and tests.

## Start here

- Read the root README and the guide for the area being changed.
- For mechanical work, edit the generator in hardware/cad/scripts. Rebuild under a fresh STTMIC_ROOT. Run verify_phase3.py against that directory. Preserve fit with existing bodies unless explicitly asked to break compatibility. Keep the actual switch variant visible.
- For firmware, work under software/firmware. Preserve immediate mic edges, GPIO 9 as input, the 150 ms chord window and the Wi-Fi power setting unless the task changes them. Run the host tests and Wi-Fi build. Never auto-flash.
- Keep the receiver loopback-only by default. Test with synthetic silence and no system keyboard injection. Never send audio off the machine without the operator's explicit choice.
- The demo is an interaction model. Run make test-demo after edits. Do not pass simulated results off as hardware measurements.
- Use the root Makefile for repeatable checks. Record tool versions, measurements, failed attempts and remaining uncertainties in docs/evidence.md. Never invent model IDs, effort levels or results.

## Publication

Keep local_settings.h, credentials, configured binaries, build directories, logs, recordings, device addresses and personal metadata out of Git. Inspect nested CAD/3MF archives and image metadata before publication. Use synthetic fixtures. Do not copy private repository history. Check git diff --cached --check and review the staged file list. Never start a print, push a release or submit a challenge form without authorization.
