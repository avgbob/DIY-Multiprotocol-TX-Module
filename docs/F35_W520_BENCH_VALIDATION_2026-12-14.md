# W520 initial bench acceptance — 2026-12-14

Companion: [physical calibration report](F35_PHYSICAL_SESSION_2026-12-14.md).

The operator reports that the clean W520 candidate feels the best of the versions tested so far, battery telemetry behaves similarly to the stock transmitter, and the aircraft survives binding, disconnection and reconnection. These are subjective physical bench observations, not objective latency, calibrated voltage, range or flight measurements.

Candidate source prepared on `sayzon-f35-w520-candidate`, commit `266791e6fbd6d0d97c9e57ca87cd606b48ff46bc`. The exact flashed binary, build manifest and full hash have not yet been supplied with this report; confirm their provenance before tagging a frozen baseline. The intended configuration is current XN297 driver, W520/P95/D600/R700/T3970, unchanged acquisition and battery behavior, no diagnostic USB and no experimental LQ.

Decision: retain the bench-tested W520 binary unchanged, pending artifact verification. Build W520 + TQly as a distinct experimental candidate from that exact reproduced baseline. Port only the previously tested raw reply-count metric: CRC-valid zero- or one-byte response counted once per scheduled flight slot; all scheduled slots including TX timeouts in denominator; 100-slot window, TX_LQI publication through existing telemetry. Preserve battery freshness and reporting behavior; distinguish return-link reply rate from forward control delivery or RSSI. Do not normalize to 100, restrict listening to one channel, or silently change scheduler/driver. The roughly 24–26 ceiling is consistent with two replies per eight-slot cycle in observed states, not guaranteed universal cadence. Test reset, loss/recovery, stale display, timeout denominator and duplicate rejection; compare matched firmware responsiveness and battery telemetry.

No production release, flight acceptance, upstream merge or existing tag change is implied by this checkpoint. Independent timer-wrap investigation and programmable packet research remain separate workstreams.
