## A full KF8XX
| Item | Value |
|---|---|
| .bin size | 120764 bytes, of which 24 are the signature `multi-x00000b81-01030477` |
| Image range | 0x08002000 .. 0x0801F7BB |
| Free below the EEPROM area (0x0801F800) | 68 bytes |
| .text | 110900 bytes in flash at 0x08002000 .. 0x0801D133 |
| .data | 2024 bytes in flash at 0x0801D140 .. 0x0801D927 |
| .rodata | 7804 bytes in flash at 0x0801D928 .. 0x0801F7A3 |
| `multi_protocols` | 0x0801EE81 .. 0x0801F4A9, 1577 bytes, 82 protocols before the end marker |
| Flash pages holding the table | 0x0801EC00, 0x0801F000, 0x0801F400 |
| Padding | none |
| Page 0x0801F000 holds | `multi_protocols` (1024) |
| Page 0x0801F400 holds | `PIN_MAP` (560), `multi_protocols` (170), `rcc_dev_table` (92), `vtable for HardwareSerial` (36), `masks.4555` (20), `CSWTCH.1` (9) |
| Vector table | initial stack 0x20005000, reset 0x0801B71D |

## B reduced
| Item | Value |
|---|---|
| .bin size | 113332 bytes, of which 24 are the signature `multi-x00000b81-01030477` |
| Image range | 0x08002000 .. 0x0801DAB3 |
| Free below the EEPROM area (0x0801F800) | 7500 bytes |
| .text | 104104 bytes in flash at 0x08002000 .. 0x0801B6A7 |
| .data | 2024 bytes in flash at 0x0801B6B0 .. 0x0801BE97 |
| .rodata | 7172 bytes in flash at 0x0801BE98 .. 0x0801DA9B |
| `multi_protocols` | 0x0801D1C5 .. 0x0801D7A1, 1501 bytes, 78 protocols before the end marker |
| Flash pages holding the table | 0x0801D000, 0x0801D400 |
| Padding | none |
| Page 0x0801D400 holds | `multi_protocols` (930), `PIN_MAP` (92) |
| Page 0x0801D800 holds | `PIN_MAP` (468), `rcc_dev_table` (92), `vtable for HardwareSerial` (36), `masks.4555` (20), `CSWTCH.1` (9), `CSWTCH.2` (9) |
| Vector table | initial stack 0x20005000, reset 0x08019E49 |

## C reduced, padded
| Item | Value |
|---|---|
| .bin size | 120764 bytes, of which 24 are the signature `multi-x00000b81-01030477` |
| Image range | 0x08002000 .. 0x0801F7BB |
| Free below the EEPROM area (0x0801F800) | 68 bytes |
| .text | 111532 bytes in flash at 0x08002000 .. 0x0801D3AB |
| .data | 2024 bytes in flash at 0x0801D3B8 .. 0x0801DB9F |
| .rodata | 7172 bytes in flash at 0x0801DBA0 .. 0x0801F7A3 |
| `multi_protocols` | 0x0801EECD .. 0x0801F4A9, 1501 bytes, 78 protocols before the end marker |
| Flash pages holding the table | 0x0801EC00, 0x0801F000, 0x0801F400 |
| Padding `diag_pad` | 0x08019514 .. 0x0801B1F3, 7392 bytes, inside .text |
| Page 0x0801F000 holds | `multi_protocols` (1024) |
| Page 0x0801F400 holds | `PIN_MAP` (560), `multi_protocols` (170), `rcc_dev_table` (92), `vtable for HardwareSerial` (36), `masks.4555` (20), `CSWTCH.1` (9) |
| Vector table | initial stack 0x20005000, reset 0x0801BB49 |

## D upstream, padded
| Item | Value |
|---|---|
| .bin size | 120764 bytes, of which 24 are the signature `multi-x00000b81-01030477` |
| Image range | 0x08002000 .. 0x0801F7BB |
| Free below the EEPROM area (0x0801F800) | 68 bytes |
| .text | 110956 bytes in flash at 0x08002000 .. 0x0801D16B |
| .data | 2024 bytes in flash at 0x0801D178 .. 0x0801D95F |
| .rodata | 7748 bytes in flash at 0x0801D960 .. 0x0801F7A3 |
| `multi_protocols` | 0x0801EE93 .. 0x0801F4A8, 1558 bytes, 81 protocols before the end marker |
| Flash pages holding the table | 0x0801EC00, 0x0801F000, 0x0801F400 |
| Padding `diag_pad` | 0x0801A8A8 .. 0x0801ADF7, 1360 bytes, inside .text |
| Padding `diag_pad_ro` | 0x0801EE8F, 4 bytes, inside .rodata |
| Page 0x0801F000 holds | `multi_protocols` (1024) |
| Page 0x0801F400 holds | `PIN_MAP` (560), `multi_protocols` (169), `rcc_dev_table` (92), `vtable for HardwareSerial` (36), `masks.4555` (20), `CSWTCH.1` (9) |
| Vector table | initial stack 0x20005000, reset 0x0801B74D |

## Reference, upstream unpadded
| Item | Value |
|---|---|
| .bin size | 119344 bytes, of which 24 are the signature `multi-x00000b81-01030477` |
| Image range | 0x08002000 .. 0x0801F22F |
| Free below the EEPROM area (0x0801F800) | 1488 bytes |
| .text | 109540 bytes in flash at 0x08002000 .. 0x0801CBE3 |
| .data | 2024 bytes in flash at 0x0801CBF0 .. 0x0801D3D7 |
| .rodata | 7744 bytes in flash at 0x0801D3D8 .. 0x0801F217 |
| `multi_protocols` | 0x0801E907 .. 0x0801EF1C, 1558 bytes, 81 protocols before the end marker |
| Flash pages holding the table | 0x0801E800, 0x0801EC00 |
| Padding | none |
| Page 0x0801EC00 holds | `multi_protocols` (797), `PIN_MAP` (224) |
| Page 0x0801F000 holds | `PIN_MAP` (336), `rcc_dev_table` (92), `vtable for HardwareSerial` (36), `masks.4555` (20), `CSWTCH.1` (9), `CSWTCH.2` (9) |
| Vector table | initial stack 0x20005000, reset 0x0801B1C5 |

