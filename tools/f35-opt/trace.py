"""Compare ordered radio calls and callback returns against the validated source."""
from pathlib import Path
import subprocess
import tempfile

baseline = "18754c60ec7cc3ca27027514ec94570740cd8810"
path = "Multiprotocol/SGF22_nrf24l01.ino"
mock = Path("tools/sayzon/test_identity.cpp").read_text().split('#include "../../Multiprotocol/')[0]
# Exercise the actual framework routine as compiled in the sketch.
framework = Path("Multiprotocol/Multiprotocol.ino").read_text()
start = framework.index("static void __attribute__((unused)) crc8_update(")
end = framework.index("\n}",start)+2
production_crc = framework[start:end]
mock = mock[:mock.index("static inline void crc8_update(")] + production_crc + "\n"
# Log before the existing mock mutates its state. A single driver runs per process.
calls = {
    "XN297_RFChannel": 'printf("channel %u\\n",c);',
    "XN297_SetTXAddr": 'dump("txaddr",p,n);',
    "XN297_SetRXAddr": 'printf("width %u\\n",n);dump("rxaddr",p,5);',
    "XN297_WriteEnhancedPayload": """uint8_t logged[32];
        memcpy(logged,p,n);
        if(sub_protocol==SGF22_F35 && n==9){
            const int axes[]={THROTTLE,RUDDER,ELEVATOR,AILERON};
            for(int i=0;i<4;++i){
                uint8_t raw=convert_channel_8b(axes[i]);
                assert(p[1+i]==(OLD_ENDPOINT && !raw ? 1 : raw));
                logged[1+i]=raw;
            }
        }
        dump("enhanced",logged,n);""",
    "XN297_IsPacketSent": 'printf("sent? %u\\n",tx_complete);',
    "XN297_IsRX": 'printf("rx? %u\\n",ack);',
    "XN297_ReadEnhancedPayload": 'puts("read");',
    "XN297_SetPower": 'puts("power");',
    "XN297_SetTxRxMode": 'printf("mode %d\\n",mode);',
    "XN297_Hopping": 'printf("hop %d\\n",index);',
    "XN297_ReSendPayload": 'puts("resend");',
    "XN297_WritePayload": 'dump("plain",p,n);',
    "XN297_Configure": 'printf("cfg %d %d %d\\n",a,b,c);',
}
mock = mock.replace("SetTxRxMode(int)", "SetTxRxMode(int mode)").replace("Hopping(int)", "Hopping(int index)").replace("WritePayload(uint8_t*,uint8_t)", "WritePayload(uint8_t* p,uint8_t n)").replace("Configure(bool,bool,bool)", "Configure(bool a,bool b,bool c)")
mock = mock.replace("void XN297_RFChannel", 'void dump(const char *tag,const uint8_t *p,int n){printf("%s ",tag);while(n--)printf("%02x",*p++);puts("");}\nvoid XN297_RFChannel')
for name, code in calls.items():
    i = mock.index("{", mock.index(name)) + 1
    mock = mock[:i] + code + mock[i:]
main = """
#include "driver.ino"
int main(){
    for(int subtype=0;subtype<=SGF22_F35;++subtype){
        for(int scenario=0;scenario<3;++scenario){
            sub_protocol=subtype;
            rx_tx_addr[2]=0x6e; rx_tx_addr[3]=0x92;
            binding=true; // explicit framework bind request for both versions
            SGF22_init();
            for(unsigned i=0;i<4096;++i){
                ack=i%7!=0; tx_complete=i%61>=25;
                CH6_SW=i%379==0;
                for(int ch=0;ch<6;++ch) Channel_data[ch]=(i/3+67*ch)%256;
                if(scenario && i==(scenario==1?1u:48u)) bind_counter=2;
                unsigned delay=SGF22_callback();
                printf("delay %u bind %d\\n",delay,binding);
            }
        }
    }
}
"""
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    for ref in (baseline, "HEAD"):
        (root / "driver.ino").write_bytes(subprocess.check_output(["git","show",f"{ref}:{path}"]))
        (root / "test.cpp").write_text(mock + main)
        subprocess.run(["g++",f"-DOLD_ENDPOINT={int(ref==baseline)}","-std=c++11","-Wall","-Wextra","-Werror","-IMultiprotocol",root/"test.cpp","-o",root/"test"],check=True)
        with (root/ref).open("wb") as trace:
            subprocess.run([root/"test"],stdout=trace,check=True)
    # Run the exhaustive identity/hop suite against the same production CRC body.
    tests = Path("tools/sayzon/test_identity.cpp").read_text()
    start = tests.index("static inline void crc8_update(")
    end = tests.index("\n}",start)+2
    tests = (tests[:start] + production_crc + tests[end:]).replace("../../Multiprotocol/SGF22_nrf24l01.ino","driver.ino")
    (root/"identity.cpp").write_text(tests)
    subprocess.run(["g++","-std=c++11","-Wall","-Wextra","-Werror","-IMultiprotocol",root/"identity.cpp","-o",root/"identity"],check=True)
    subprocess.run([root/"identity"],check=True)
    subprocess.run(["cmp",root/baseline,root/"HEAD"],check=True)
    print("Ordered mock RF traces match across 73,728 callbacks.")
