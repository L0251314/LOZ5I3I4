# LOZ5I3I4 for RadioMaster TX16S MK3

**RC3 is an experimental bench release. Remove all propellers. Do not fly.** No physical start-up, RF timing, wireless write, failsafe or recovery validation has been completed for this release. Only `tx16smk3` is in scope. Never install this build on a TX16S MKII or a different radio.

This independent EdgeTX 2.12.6 derivative has a Chinese touch interface, FPV model and telemetry views, a tool shelf, and a built-in Betaflight MSP client. The standard EdgeTX desktop is still available. Short-press TELE for the client. Tap the bottom return button on the stock desktop or hold TELE to return.

## Pick a file

- [Windows x64 simulator and local guides](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-Windows-x64.zip). Extract the entire ZIP. Run the executable inside Windows. No radio or receiver is needed. The flight controller and telemetry are synthetic. F1 opens Betaflight, F3 opens System, F8 simulates a lost or restored link and Esc goes back.
- [Prebuilt experimental UF2](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-EXPERIMENTAL.uf2). No compilation required. Read the precautions below before writing anything to a radio.
- [Complete corresponding source, tests, build scripts and licenses](https://github.com/L0251314/LOZ5I3I4/releases/download/v0.5.0-rc3/LOZ5I3I4-MK3-RC3-Source.zip) · [Checksums](../RELEASE-SHA256SUMS.txt) · [Build instructions](../BUILD.md) · [Notices](../NOTICE.md).

## Before you test

The full UF2 overwrites both the application and bootloader. Disconnect the aircraft, remove every propeller and back up the radio, model files, calibration, original firmware and flight controller configuration separately. Confirm the board ID, size and checksum and have a tested recovery method. Follow the [EdgeTX H7 update guide](https://manual.edgetx.org/installing-and-updating-edgetx/updating-your-stm32h7-radio) and the [project guide in Chinese](真机测试与恢复.md). Copying the UF2 to the bootloader drive starts the update immediately. Wait for the radio to confirm completion, then eject safely.

The client needs compatible bidirectional MSP forwarding over the internal CRSF link. A telemetry signal alone does not confirm support. Some fields are deliberately restricted or read-only. The supported host test cases cover MSP API 1.45 through 1.49. They cannot establish blanket compatibility or safe operation. Temporary writes may take effect immediately. A later save can persist the entire configuration. If a write is interrupted or readback differs, stop, remain disarmed and verify with a wired configurator before making further changes.

Community project. No endorsement by the upstream projects or hardware manufacturer. Please keep private model, binding and location data out of public reports.
