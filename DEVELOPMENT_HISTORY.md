# Development history

Current checkpoint: editor v20, research stage 137. Next: stage 138, category resources and runtime motion classification.

The editor targets raw 16 KiB WCW Backstage Assault saves. Research covers CRC16, unlock masks, CAW records, appearance, attributes and move assignments. v20 extends move-set transfer to 310 bytes while retaining legacy 308-byte import compatibility. GUI and in-game validation remain pending.

This repository is separate from WCW-Backstage-Assault-RECOMP. Historical artifacts are to be imported from the original development checkpoints; this summary is not a substitute for those files.

## v20 Windows build infrastructure

Added Windows x64 GitHub Actions workflow, Python 3.12, PyInstaller 6.12.0, embedded resources, synthetic regression tests and packaged executable self-test. Windows and source ZIP artifacts are generated on successful runs. First CI result and interactive GUI/game validation pending. No v21 gameplay editing changes included.

## Stage 139

Verified defender animation exclusion against original FLUFF.OVR and motion descriptors: 258 unflagged candidates, 148 excluded defender IDs. Additional lookup rejection and controller slot mapping remain pending. See research/stage139/RESEARCH.md.
