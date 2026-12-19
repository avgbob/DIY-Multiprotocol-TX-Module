#!/usr/bin/env python3
"""Checks that the test suite notices defects: each single change below is applied to a copy of the firmware
source and the suite has to fail."""
import os
import shutil
import subprocess
import sys

root, out = sys.argv[1], sys.argv[2]
here = os.path.dirname(os.path.abspath(__file__))
src = open(os.path.join(root, "Multiprotocol", "KF8XX_nrf24l01.ino")).read()
MUT = [
    ("whitening byte", "0xFF, 0x87, 0xB8", "0xFF, 0x87, 0xB9"),
    ("interleaver mask", "& 0x00CC", "& 0x00C8"),
    ("generator 111 -> 110", "((u^s1^s2)<<1)", "((u^s1)<<1)"),
    ("inner CRC polynomial", "^0xA001", "^0xA003"),
    ("inner CRC range", "for(uint8_t i=5; i<12; i++)", "for(uint8_t i=5; i<11; i++)"),
    ("outer CRC seed", "0x130F", "0x130E"),
    ("first byte", "plain[0]=0x20;						// [M]", "plain[0]=0x21;						// [M]"),
    ("operational ID with xor", "id[i]=rx_tx_addr[i+1]+rx_id[i];", "id[i]=rx_tx_addr[i+1]^rx_id[i];"),
    ("table offset", "KF8XX_BASE_CHANNEL+25", "KF8XX_BASE_CHANNEL+26"),
    ("steering limit", "0x0B,0xF5", "0x0B,0xF6"),
    ("tail byte", "plain[11]=0x60;", "plain[11]=0xA0;"),
    ("unused byte", "plain[6]=0x80;", "plain[6]=0x7F;"),
    ("address order", '(uint8_t*)"\\xE7\\xE7\\xE7\\xE7\\xE6", 5);\n	NRF24L01_WriteRegisterMulti(NRF24L01_0A', '(uint8_t*)"\\xE6\\xE7\\xE7\\xE7\\xE7", 5);\n	NRF24L01_WriteRegisterMulti(NRF24L01_0A'),
    ("CRC left on", "NRF24L01_WriteReg(NRF24L01_00_CONFIG, _BV(NRF24L01_00_PWR_UP));								// no CRC", "NRF24L01_WriteReg(NRF24L01_00_CONFIG, _BV(NRF24L01_00_PWR_UP) | _BV(NRF24L01_00_EN_CRC));"),
    ("no power down when leaving RX", "NRF24L01_WriteReg(NRF24L01_00_CONFIG, 0);", ""),
    ("no wait before leaving TX", "				KF8XX_wait_sent();\n", ""),
    ("1Mbps", "NRF24L01_SetBitrate(NRF24L01_BR_250K);", "NRF24L01_SetBitrate(NRF24L01_BR_1M);"),
    ("bind listen channel", "NRF24L01_WriteReg(NRF24L01_05_RF_CH, KF8XX_BIND_RX_CHANNEL);", "NRF24L01_WriteReg(NRF24L01_05_RF_CH, KF8XX_BIND_TX_CHANNEL);"),
    ("operational before the aircraft is heard", "!=(KF8XX_RX_KNOWN|KF8XX_RX_HEARD) ||", "!=(KF8XX_RX_KNOWN) && (kf8xx_flags & KF8XX_RX_KNOWN)==0 ||"),
    ("learn without bind request", "if(kf8xx_flags & KF8XX_LEARN)\n	{// A bind", "if(1)\n	{// A bind"),
    ("accept other aircraft", "if(memcmp(id,rx_id,3)==0)", "if(1)"),
    ("additive check", "plain[6]=0xCA + 0xDE + id[0] + id[1] + id[2];", "plain[6]=0xCA + 0xDE + id[0] + id[1];"),
    ("throttle gate removed", "if((kf8xx_flags & KF8XX_THR_ARMED)==0)\n			thr=0;", ""),
    ("period", "return KF8XX_PACKET_PERIOD-KF8XX_DUP_SPACING;", "return KF8XX_PACKET_PERIOD;"),
    ("second copy on next channel", "NRF24L01_WritePayload(packet, KF8XX_PAYLOAD_SIZE);\n			if(++hopping_frequency_no", "KF8XX_send(hopping_frequency[1]);\n			if(++hopping_frequency_no"),
    ("EEPROM slot", "KF8XX_EEPROM_OFFSET+RX_num*3;\n		for(uint8_t i=0; i<3; i++)\n		{", "KF8XX_EEPROM_OFFSET+RX_num*2;\n		for(uint8_t i=0; i<3; i++)\n		{"),
]
work = os.path.join(out, "mutants")
shutil.rmtree(work, ignore_errors=True)
os.makedirs(work)
for f in os.listdir(os.path.join(root, "Multiprotocol")):
    if f != "KF8XX_nrf24l01.ino" and (f.endswith(".h") or f in ("Convert.ino", "NRF24l01_SPI.ino")):
        shutil.copy(os.path.join(root, "Multiprotocol", f), work)
killed = bad = 0
for name, old, new in MUT:
    if src.count(old) != 1:
        print("FAIL mutation '%s' does not apply (%d matches)" % (name, src.count(old)))
        bad += 1
        continue
    open(os.path.join(work, "KF8XX_nrf24l01.ino"), "w").write(src.replace(old, new))
    exe = os.path.join(work, "t")
    c = subprocess.run(["g++", "-std=c++11", "-O2", "-w", "-x", "c++", "-I", here, "-I", work, "-o", exe, os.path.join(here, "test_kf8xx.cpp")], capture_output=True)
    if c.returncode != 0:
        print("FAIL mutation '%s' does not compile" % name)
        bad += 1
        continue
    r = subprocess.run([exe, os.path.join(out, "data.txt")], capture_output=True, text=True)
    failed = [l.split()[1] for l in r.stdout.splitlines() if l.startswith("FAIL T")]
    if r.returncode != 0 and failed:
        killed += 1
        print("detected  %-42s by %s" % (name, ",".join(failed)))
    else:
        print("FAIL mutation '%s' was NOT detected" % name)
        bad += 1
print("%d of %d mutations detected" % (killed, len(MUT)))
sys.exit(1 if bad else 0)
