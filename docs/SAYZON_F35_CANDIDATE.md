# F35 upstream candidate review

Based on research commit 36e1887f41c26e0e51ed7ab8f7affe7232f68b01. The implementation commits can be reviewed in order by subject. Existing hardware results apply to earlier diagnostic firmware on one available aircraft. This candidate has host and target-build verification only.

| Review item | Candidate behavior | Evidence and limits |
|---|---|---|
| Generalized address and frequency set | Take framework model address bytes 2 and 3, insert zero between them, and use the same three bytes for A0 and A1. Flight address is 55 followed by those bytes and CRC-8/07. Share SGF22's carry-corrected row selector. | Both stock addresses and both successful generated zero-middle addresses reproduce. The carry discriminator is a host vector. Arbitrary identities and every row have not been validated on an aircraft. |
| Flight sequence | Send the low-bit pair per channel. Advance the base by four on four-channel wrap, modulo 60. Retain the existing high-bit handling. | October and December show +4 per eight slots. A December fixed-channel replay checks missed slots and rollover against actual driver callbacks. The association of the increment with a particular carrier is unresolved. |
| Traversal | Keep forward table indices 0,1,2,3. | This preserves working traversal but disagrees with stock phase evidence. See the [bounded direction analysis](f35-math/DIRECTION.md) and [stock reconstruction](f35-math/SCHEDULER.md). |
| RF completion polling | First check at 125 µs, then every 25 µs up to 600 µs. Open the same 700 µs RX window after detected completion. | Host tests exercise immediate completion and timeout. Nominal A0 retry and flight periods remain 15,910 and 3,970 µs. Physical interrupt latency and receiver turnaround remain unmeasured on this build. |
| State consolidation | Share one elapsed timer and the TX wait handler for acquisition and flight. | Timeout recovery and successful next states remain distinct. |
| End Bind | During acquisition, framework countdown 2 expires over two callbacks and enters flight for reconnect. During A1 it shortens the remaining transmissions. Normal acquisition requires an empty response and sends 14 A1 packets. | The local bind flag clears and the flight address is installed at flight entry. The transmitter does not verify receiver acceptance of A1. |

Pascal's identified single-address/single-row blocker now has a dynamic implementation and bounded hardware evidence. Acceptance remains a maintainer decision. RX 03's failed nonzero-middle configuration falls outside the production mapping. No new evidence establishes model isolation, failsafe behavior or a universal traversal selector.

## Reproduce

From the repository root:

```sh
g++ -std=c++11 -Wall -Wextra -Werror tools/sayzon/test_identity.cpp -o /tmp/f35-test && /tmp/f35-test
python3 tools/sayzon/math/direction.py
python3 tools/sayzon/math/scheduler.py /path/to/october.zip | diff - docs/f35-math/scheduler-output.txt
arduino-cli compile --fqbn multi4in1:STM32F1:multistm32f103cb:debug_option=none Multiprotocol
```

The C++ test uses the real subtype entry points and mocked radio functions. Its stock comparison aligns the first channel-12 sample and predicts the following 19 observations using only elapsed gaps. This check covers the sequence byte and channel within that dwell. It cannot establish cross-channel order.

STM32 compile with Arduino CLI 0.32.2 and Multi 4-in-1 core 1.3.1 used 117,520 bytes of sketch space and 4,504 bytes of globals. Local binary SHA-256 was 267e95610e09ca4a75dd9a0daefea06b94bed96b2fa4034d9b6cfd6ae2be377a. Existing release images retain their original provenance.
