#!/usr/bin/env python3
"""Compile the actual D3 telemetry helpers and receive gate with RF stubs."""
from pathlib import Path
import subprocess
import tempfile

s = Path("Multiprotocol/SGF22_nrf24l01.ino").read_text()
helpers = s[s.index("// Experimental F35 battery status;"):s.index("static void __attribute__((unused)) F35_start_flight()")]
receive = s[s.index("static void __attribute__((unused)) F35_process_status()"):s.index("static void __attribute__((unused)) SGF22_send_packet()")]
preamble = r"""
#include <stdint.h>
#include <cassert>
#include <cstdio>
#define SGF22_HUB_TELEMETRY
uint8_t telemetry_link, telemetry_lost, v_lipo1, v_lipo2;
uint8_t packet_in[32], rx_len;
bool rx_ready;
bool XN297_IsRX() { return rx_ready; }
uint8_t XN297_ReadEnhancedPayload(uint8_t*, uint8_t len) { assert(len == 1); return rx_len; }
"""
main = r"""
int main() {
  F35_telem_reset();
  assert(telemetry_lost && !telemetry_link);
  rx_ready = true; rx_len = 1;
  const uint8_t samples[] = {0xF0,0xE0,0xD0,0xC0,0xB0,0xB1,0xA0,0x90};
  for (uint8_t s : samples) {
    packet_in[0] = s;
    F35_process_status();
    assert(v_lipo1 == ((s & 1) ? 0 : 255));
    assert(v_lipo2 == (s >> 4)*17);
    assert(!telemetry_lost && F35_telem_age == 0);
  }
  F35_telem_reset();
  packet_in[0] = 0xB0; F35_process_status();
  assert(telemetry_link == 1);
  telemetry_link = 0;
  for(int i=0;i<25;++i) { F35_telem_tick(); F35_process_status(); assert(!telemetry_link); }
  F35_telem_tick(); F35_process_status(); assert(telemetry_link);
  telemetry_link = 0;
  packet_in[0] = 0xB1; F35_process_status();
  assert(telemetry_link && v_lipo1 == 0 && v_lipo2 == 187);
  telemetry_link = 0;
  packet_in[0] = 0xB0; F35_process_status();
  assert(telemetry_link && v_lipo1 == 255);
  telemetry_link = 0;
  for(uint8_t invalid : {0,2,255}) {
    rx_len = invalid; packet_in[0] = 0xF1;
    F35_telem_tick(); F35_process_status();
    assert(v_lipo1 == 255 && v_lipo2 == 187 && !telemetry_link);
  }
  rx_ready = false; rx_len = 1; F35_process_status();
  assert(F35_telem_age == 3);
  for(int i=3;i<251;++i) F35_telem_tick();
  assert(!telemetry_lost);
  telemetry_link = 1;
  F35_telem_tick(); assert(telemetry_lost && !telemetry_link);
  F35_telem_tick(); assert(F35_telem_age == 252);
  rx_ready = true; packet_in[0] = 0xF0; F35_process_status();
  assert(!telemetry_lost && telemetry_link && v_lipo2 == 255);
  puts("D3 battery decode, invalid RX gate, rate limit, warning transitions and stale recovery passed");
}
"""
with tempfile.TemporaryDirectory() as d:
    cpp = Path(d)/"test.cpp"
    exe = Path(d)/"test"
    cpp.write_text("#include <initializer_list>\n"+preamble+helpers+receive+main)
    subprocess.run(["c++","-std=c++11","-Wall","-Wextra",str(cpp),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
