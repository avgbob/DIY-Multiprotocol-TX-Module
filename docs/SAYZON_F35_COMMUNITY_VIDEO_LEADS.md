# Community video references — SAYZON F-35 MultiProtocol research

**Evidence level: video titles supplied verbatim by a community member; footage, uploader identity, actual configurations and observed results have not been independently inspected.**

These links are valuable because the first title **explicitly identifies F35v7 beta MultiProtocol firmware and a RadioMaster Zorro**; the second explicitly identifies initial MultiProtocol testing. This is stronger context than an unidentified video, but the titles alone cannot verify flight with the custom firmware, module hardware, or compatibility.

| Video | Exact supplied YouTube title | What the title supports | What still needs confirmation |
| --- | --- | --- | --- |
| [Maiden flight](https://www.youtube.com/watch?v=fL6LxbjGRUI) | Sayzon F35 RTF 40mm EDF Maiden Flight-Radiomaster Zorro Beta F35v7 Multiprotocol + Stock TX #edfjet | Explicit mention of beta F35v7, RadioMaster Zorro, stock TX, and maiden flight | Whether the flight itself was under F35v7 or stock TX; external module model; controls and outcomes |
| [Initial testing](https://www.youtube.com/watch?v=RpbA2R1GyM8) | Sayzon F35 RTF EDF Jet 2S/3S Unbox Initial Multiprotocol Testing-Overview-Operation-Tech-Spec #rtf | Initial MultiProtocol testing and aircraft overview indicated | Specific firmware/build, transmitter/module, results, relation to first video |

## Why this matters
The current project has direct reports of v7 controlling two F-35 aircraft on an iRangeX IRX4 Plus and FrSky Q X7. The maiden-flight title introduces a potential **separate RadioMaster Zorro setup using beta F35v7**. If the creator confirms the details and on-air results, it would strengthen the community's independent testing record. **Do not classify as an independently verified flight or failsafe test without that confirmation.**

## Questions for the uploader / creator
1. Thank you for publicly documenting your tests! Are both videos yours, and how would you like to be credited?
2. Did you actually fly using the **F35v7 MultiProtocol** implementation, the original stock transmitter, or both? Which segment shows each? Which exact firmware file/source did you install?
3. Which external/internal MultiProtocol hardware and firmware-flashing method did you use with the RadioMaster Zorro?
4. Do the **three-position flight-mode switch**, control surfaces, throttle, CH6/aux and other functions behave identically on stock versus MultiProtocol?
5. Did bind, receiver-restart/reconnection, telemetry or low-battery alerts behave differently? Any unresponsive controls or failures?
6. Are you willing to post further observations, transmitter setup/screenshots, receiver PCB photos, unedited test clips or raw RF captures? For captures, please identify sniffer/dump firmware, RF channel and individual stick/switch actions.

**Community feedback:** [Issue #6](https://github.com/avgbob/DIY-Multiprotocol-TX-Module/issues/6)  
**Upstream protocol investigation:** [Pascal Langer's issue #1196](https://github.com/pascallanger/DIY-Multiprotocol-TX-Module/issues/1196)

**Attribution:** The uploader/channel identity has not been verified. Link to the originals and credit the uploader upon confirmation; no video content has been copied or rehosted.

**Safety:** Treat any further flight or functionality claims cautiously. Begin additional firmware tests with the motor/EDF electrically disconnected; v8 is not flight-validated.
