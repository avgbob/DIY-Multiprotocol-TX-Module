# F35 XN297 causality audit

Date: 2026-12-10

## Scope

This audit compares the exact Review 2 image at `3538f18c9a0719b84e1b636ce8c249c7f86520ca` with the responsive legacy hybrid used by Actions run `48570502090`. The hybrid starts from Review 2 and restores only `XN297_EMU.ino`, `iface_xn297.h`, and `XN297Dump_nrf24l01.ino` from `cac628697a4935f563d587900c8ae41d4c31b6e6`.

No production baseline was changed and no RF capture was required.

## Compiled evidence

An isolated Actions workflow rebuilt both images with Arduino CLI 0.32.2, Multi 4-in-1 STM32F1 core 1.3.1, board `multi4in1:STM32F1:multistm32f103cb:debug_option=none`, AIR, serial, AETR, and the same configuration edits used by the previous diagnostic build.

Run: https://github.com/avgbob/DIY-Multiprotocol-TX-Module/actions/runs/48633876003

The artifacts contain the binary, ELF, source-mixed ARM disassembly, build info, source commit, XN297 provenance, and checksums. The Arduino platform does not expose a linker-map flag through this CLI invocation. Attempts to inject one either split the `-Wl` option or caused the linker to treat the response file as a script. ELF and disassembly export succeeded. A linker map remains unavailable from this exact build.

## Instruction-path measurements

| Path | Review 2 current | Legacy hybrid |
|---|---:|---:|
| Enhanced TX body | 420 bytes, 146 decoded instructions, 52-byte local frame | 572 bytes, 213 decoded instructions, 68-byte local frame |
| Enhanced RX body | 248 bytes, 85 decoded instructions | 340 bytes, 122 decoded instructions |
| F35 callback | 1,304 bytes, 492 decoded instructions | 1,304 bytes, 492 decoded instructions |
| Firmware binary | 117,524 bytes | 118,128 bytes |

The current TX and RX paths use the computed whitening state and incremental CRC. The legacy paths use tables and a second CRC pass. Under this compiler and target, the current paths are smaller and have fewer static instructions. The results do not support a CPU-cost regression in enhanced TX or RX.

## RF and scheduler result

The RF register writes, CE transitions, F35 callback body, polling constants, and callback deadlines are unchanged between the two images. The difference is confined to the restored XN297 files and the resulting code layout and addresses. Identical callback size means the scheduler itself cannot explain the difference.

## Malformed and unexpected RX behavior

Both decoders trust the received PCF length before copying into the caller buffer. A PCF length greater than 32 is rejected. A PCF length from the requested length through 32 is not rejected before the decode loop. The loop can therefore write more bytes than the caller requested and can read beyond the bytes fetched into the local 32-byte buffer. This is an existing shared XN297 vulnerability, not a demonstrated current-only regression.

The current decoder additionally advances the global whitening state while decoding. Every normal TX, RX, and address setup reinitializes that state. No ISR in the reviewed path calls XN297 between these operations, so persistent LFSR contamination was not demonstrated. CRC remains a shared global in both implementations and is reinitialized at each XN297 operation.

For F35, the flight telemetry caller requests one output byte and rejects any return other than one. A malformed packet can still make the decoder do excess work or corrupt the caller buffer before that check. The smallest defensive change is to reject `pcf_size > len` before the payload loop and to ensure the receive buffer width is bounded by the actual fetched length.

## Telemetry and UART interaction

`TelemetryUpdate()`, `Update_All()`, and the F35 callback have the same compiled instruction counts in both images. The transmitter disable-telemetry bit gates the module's telemetry reporting path. It does not disable F35 radio RX or the local `RX_DR` check.

The partial improvement when transmitter telemetry is disabled therefore supports scheduler/UART contention or stale-input effects, but it does not identify XN297 encoding as the cause. The main loop services serial input and telemetry while preserving callback deadlines. UART receive interrupts continue to run during RF work. Telemetry transmit buffering and TX-empty interrupts can change how often `Update_All()` runs and when fresh channel data is copied into the control packet. This is the highest-ranked supported explanation outside the radio state machine.

## Ranked hypotheses

1. **UART/telemetry scheduling or input-age contention.** Supported by the controlled partial improvement when reporting is disabled. The exact current and hybrid builds leave this path present, so a timing counter is required to prove it.
2. **Unexpected receiver telemetry packet length or malformed-packet handling.** Technically plausible because both decoders trust PCF length and F35 asks for a one-byte response. No malformed packet has been demonstrated in the regression.
3. **Code-layout or interrupt-boundary effect.** Possible because the only controlled binary difference changes flash addresses and alignment. The current XN297 routines are smaller, so a simple “more instructions” explanation is unsupported.
4. **Current enhanced TX or RX arithmetic is intrinsically slower.** Disfavored by the compiled instruction and stack measurements.
5. **CRC/whitening state leaking across callbacks.** Disfavored because both normal paths reinitialize state and no nested XN297 call was found.

## Smallest isolation matrix

1. Build current XN297 with only the legacy enhanced TX body.
2. Build current XN297 with only the legacy enhanced RX body.
3. Build current XN297 with F35 RF RX and decoder active but telemetry reporting suppressed.
4. Add RAM counters for callback lateness, TX-mode-to-FIFO time, RX-entry time, TX completion poll count, RX decode return code, and age of the last serial frame. Return one summary frame on demand through the existing telemetry path.
5. Add the PCF-length guard before the decoder loop. This is a safety fix and a separate variable from the causal tests.
6. Run the powered-standby experiment independently, leaving packet contents, hopping, and the 3,970 microsecond cadence unchanged.

A result from steps 1 or 2 would isolate XN297 directionality. A result from step 3 would isolate module-to-radio telemetry work. Counters from step 4 would establish whether the regression is late FIFO submission, late RX entry, excess decoder time, or stale control data. Until those measurements exist, the regression is localized to the binary difference but not causally assigned to XN297 arithmetic.
