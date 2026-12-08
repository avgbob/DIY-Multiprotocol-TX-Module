# Community-submitted video leads — SAYZON F-35 MultiProtocol research

**Status: submitted for review; compatibility and firmware provenance not independently verified.**

These two public YouTube URLs were identified by a community member as *possible demonstrations of use of the SAYZON F-35 MultiProtocol implementation*. Preserve them as independent leads, **not as verified test passes** until the videos can be inspected and the creator confirms which radio/module, firmware build, and aircraft were used.

| Reference | Video URL | Present evidentiary status |
| --- | --- | --- |
| Video A | https://www.youtube.com/watch?v=fL6LxbjGRUI | Community-submitted lead; title, uploader, firmware, hardware and demonstrated behavior not independently verified |
| Video B | https://www.youtube.com/watch?v=RpbA2R1GyM8 | Community-submitted lead; title, uploader, firmware, hardware and demonstrated behavior not independently verified |

## What to request from the creator
1. Were these videos recorded using this project's experimental firmware, stock transmitter, upstream MultiProtocol, or another build? Which exact version / GitHub release?
2. Which aircraft and receiver PCB revision, radio and external MultiProtocol module were used?
3. Which functions were successfully demonstrated? In particular: bind/acquisition, throttle, aileron/elevator/rudder, three-position flight modes (CH5), CH6 auxiliary, and receiver power-cycle reconnection.
4. Did the stock transmitter behave differently? Were there failed attempts, unexpected control responses, or telemetry observations?
5. Would the creator be willing to share unedited recordings, transmitter setup screenshots, receiver-board photographs, original RF packet captures, and notes? For captures, please specify sniffer hardware, settings, capture channel and actions performed.

The community feedback hub is [Issue #6](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/issues/6). The deeper upstream protocol discussion is [Pascal Langer's repository issue #1196](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196).

**Attribution:** Credit belongs to the respective YouTube uploader(s); identities are not yet verified. Linking to a video does not imply endorsement, permission to rehost footage, or independently confirmed functionality. The original uploads should remain on YouTube and be credited by link.

**Safety:** Any further tests should begin with the motor/EDF electrically disconnected. The v8 release is experimental and not flight-validated.
