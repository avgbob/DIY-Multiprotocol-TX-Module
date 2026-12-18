# KF8XX hardware compatibility

**No hardware has been tested.** This file states what was built, what the design relies on and what is unknown.

## Transport: nRF24L01 against CC2500

| | nRF24L01+ (chosen) | CC2500 (not implemented) |
|---|---|---|
| Frame on air | Native: 1 preamble byte, 5-byte address `E6 E7 E7 E7 E7`, 30-byte payload, CRC and auto-ack off. The simulated driver output equals the 16 captured on-air frames byte for byte. | Possible in raw mode only: at least 2 preamble bytes, sync word `E6 E7`, then `E7 E7 E7` and the 30 bytes as a fixed 33-byte packet. The longer preamble is a difference from stock. |
| Coding in hardware | None needed, coding is done in software. | The chip's own FEC, interleaver and whitening cannot be used: the link whitens after coding and with bit-reversed bytes. So the chip brings no advantage. |
| Receiving the aircraft | 5-byte address match, 30-byte payload. | 16-bit sync match, more false triggers. |
| Modulation | 250 kbit/s GFSK, about ±160 kHz. Stock deviation is not measured. The handoff reports that an nRF24L01 on the IRX4 received stock frames; that capture is not in the corpus, so this is reported, not verified here. | Deviation and filter would have to be chosen without a measurement. |
| Existing upstream support | `NRF24L01_*` driver functions, used as they are. | The `NRF250K` emulation always appends a CRC and cannot send this frame without changes. Frequency tuning would take the option value. |
| Flash | 1,420 bytes. | Would add a second transport to a build with 68 bytes left. |

Decision: nRF24L01 only. The radio access is isolated in `KF8XX_RF_init`, `KF8XX_SetTxRxMode` and `KF8XX_send` should a second transport ever be wanted.

## Modules

| Hardware | Status |
|---|---|
| iRangeX IRX4 Plus and other STM32F103CB 4-in-1 modules | **Compiled, never flashed.** Three binaries in `binaries/`. Air protocol set, serial input. 68 to 52 bytes of flash left. |
| STM32F103C8 (64 KB) modules | Compiles in the upstream CI test job (default configuration and each protocol alone). No binary kept, never flashed. |
| Jumper T18 / T-Lite internal 5-in-1 | **Excluded.** Their air build has 544 bytes of flash left upstream and KF8XX needs 1,420. `Validate.h` removes KF8XX when `MULTI_5IN1_INTERNAL` is set, which leaves those builds identical to upstream. |
| ATmega328P modules | Not built with KF8XX: the upstream CI enables four protocols only on this board. The coding loop is plain 8/16-bit C; flash space is the obstacle. |
| OrangeRX (CYRF6936 only) | Not possible, no nRF24L01. |
| Modules whose nRF24L01 is the old non-plus version | Not possible, no 250 kbit/s. |
| nRF24L01+ clones (Si24R1 and similar) | Unknown. Behaviour with CRC off and at 250 kbit/s varies between clones. |

## Radio features the protocol uses

| Feature | Detail |
|---|---|
| RF switch | `SW_NRF` in the protocol table, as every nRF24L01 protocol. |
| Power | Upstream `NRF24L01_SetPower`: bind power during the link phase, then the model's power setting. Range check works as usual. |
| Receive | Used during the link phase only, on channel 51. |
| EEPROM | 3 bytes per RX number at offset 1783, the first free offset upstream. |
| Option | Selects the operational schedule. Read when the protocol starts. |
| Telemetry, failsafe | None. |

## Aircraft

| Item | Status |
|---|---|
| Aircraft captured | Three two-motor aircraft from the KF800/KF801/KF804 class, with three stock transmitters. Which unit is which model is not recorded in the handoff. |
| Other products of the brand | Unknown. The upstream KF606 protocol is unrelated: XN297 scrambling, 4-byte payload, 3 ms period. |
| Regulatory | Channels 50..81 are inside the 2.4 GHz band. Transmit power is the module's, not the toy's. The owner is responsible for local rules. |
