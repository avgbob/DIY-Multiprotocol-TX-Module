# Integrated F35 source-review corrections

This branch continues the accepted SGF22/F35 integration at `fd337cb`. The corrections below are intentionally limited to ownership, packet compatibility, bind lifecycle, and regression coverage.

## Ownership and timing

- F35 elapsed time is `F35_elapsed`, a private `uint16_t`. `bind_counter` remains framework-owned because `End_Bind()` changes it.
- Flight axes use direct `convert_channel_8b()` calls, matching the hardware-validated Review 2 implementation; no minimum floor is applied.
- Manual/early bind termination returns `15910 us`, matching Review 2. The 125 us delay is only the first TX-completion poll.
- Native SGF22 keeps its historical automatic-bind initialization order. F35 remains bind-on-request/persistent-reconnection.

## F35 state and packet validation

F35 uses the framework `phase` variable for its phases and packs the session flag plus 0..119 slot into `packet_count`. The conditional rollover was exercised over two complete 120-slot cycles. The host trace checks sequence boundaries, CH6 transitions, session-flag clearing, retuning, and rollover against Review 2.

Telemetry initialization is centralized in `SGF22_f35_enter_flight()` and is exercised for direct startup, successful A1 completion, and early bind termination.

The old telemetry debug print was removed from the F35 flight response path. It was not enabled by the matched production configuration; no RF behavior is attributed to its removal.

## Regression scope

`tools/sayzon/test_differential.cpp` runs the actual integrated and Review 2 protocol sources with mocked RF operations and compares:

- application bytes and lengths;
- TX/RX address writes and channels;
- TX/RX mode transitions;
- callback intervals;
- bind flags/counters and timeout paths;
- empty, one-byte, and CRC-error responses;
- manual termination in acquisition, confirmation, and flight;
- persistent reconnection;
- all five native SGF22 subtypes.

This validates protocol-state behavior, not the RF encoder itself. Enhanced-frame encoding and PID progression remain covered separately by the unchanged upstream XN297 implementation and are not claimed to be proved by mocked calls.
