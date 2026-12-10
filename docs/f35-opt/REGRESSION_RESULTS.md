# Host regression results

From the repository root:

```sh
g++ -std=c++11 -Wall -Wextra -Werror tools/sayzon/test_identity.cpp -o /tmp/f35-test
/tmp/f35-test
python3 tools/f35-opt/trace.py
```

The validated, intermediate and optimized implementations passed the existing suite. It covers all 65536 hop input pairs against the original carry rule, stock and generated identities, A0/A1 contents, flight packet construction, CH6 latch, rollover, channel selection, polling and timeout delays, end-bind paths, stock channel-12 progression and legacy subtype initialization.

The differential runner independently compiles the validated and optimized drivers with the same radio mocks. Three scenarios across six subtypes × 4096 callbacks produced identical callback delays, local bind indications and ordered RF operations. These include transmitted bytes, addresses, channel changes, power/mode calls, resends, and simulated completion/receive checks. Its axis inputs sweep byte values and it varies CH6 and the TX completion flag. Receive mocks do not model physical turnaround or one-byte telemetry. No inference about RF range, model isolation, failsafe or new hardware validation follows. A hardware sign-off would recheck bind, controls and receiver power-cycle reconnect on the optimized image, with motors disconnected.
