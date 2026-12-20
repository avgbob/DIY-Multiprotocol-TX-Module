"""Exercise the staged P51 decoder with actual R2 bytes and invalid variants."""
import subprocess, sys
from pathlib import Path
work=Path(sys.argv[1])
xn=(work/'exp/Multiprotocol/XN297_EMU.ino').read_text()
src=xn[xn.index('bool xn297_scramble_enabled'):xn.index('#ifdef XN297DUMP')]
reader=xn[xn.index('static uint8_t __attribute__((unused)) P51_read'):xn.index('static bool __attribute__((unused)) XN297_IsPacketSent()')]
fixture='63c8ff0a5a84cc9e3244033c80766387421e1546:hopdiag-ng/tests/fixtures/c1_hw_20261219/P51-R2-20261220-105630/captures/A048.lines'
lines=subprocess.check_output(['git','-C','../../../RC-Protocol-Lab','show',fixture]).splitlines()
vectors=[bytes.fromhex(lines[i].split()[3].decode()) for i in (915,924)]
assert all(v[:5]==bytes.fromhex('460a777f42') for v in vectors)
preamble='''
#include <stdint.h>
#include <cassert>
#include <cstring>
#define XN297_SCRAMBLE_SEED 0xE3B14BE0u
static uint16_t crc;
void crc16_update(uint8_t b,int n){
    while(n--){ bool t=((crc>>15)^(b>>7)); crc<<=1; if(t)crc^=0x1021; b<<=1; }
}
uint8_t bit_reverse(uint8_t b){
    uint8_t v=0;for(int i=0;i<8;i++){v=(v<<1)|(b&1);b>>=1;}return v;
}
uint8_t wire[2][32]={VECTORS};
int sel;
void XN297_ReceivePayload(uint8_t *b,uint8_t n){memcpy(b,wire[sel]+5,n+2);}
'''.replace('VECTORS',','.join('{'+','.join(map(str,v))+'}' for v in vectors))
(work/'reader.cpp').write_text(preamble+src+reader+r'''
int main(){
  xn297_crc=xn297_scramble_enabled=true;xn297_addr_len=5;
  for(int i=0;i<5;i++)xn297_rx_addr[i]=wire[0][4-i];
  uint8_t out[6]={};
  assert(P51_read(out,0)==0);
  wire[0][7]^=1;assert(P51_read(out,0)==255);
  sel=1;assert(P51_read(out,0)==255);
  assert(P51_read(out,6)==6);
  assert(!memcmp(out,"\x51\0\0\x08\0\x14",6));
  xn297_rx_addr[0]^=1;assert(P51_read(out,6)==255);
}
''')
