"""Materialize the experiment in a NEW directory only. Never edit tracked firmware."""
from pathlib import Path
import subprocess,sys
out=Path(sys.argv[1]).resolve()
out.mkdir()
rev='0030585a9302fcad39c986c70af89b88bbd3eb58'
data=subprocess.check_output(['git','-C','../..','archive',rev,'Multiprotocol'])
subprocess.run(['tar','-x','-C',out],input=data,check=True)
sk=out/'Multiprotocol'
def patch(name,changes):
    f=sk/name
    text=f.read_text(encoding='latin1')
    for old,new in changes:
        assert text.count(old)==1,old
        text=text.replace(old,new)
    f.write_text(text,encoding='latin1')

patch('Multi_Protos.ino',[(r'"F35\0";',r'"F35\0""P51\0";'),
                         ('STR_SUBTYPE_SGF22,     6,','STR_SUBTYPE_SGF22,     7,')])
patch('Multiprotocol.h',[('SGF22_F35\t\t= 5,','SGF22_F35\t\t= 5,\n\tSGF22_P51 = 6,')])
# Specialize the existing CRC decoder for the P51 widths. Check the decoded
# length before touching payload data. Keep the F35 reader byte-for-byte.
xn='XN297_EMU.ino'
s=(sk/xn).read_text()
i=s.index('static uint8_t __attribute__((unused)) XN297_ReadEnhancedPayload(')
j=s.index('static bool __attribute__((unused)) XN297_IsPacketSent()',i)
reader=s[i:j].replace('XN297_ReadEnhancedPayload','P51_read').replace('if(pcf_size>32)','if(pcf_size>len || len>6)')
assert 'pcf_size>len' in reader
patch(xn,[(s[i:j],s[i:j]+reader)])
callback='uint16_t SGF22_callback()\n{'
init='void SGF22_init()\n{'
patch('SGF22_nrf24l01.ino',[
 ('SGF22_F35_BIND_RF_CHANNEL};','SGF22_F35_BIND_RF_CHANNEL, SGF22_F35_BIND_RF_CHANNEL};'),
 (callback,'static uint8_t P51_read(uint8_t*, uint8_t);\n'+Path('p51.inc').read_text()+
           '\n'+callback+'\n\tif(sub_protocol == SGF22_P51) return p51::tick();'),
 (init,init+'\n\tif(sub_protocol == SGF22_P51) { p51::init(); return; }')])
