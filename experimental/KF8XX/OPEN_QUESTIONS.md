# KF8XX open questions

Nothing below blocks offline work. Each item says what the firmware does meanwhile and which capture or bench measurement would close it. Capture names are the ones in Grok's `CODEX_EXPERIMENT_PRIORITY_RANKING.csv` (`f8b09b2`). All captures are receive-only.

## Would change the firmware

| # | Question | Firmware today | Closed by |
|---|---|---|---|
| Q1 | What makes the aircraft accept a transmitter, and what ends the bind phase? The two captured sessions lasted 4.9 s and 12.3 s. | Sends paired bind frames until the aircraft has been silent for `KF8XX_LINK_QUIET` bind periods (about 250 ms), then goes operational. Never goes operational before the aircraft has been heard. | Bench stage 4. A capture of channels 50 and 51 during a stock link-up with a logged operator timeline. |
| Q2 | Does the aircraft need the bind exchange after each of its power cycles? | Assumes yes: every protocol start begins with bind frames. | `C3_TX_POWEROFF_FAILSAFE_RX_PASSIVE`, then an aircraft power cycle with the stock transmitter left on. |
| Q3 | Does the aircraft accept any transmitter ID and any advertised table? | Uses an ID derived from the module ID and RX number, and the table 52/55/77/81 seen on two transmitters. | Bench stage 4. |
| Q4 | Is the operational channel always the first table entry? Are the other three ever used? | Stays on the first entry. Option 1..3 park on another entry and option 4 rotates over the table, all untested. | A stock capture with deliberate interference on channel 52. `E7_PAIR_TX2_RX2`. |
| Q5 | TX2 advertises base 51, the aircraft's own bind channel. Where does it operate? | Base 51 is not used. `KF8XX_BASE_CHANNEL` can be changed at build time. | `E7_PAIR_TX2_RX2`. |
| Q6 | What do `pt[9..11]` carry? `00 1F 60` and `00 20 A0` were captured. | Always `00 20 60`. No trim or auxiliary channel. | `C1_TRIM_AND_BUTTON_TAIL_MAP`. |
| Q7 | Does a stock transmitter alternate unpaired and paired bind frames once it knows the aircraft? Three captures show three patterns. | Paired only. `KF8XX_BIND_ALTERNATE` alternates. | `E6_TX2_RESTART`, and a clean capture of TX3's bind slots. |
| Q8 | What happens on link loss, on either side? | Nothing special. The module keeps sending operational frames. The aircraft's behaviour is unknown, so **a lost link must be treated as an uncontrolled aircraft**. | `C3_TX_POWEROFF_FAILSAFE_RX_PASSIVE`. Bench stage 6. |
| Q9 | Does the operational ID rule hold for every pairing? Two confirmed. | Uses the rule. | `E7_PAIR_TX2_RX2` (predicts `BB6916` or `A62552`), `E9_CROSSPAIR_TX2_RX3` (predicts `40F8BC`). |

## Timing details to measure on the bench

| # | Question | Firmware today | Closed by |
|---|---|---|---|
| Q10 | Spacing of the two copies as sent by the nRF24L01. The second payload is written 1316 µs after the callback that wrote the first. If the first copy is still on air at that moment the chip sends the second one about 1282 µs after the first instead. The simulation does not model SPI transfer time. | `KF8XX_DUP_SPACING` 1316. | Bench stage 3: measure start to start in a 48-byte capture, adjust the constant. |
| Q11 | Is the 5.42..5.46 ms regime real? | Not modelled. Period is `KF8XX_PACKET_PERIOD`. | `C2_TX3_TIMING_40B_RECHECK`. |
| Q12 | Exact stock bind period. 5340..5359 µs across transmitters. | 5340. | Any clean single-transmitter channel 50 capture. |
| Q13 | Does the listen window of 3.9 ms out of every 5.34 ms catch aircraft frames reliably on real hardware? The simulation says yes (37 of 39 frames in one run). | As described. | Bench stage 4. |

## Radio

| # | Question | Firmware today | Closed by |
|---|---|---|---|
| Q14 | Stock deviation and filter. The nRF24L01 uses about ±160 kHz at 250 kbit/s. | nRF24L01 defaults. | A spectrum or SDR capture of a stock transmitter. Bench stage 4 answers the practical question. |
| Q15 | Which chip the stock devices use. | Not needed. | Teardown. |
| Q16 | Is link-up at bind power (the module's lowest) enough at arm's length? | Link phase runs with the bind flag set, so at bind power. | Bench stage 4. |

## Scope

| # | Question | Firmware today |
|---|---|---|
| Q17 | Which products use this protocol? | Name and number are provisional. |
| Q18 | Meaning of `pt[0] = 20` and of `pt[6] = pt[7] = 80`. | Sent as captured. |
| Q19 | How the aircraft mixes throttle and steering into two motors. | Bytes are passed through, no mixing in the module. |
| Q20 | Whether the transmitter ID of a stock unit changes at power-up. | Not relevant to the module, whose ID is fixed per model. Relevant to Q3. |
