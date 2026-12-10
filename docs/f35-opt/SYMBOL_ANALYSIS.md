# Standard STM32 AETR linked-image attribution

Upstream versus validated candidate: .text 109988 → 111012 (+1024), .rodata 7752 → 7756 (+4), .data 2024 → 2024, .bss 2672 → 2680 (+8). CLI reports 119776 → 120804 bytes. Keep the CLI metric for comparison to the 120808 limit.

| Linked symbol | Flash byte change |
|---|---:|
| SGF22_callback() | +636 |
| F35_start_flight() | +112 |
| F35_send_bind(unsigned char) | +88 |
| SGF22_set_hops(unsigned char,unsigned char) | +80 |
| SGF22_RF_init() | +76 |
| SGF22_init() | +40 |
| STR_SUBTYPE_SGF22 | +4 |

Some initialization and hop logic formerly resided in callers. These are linked symbol deltas, not the marginal price of deleting each function. The six code deltas sum to 1032, with net -8 elsewhere in text layout. The compiler-generated CSWTCH data symbol changes name with the same size. No new out-of-line arithmetic helper accounts for the growth.

**Why TAER adds 16 bytes.** The entire delta is in .text. Linker-map fill within .text rises from 72 to 80 bytes. Comparing demangled text symbols gives H8_3D_callback +8, MT99XX_callback +4, BAYANG_send_packet +4, XK_callback -4 and POTENSIC_callback -4. These five net +8. Changing the compile-time channel indices changes Thumb code generation in other protocols, including instruction width and padding (e.g. H8_3D gains a nop). All F35 and SGF22 symbol sizes match between these two builds. Relative to upstream the 16-byte effect depends on the changed overall layout; a blanket per-axis F35 cost is incorrect.
