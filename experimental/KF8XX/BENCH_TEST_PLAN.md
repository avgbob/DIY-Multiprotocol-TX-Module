# KF8XX bench test plan

**Status: nothing in this plan has been run.** The firmware has never been flashed and has never transmitted.

The plan compares the experimental firmware with the stock transmitter, with the propellers physically removed, before any flight is considered. Flight is outside this plan.

## Rules for every stage

1. **Propellers off both motors, removed from the room side of the bench.** Disconnect the motors as well where the airframe allows it. Restrain the airframe.
2. The aircraft battery plug stays within reach. Unplugging it is the stop action.
3. Stage 2 (flashing) and stage 3 onward (RF transmission) each need the owner's explicit authorization, given for that stage, on the day.
4. Before each run the operator gets the step-by-step instructions for that run and the run starts on the operator's "go".
5. One aircraft powered at a time unless the step says otherwise. A bind takes the first aircraft that answers.
6. Stop on anything unexpected at a motor output. Unplug the aircraft first, then note what happened.
7. A lost link is treated as an uncontrolled aircraft. What the aircraft does on link loss is not known (OPEN_QUESTIONS Q8).

## Instruments

| Instrument | Use |
|---|---|
| CC2652P dongle with the bench receive firmware, `preset nrf250k` | Receive-only monitor. `rxraw 48 75` with `sync cfcfcfcf` shows a frame and the start of its second copy. |
| `tests/kf8xx_tool.py` | `decode` a captured block, `bind` and `op` print the frame expected for given IDs and stick bytes. |
| Stock transmitter and its aircraft | Reference. |
| Logic analyzer on the module's nRF24L01 CE/CSN/SCK/MOSI (optional) | Callback timing and the SPI transfers, without any RF. |
| Multimeter or LED load on a motor output, or the motor itself without propeller | Motor drive comparison. |

## Stage 0 — records

Before anything else: SHA-256 of the binary to be flashed (must match `SHA256SUMS.txt`), a backup of the module's current firmware, module ID, radio model and channel order, aircraft used.

## Stage 1 — stock reference (receive only, no authorization needed beyond the usual)

| Step | Action | Record |
|---|---|---|
| 1.1 | Aircraft on, stock transmitter off. Capture channel 51 for 15 s. | Aircraft ID. Frame spacing and cycle. |
| 1.2 | Stock transmitter on next to the aircraft. Capture channel 50 from before transmitter power-on until 5 s after the bind frames stop. | Bind frame types and period. Time from first bind frame to last. |
| 1.3 | Capture channel 52 for 20 s, sticks at rest. Then throttle low/half/full and steering left/centre/right, 3 s each, with a spoken or typed marker per position. | Operational ID (must equal transmitter ID + aircraft ID byte by byte). Period. Second copy at 329 bits. Stick bytes per position. |
| 1.4 | With the propellers off, note what each motor does at each stick position of 1.3. | Reference table for stage 5. |
| 1.5 | The owner's pending captures (`E7`, `E6`, `C1`, `C2`, `C3`) fit here. | See OPEN_QUESTIONS. |

## Stage 2 — flash (authorization: flashing)

| Step | Action | Pass |
|---|---|---|
| 2.1 | Flash the binary matching the radio's channel order. | Module boots, radio lists the module's protocols. |
| 2.2 | Select another, already trusted protocol and check it behaves as before. | No change. |
| 2.3 | Do not select KF8XX yet. | Monitor on channel 50 shows nothing from the module. |

## Stage 3 — module alone, aircraft off (authorization: RF transmission)

Aircraft unplugged and out of the room if possible. Throttle stick low.

| Step | Action | Expected | Pass |
|---|---|---|---|
| 3.1 | Select KF8XX (protocol 125), RX number N, no bind. Capture channel 50 for 10 s. | Unpaired bind frames, one copy each, every 5340 µs. Transmitter ID constant. Table 52/55/77/81. | Every frame decodes with both checks valid and equals `kf8xx_tool.py bind <txid>`. Period within ±20 µs of 5340. |
| 3.2 | Capture channels 52, 55, 77, 81 for 10 s each at `rxraw 48 35`. | Nothing. | No frame from the module: it must not go operational without an aircraft. |
| 3.3 | Change RX number, repeat 3.1. | Different transmitter ID. | IDs differ. |
| 3.4 | Compare frame shape and RSSI with the stock bind frames of 1.2 at the same distance. | Same length, no trailing bytes. | Stock and module frames decode at the same bit alignment with zero corrected bits. |

Operational frames cannot be checked without an aircraft: the firmware sends none until it has heard one. Stage 4 covers them.

## Stage 4 — link with the aircraft, propellers removed

| Step | Action | Expected | Pass / stop |
|---|---|---|---|
| 4.1 | Module on KF8XX, throttle low, monitor on channel 50. Start a bind on the radio. Plug the aircraft in within 30 cm of the module. | Bind frames turn from unpaired to paired with the aircraft ID of 1.1. | Paired frames equal `kf8xx_tool.py bind <txid> <rxid>`. |
| 4.2 | Keep capturing. | Aircraft frames stop, then bind frames stop about 250 ms later. | If the aircraft keeps sending for more than 30 s: the aircraft does not accept the module. Stop, unplug, record (Q1, Q3). |
| 4.3 | Capture channel 52 at `rxraw 48 75`. | Operational frames every 5003 µs, two copies. | Frames equal `kf8xx_tool.py op <txid> <rxid> 00 80` with sticks at rest. Measure the copy spacing and note it against 1316 µs (Q10). |
| 4.4 | Capture channel 51 for 10 s. | No aircraft frames. | If aircraft frames are still there while the module is operational, the aircraft is not linked. Stop. |
| 4.5 | Unplug the aircraft, select the model again on the radio (no bind), plug the aircraft in. | Paired frames from the start, link without a bind. | Stored ID works. |

## Stage 5 — control comparison, propellers removed

Same stick positions and order as 1.3 and 1.4.

| Step | Action | Pass / stop |
|---|---|---|
| 5.1 | Throttle low, steering centred. | Motors off, as with the stock transmitter. Any motor movement: stop. |
| 5.2 | Throttle up in four steps to full, then back. | Same motor response per step as the stock transmitter. Captured throttle byte rises with the stick and reaches `FF`. |
| 5.3 | Steering full left and full right at low and half throttle. | Same motor asymmetry as stock. Steering byte `0B` and `F5` (stock reached `0B`..`F8`). |
| 5.4 | Link with the throttle stick at half. | Throttle byte stays `00` until the stick has been to low once. |
| 5.5 | 10 minutes at rest with the monitor on channel 52. | No motor twitch. No decode with a bad check. |

## Stage 6 — loss and recovery, propellers removed

| Step | Action | Record |
|---|---|---|
| 6.1 | Throttle at half, switch the module off. | Time until the motors stop. Whether aircraft frames reappear on channel 51 and after how long. Compare with the stock transmitter doing the same. |
| 6.2 | Switch the module back on. | Whether the link returns without an aircraft power cycle. |
| 6.3 | Module operational, unplug and replug the aircraft. | The module does not notice: it stays operational. Record whether the aircraft links again. Restarting the protocol on the radio is the expected remedy. |
| 6.4 | Walk the aircraft away at low power (range check on the radio), propellers still off. | Distance at which the motors stop responding. |
| 6.5 | Options 1 to 4 (other schedules), only if 4.x passed with option 0 and only with the propellers off. | Whether the aircraft follows. This is an experiment, not an acceptance step. |

## After the bench

Each result goes back into `EVIDENCE_AND_ASSUMPTIONS.csv` with its capture file and SHA-256. Flight is a separate decision for the owner once stages 1 to 6 have passed and Q8 has an answer.
