# F35 identity validation — Q X7 external IRX4 Plus

Diagnostic branch based on research commit 22f4001424fa753aea3cabafee31b8a2c30e8ebd. Receiver number selects one identity at F35 protocol initialization. Use MULTI / SGF22 / F35, AETR. Values below are the receiver number sent by the radio.

| Receiver number | Configuration | Identity | Predicted flight address | SGF22 channels (decimal, in order) |
|---:|---|---|---|---|
| 00 | TX1 baseline | 08 00 92 | 55 08 00 92 14 | 24,55,39,71 |
| 01 | TX2 | 08 00 B1 | 55 08 00 B1 FD | 12,42,27,57 |
| 02 | Generated A | 0D 00 92 | 55 0D 00 92 D4 | 24,55,39,71 |
| 03 | Generated B | 08 01 92 | 55 08 01 92 01 | 24,55,39,71 |
| 04 | Generated C | 09 00 92 | 55 09 00 92 7F | 12,42,27,57 |

All other numbers select TX1 on initialization. A0 and A1 carry the same selected three bytes. CRC-8 over the four displayed flight-address bytes uses polynomial 07, initial 00, MSB first, final XOR 00. Stock addresses and hop rows have capture evidence. Acceptance of each diagnostic configuration requires receiver testing.

## Verified build

Use Arduino CLI 0.32.2, stable board package multi4in1:STM32F1@1.3.1 and packaged xPack arm-none-eabi GCC 8.3.1-1.4 on Linux x86-64. FQBN multi4in1:STM32F1:multistm32f103cb:debug_option=none, default USB disabled. STM32F103CB 128 KiB, 72 MHz, -Os, Maple bootloader link address 0x08002000. Repository _Config.h selects AETR, CHECK_FOR_BOOTLOADER and USE_MY_CONFIG; _MyConfig.h selects MULTI_AIR and disables PPM. External module serial control. From repository root:

```sh
arduino-cli compile --fqbn multi4in1:STM32F1:multistm32f103cb:debug_option=none --build-path /tmp/f35obj --output-dir /tmp/f35export Multiprotocol
c++ -std=c++11 -Wall -Wextra -Werror tools/sayzon/test_identity.cpp -o /tmp/test_identity
/tmp/test_identity
(cd diagnostics/f35-identity && sha256sum -c SHA256SUMS)
```

Exported Multiprotocol.ino.bin and versioned multi-stm-1.3.4.74.bin were byte-identical. F35ID_AETR.bin is that export. Sketch 117616 / 120808 bytes, globals 4512 / 20480 bytes. File 117640 bytes including footer multi-x00000b81-01030474.

The host test invokes the actual driver entry points against mocked radio operations. It checks both bind packet types, addresses, RX widths, first missed response then accepted response, all 14 confirmations, paired hop sequence, 96 flight frames per slot with rollover, channel/mode fields and callback delays. It includes fallback slots and a carry-sensitive hop vector. Physical RF timing, binding and reconnect remain untested on this build.

## Motor-disconnected receiver test

1. Secure one aircraft, electrically disconnect its EDF, and power down the other aircraft and stock transmitters. Keep the known-working module image available. Verify the diagnostic SHA-256 and flash F35ID_AETR.bin to the external IRX4 Plus using your usual module update procedure.
2. Use the Q X7 external MULTI model with throttle low. Start at receiver number 00. With aircraft power off select the slot, restart the external module/model, then power the receiver and use the normal Bind workflow. Verify actual aileron, elevator and rudder movement. Stop if baseline controls fail.
3. Repeat from receiver power-off for 01, 02, 03 and 04. Log aircraft, slot, bind indication and actual control response separately. With a successful slot, power-cycle the receiver and record reconnect and surface response. On failure, recheck 00 before interpreting the result. Keep the EDF disconnected throughout.
4. Restore the prior module firmware and receiver pairing after testing. Repeat confirmed configurations on the second aircraft before reporting compatibility across both units. No new capture is needed for an ordinary pass.
