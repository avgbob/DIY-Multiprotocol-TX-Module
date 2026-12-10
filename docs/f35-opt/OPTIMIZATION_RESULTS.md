# Measured changes

Standard STM32 AETR AIR, same production recipe and compiler. Static RAM remains 4704 bytes for all five builds.

| Independent trial | Flash before | Flash after | Saved | Decision |
|---|---:|---:|---:|---|
| Encode paired hop and application sequence in framework packet_count, wrapping at 120 slots | 120804 | 120740 | 64 | Keep |
| Share a non-inlined RF transmit helper after the slot change | 120740 | 120740 | 0 | Exclude |
| Give the immutable shared SGF22 row table static storage after the slot change | 120740 | 120676 | 64 | Keep |
| Zero the common bind fields before writing A0 constants after both savings | 120676 | 120676 | 0 | Exclude |

The slot bit selects the low sequence bit, bits 1–2 select the carrier index and bits 3–6 encode the application cycle. The session high bit stays independent. Both flight entry and initialization reset the slot. Production OMP, FX and SGF22 illustrate protocol-local use of framework phase and packet_count. This F35 callback and its XN297 send path have exclusive use of the slot for this subtype. The host comparison covers protocol transitions and reused state. The table change lets the compiler index 20 immutable bytes directly. The old 80-byte out-of-line hop symbol disappears; net image savings include changed caller code.

The upstream history includes packed protocol definitions (6295bb1) and release-specific trimming (32bd39f). The latter would change the feature set and was excluded. The existing identity address remains separate from framework rx_tx_addr; aliasing to save RAM would change framework-visible bytes and needs a whole-program reader audit. The compiler already removes a separate raw telemetry storage symbol on this target. The CRC loop and acquisition/flight lifecycle are intact. Broader shared-protocol rewrites have no equivalence evidence in this comparison. The remaining T-Lite deficit requires a separate size-reduction effort.

The slot change reduces SGF22_callback from 1364 to 1332 bytes. The unsuccessful transmit trial adds a 26-byte helper. The bind-field trial shrinks F35_send_bind from 88 to 76 bytes but leaves whole-image size unchanged. Retention decisions use the linked image. Source patches for isolated trials accompany the archived binaries.

Published implementation sequence on sayzon-f35-flash-opt-ci: e771796ba9769d5414cfeb6e294bbdf318f48303 (slot counter) and 0f50d1e1fdd8fba31126974fb9edfef013f6fd3d (static row table plus analysis workflow). Local build metadata uses the source worktree hashes. The final firmware file in local a0734f6 is identical to that in remote 0f50d1e.
