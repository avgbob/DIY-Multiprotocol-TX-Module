# KF8XX RF transport correction: audit, corrected simulation and three diagnostic builds

**Status: built and simulated. None of these binaries has been flashed.** The only thing changed is how the firmware moves the nRF24L01 between transmit and receive. The bind state machine, throttle gate, operational cadence, identity generation, channel schedule and coding are untouched.

The firmware default is still the original transport (`KF8XX_RF_FIX` 0), so every existing binary on the branch, build B included, still reproduces by hash. The corrections are compiled in only for the three diagnostic builds.

## 1. Audit

### The nRF24L01 with CE permanently high

`Pins.h` defines `NRF_CE_on` and `NRF_CE_off` as empty for the STM32 boards (lines 254–255) and for the AVR boards (lines 118–119): CE is wired high on the modules. The chip's state diagram then reduces to this:

| From | To | How, with CE high | Status |
|---|---|---|---|
| Power down | Standby, then TX or RX | Set PWR_UP. Start-up time, then 130 µs settling | Defined |
| TX finished, queue empty (standby-II) | TX | Write a payload. 130 µs settling | Defined |
| TX (standby-II) | RX | Set PRIM_RX | Not in the diagram, which goes through CE low. Works in practice: BAYANG does exactly this, and on the module the aircraft ID was learnt, so reception was reached |
| **RX** | **TX** | Clear PRIM_RX | **Not in the diagram. RX is left through CE low or power down.** This is the step the original transport relied on |
| Anything | Power down | Clear PWR_UP | Defined |

Start-up after power down is 1.5 ms at most in the datasheet (crystal start) and unknown on the module. Upstream never waits a fixed time for it.

### Upstream switching sequences

| | XN297 emulation (`XN297_SetTxRxMode`) | BAYANG telemetry | JIABAILE bind | KF8XX original |
|---|---|---|---|---|
| Leave RX before TX | Callers use `TXRX_OFF` (CONFIG = 0) | `TXRX_OFF` at the end of the receive window | `TXRX_OFF` right before sending | **Nothing: PRIM_RX cleared directly** |
| Enter TX | Clear status flags, flush TX queue, CONFIG = PWR_UP | same | same | Clear status flags, CONFIG = PWR_UP. **No flush** |
| Payload | Written right after | same | same | same |
| Leave TX | | Waits for the sent flag, 1 ms at most, then RX directly | Waits for the sent flag, then `TXRX_OFF`, then RX | **Fixed 1,400 µs, no check** |
| Enter RX | Clear flags, flush RX queue, CONFIG = PWR_UP + PRIM_RX | same | same | same |
| Channel change | Before the mode change | same | same | Before the mode change, **possibly while the frame is still starting** |
| Settling delays | None explicit (a 130 µs delay is commented out) | none | none | none |

Of the 27 upstream nRF24L01 protocol files that receive, 26 use `TXRX_OFF`. The remaining one is a 250 kbit/s protocol, which 4-in-1 modules run on the CC2500.

### What the flash-size reduction removed from the transport

| Removed | Where | Effect |
|---|---|---|
| `NRF24L01_FlushTx()` when entering TX | `KF8XX_SetTxRxMode` | Unsent payloads stay queued |
| Clearing the sent flag before the second copy | `KF8XX_callback`, second-copy case | Cosmetic, the flag is not read there |

The missing power down was **not** removed by the size reduction. It was never there: the first version relied on CE from the start.

## 2. The correction

| Variant | `KF8XX_RF_FIX` | Change |
|---|---|---|
| RF1 | 1 | Power down before going from RX to TX. Wait for the sent flag (1.5 ms at most) before the channel and direction change that follow a bind frame |
| RF2 | 2 | Flush the TX queue before each new frame |
| RF3 | 3 | Both |

Timing check of the corrected sequence:

| Point | Check | Result |
|---|---|---|
| Bind frame complete before the radio turns to receive | The firmware now waits for the sent flag instead of assuming 1,400 µs | Holds for start-up times from 0 to 1,500 µs in the model |
| Channel 51 written while a channel 50 frame is still starting | Found by the model at 1,500 µs start-up with the first draft of the fix: frames went out on the wrong channel. The wait now comes before the channel write | Fixed |
| Listen window left for the aircraft | 5,340 µs period minus frame end. Worst case (1,500 µs start-up) about 2.3 ms, against a 1.15 ms aircraft frame | Aircraft still received: 132 frames in 5 s at 1,500 µs, 272 at 0 µs |
| Bind period | Callbacks are scheduled as before | 5,340 µs, unchanged |
| Longest time inside one callback | The wait, bounded at 1.5 ms, during the link phase only | New. BAYANG does the same with 1 ms |
| Operational frames | Direction does not change, so no power down and no wait | Cadence unchanged |
| First operational pair after link-up | The transmitter powers up once at the transition, so the first copy starts late and the second follows 130 µs after it: 1,282 µs instead of 1,316 µs, once | New, one pair only |

## 3. Corrected radio model

`tests/harness.h`, the model the host tests run against, now has:

- CE as a no-op, as on the module (`-DSIM_CE_CONTROLLED` restores the first, wrong, model).
- States power down, standby, TX and RX, with the transitions of the table above. RX to TX on a CONFIG write alone leaves the chip in RX (`-DSIM_RX_TO_TX_DIRECT=1` models a chip that does switch).
- A TX queue of 3 payloads. Payloads written while the chip cannot transmit wait there; when it can, they go out back to back.
- Frames complete after their time on air and set the sent flag; a frame cut by a mode change is counted, not delivered.
- A start-up time after power down, swept over 0, 150, 700 and 1,500 µs.

### Does it reproduce the failure?

Scenario: bind request, 5 s alone, then 5 s next to an aircraft that never stops. `tests/rf_transport_matrix.py`, result in `results/rf_transport_matrix.txt`.

| Model | Variant 0 (original) | RF1 | RF2 | RF3 |
|---|---|---|---|---|
| **CE tied high** | **0–1 frames in 5 s. Aircraft ID learnt. No paired frame on air** | 936–937 frames, 934–936 paired | 0–1 frames, as the original | 936–937 frames, 934–936 paired |
| CE tied high, chip leaves RX by itself | 936–937 | 936–937 | 936–937 | 936–937 |
| CE driven by the firmware (first model) | 937 | 937 | 937 | 937 |

- The corrected model reproduces what the dongle saw on 19 December: the module learns the aircraft and transmits almost nothing.
- In that model the power down is what fixes it. The flush alone does not: it empties the queue but does not move the chip out of receive.
- The first model passes every variant, which is why the fault was not caught.
- **Not reproduced:** the one frame captured on 19 December was followed by a second frame start 329 bits later. The model gives a single first frame. Two queued payloads released together would produce that pair, but the model has no path that releases them, so the real chip does something the model does not. This is the main reason the cause is still labelled likely and not proven.

## 4. Builds

All from the same tree, AETR, same four protocols left out as build B, same toolchain. `RF_FIX=n` in `build/build_irx4plus.sh`.

| Build | File | Sketch bytes | Free | SHA-256 |
|---|---|---|---|---|
| B (unchanged) | `binaries/kf8xx-UNTESTED-irx4plus-AETR-reduced.bin` | 113,308 | 7,500 | `63e436284b93873bfbbc4078ecf8470959f974239ea31e8e247dbebab2bebd51` |
| RF1 power down | `binaries/DIAGNOSTIC-RF1-powerdown-kf8xx-reduced-AETR.bin` | 113,388 | 7,420 | `ef991ede64eb89d8d39b043b7cb2df6b215adfa329868cbb4d52ea0aff91be86` |
| RF2 flush | `binaries/DIAGNOSTIC-RF2-flush-kf8xx-reduced-AETR.bin` | 113,308 | 7,500 | `7aecd96ec165117ea5f46b68398f092cce8a5ac07247b0308ab61bd308b7f96a` |
| **RF3 both** | `binaries/DIAGNOSTIC-RF3-both-kf8xx-reduced-AETR.bin` | 113,388 | 7,420 | `49cbb7204bcd55552435699caff2213dad40ac932918550b9f866ee9f5c1cd34` |

RAM is 4,656 bytes in all four.

Regression:

| Check | Result |
|---|---|
| Default source, full AETR / TAER / RETA | Same hashes as before (`1fc7fc33…`, `eba91ff3…`, `5312562b…`) |
| Default source, reduced | Same hash as build B |
| Symbols changed against build B | RF1 and RF3: `KF8XX_send` (+24 / +28 bytes), `KF8XX_callback` (+52), `KF8XX_init` (+8), one new byte of RAM `kf8xx_rf_mode`. RF2: `KF8XX_send` (+4). Nothing outside KF8XX |
| Host suite, corrected model, transport variant 3 | 16 tests, 5,466,204 checks, 0 failed, for AETR, TAER and RETA |
| Host suite, corrected model, variant 1 | 0 failed |
| Host suite, corrected model, variants 0 and 2 | Fail the bind, link and scheduler tests, as they should |
| Mutation check | 26 of 26, including "no power down when leaving RX" and "no wait before leaving TX" |

## 5. Which one to flash

**RF3, and only RF3 to begin with.** It is the complete upstream sequence.

| RF3 on the module | Conclusion | Further builds needed |
|---|---|---|
| Sustained unpaired frames on channel 50 | The transport was the fault. RF1 and RF2 would only say which half mattered | None |
| Still silent | The model is wrong about the cause. RF1 and RF2 cannot work either | None of these. Next step is a logic analyzer on the module's SPI lines |

RF1 and RF2 are there for attribution if you want it later.

## 6. Hardware acceptance test

Needs your authorization to flash and transmit as before. Propellers removed for part 2.

File on the PC (paths are written with `$env:USERPROFILE` here; the copy of these instructions placed next to the binary has the full paths):

```
$env:USERPROFILE\Downloads\f35bridge\KF8XX_RF_FIX_20261218\DIAGNOSTIC-RF3-both-kf8xx-reduced-AETR.bin
```

Check the file before flashing:

```powershell
(Get-FileHash "$env:USERPROFILE\Downloads\f35bridge\KF8XX_RF_FIX_20261218\DIAGNOSTIC-RF3-both-kf8xx-reduced-AETR.bin" -Algorithm SHA256).Hash.ToLower()
# expected: 49cbb7204bcd55552435699caff2213dad40ac932918550b9f866ee9f5c1cd34
```

Flash it the same way build B was flashed.

The capture commands assume the mpm-v2 checkout is where the capture tool's notes say it goes. Check first:

```powershell
Test-Path "$env:USERPROFILE\Downloads\mpmv2-main\mpmv2-main\tools\bench\mpm_bench_capture.py"
```

If that prints `False`, use the folder where `mpm_bench_capture.py` actually is in the two commands below.

### Part 1 — module alone

Aircraft unplugged. Stock transmitter off. Throttle at minimum. Select the KF8XX model and press Bind on the radio, then run:

```powershell
cd "$env:USERPROFILE\Downloads\mpmv2-main\mpmv2-main"
python tools\bench\mpm_bench_capture.py -p COM7 --log "$env:USERPROFILE\Downloads\f35bridge\KF8XX_RF_FIX_20261218\RF3_part1_module_alone_ch50.log" exec "preset nrf250k" "ch 50" "sync cfcfcfcf" "rxraw 48 75" --listen 20
python tools\bench\mpm_bench_capture.py -p COM7 exec "stop"
```

| Pass | Meaning |
|---|---|
| About 187 valid frames per second, all unpaired (`ED ED ED`), one transmitter ID, table 52 55 77 81, 5,340 µs apart, no second copy | The transport works. Go to part 2 |
| A few frames or none | Stop. Do not connect the aircraft. Send me the log |

### Part 2 — with the aircraft, propellers removed

Only after part 1 passes. Module still in bind. Start the capture, then plug the aircraft in about 10 seconds later, 20–50 cm from the module. Do not touch the throttle.

```powershell
cd "$env:USERPROFILE\Downloads\mpmv2-main\mpmv2-main"
python tools\bench\mpm_bench_capture.py -p COM7 --log "$env:USERPROFILE\Downloads\f35bridge\KF8XX_RF_FIX_20261218\RF3_part2_with_aircraft_ch50.log" exec "preset nrf250k" "ch 50" "sync cfcfcfcf" "rxraw 48 75" --listen 45
python tools\bench\mpm_bench_capture.py -p COM7 exec "stop"
```

| Pass | Meaning |
|---|---|
| Unpaired frames turn into paired frames carrying the aircraft's ID shortly after its own frames appear, and continue every 5,340 µs | Identity acquisition and sustained paired transmission verified |
| The module then stays in binding | Expected with this firmware: it waits for the aircraft to go quiet, which the throttle-dependent transition will have to address. That is the next change, not part of this test |

Power-cycle the aircraft before using the stock transmitter again: on 19 December it refused its own transmitter after the module attempt until it was reset.

The logs land in `f35bridge`, which this session can read. Tell me when they are there.

## 7. Exact source difference

`git diff 3021a39 -- Multiprotocol/KF8XX_nrf24l01.ino`. With `KF8XX_RF_FIX` at its default of 0 none of the added code is compiled.

```diff
diff --git a/Multiprotocol/KF8XX_nrf24l01.ino b/Multiprotocol/KF8XX_nrf24l01.ino
index a12a176..1e714dc 100644
--- a/Multiprotocol/KF8XX_nrf24l01.ino
+++ b/Multiprotocol/KF8XX_nrf24l01.ino
@@ -40,6 +40,17 @@
 //#define KF8XX_BIND_ALTERNATE			// [U] alternate unpaired and paired bind frames once the aircraft ID is known (seen on one capture)
 #define KF8XX_THROTTLE_GATE				// not part of the protocol: throttle stays at 0 until the throttle channel has been seen low once
 
+// RF transport corrections under test, see experimental/KF8XX/diagnostics/RF_TRANSPORT_FIX.md
+// CE of the NRF24L01 is tied high on the STM32 modules: NRF_CE_on/off do nothing there.
+// bit 0: power down before going from RX to TX, and wait for the frame to be sent before going from TX to RX
+// bit 1: flush the TX FIFO before each new frame
+// 0 is the transport of the first experimental binaries, kept as the default until one variant is verified on a module.
+#ifndef KF8XX_RF_FIX
+	#define KF8XX_RF_FIX		0
+#endif
+#define KF8XX_FIX_POWERDOWN		1
+#define KF8XX_FIX_FLUSH			2
+
 // Operational channel schedule selected by the protocol option. [U] the captures do not show the link hopping.
 enum {
 	KF8XX_SCHED_BASE=0,					// [M] stay on the first channel of the advertised table
@@ -271,12 +282,39 @@ static bool __attribute__((unused)) KF8XX_parse_rx_packet(const uint8_t *coded,
 //
 // Radio: NRF24L01 at 250kbps, 5 bytes address, no CRC, no auto ack, 30 bytes payload. On air: AA E6 E7 E7 E7 E7 + 30 bytes.
 //
+#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
+	static uint8_t kf8xx_rf_mode;		// direction the radio was last set to
+
+	// Let the frame finish before the channel and the direction change, as BAYANG does.
+	// 1.5ms covers the longest start up after power down given by the datasheet.
+	static void __attribute__((unused)) KF8XX_wait_sent()
+	{
+		uint16_t start=(uint16_t)micros();
+		while((uint16_t)((uint16_t)micros()-start) < 1500)
+			if(NRF24L01_ReadReg(NRF24L01_07_STATUS) & _BV(NRF24L01_07_TX_DS))
+				break;
+	}
+#endif
+
 static void __attribute__((unused)) KF8XX_SetTxRxMode(enum TXRX_State mode)
 {
+	#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
+		if(mode!=kf8xx_rf_mode)
+		{
+			if(mode==TX_EN)
+				NRF24L01_WriteReg(NRF24L01_00_CONFIG, 0);											// power down: the only way out of RX with CE high
+			kf8xx_rf_mode=mode;
+		}
+	#endif
 	NRF_CE_off;
 	NRF24L01_WriteReg(NRF24L01_07_STATUS, _BV(NRF24L01_07_RX_DR) | _BV(NRF24L01_07_TX_DS) | _BV(NRF24L01_07_MAX_RT));
 	if(mode==TX_EN)
+	{
+		#if KF8XX_RF_FIX & KF8XX_FIX_FLUSH
+			NRF24L01_FlushTx();
+		#endif
 		NRF24L01_WriteReg(NRF24L01_00_CONFIG, _BV(NRF24L01_00_PWR_UP));								// no CRC
+	}
 	else
 	{
 		NRF24L01_FlushRx();
@@ -296,6 +334,9 @@ static void __attribute__((unused)) KF8XX_send(uint8_t ch)
 static void __attribute__((unused)) KF8XX_RF_init()
 {
 	NRF24L01_Initialize();
+	#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
+		kf8xx_rf_mode=TXRX_OFF;												// whatever state the radio is in, the first use powers it down
+	#endif
 	NRF24L01_SetBitrate(NRF24L01_BR_250K);									// [M] 250kbps
 	// The NRF24L01 sends the address last byte first
 	NRF24L01_WriteRegisterMulti(NRF24L01_10_TX_ADDR,    (uint8_t*)"\xE7\xE7\xE7\xE7\xE6", 5);
@@ -338,6 +379,9 @@ uint16_t KF8XX_callback()
 	switch(phase)
 	{
 		case KF8XX_BIND_LISTEN:
+			#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
+				KF8XX_wait_sent();
+			#endif
 			NRF24L01_WriteReg(NRF24L01_05_RF_CH, KF8XX_BIND_RX_CHANNEL);
 			KF8XX_SetTxRxMode(RX_EN);
 			phase=KF8XX_BIND_TX;
```
