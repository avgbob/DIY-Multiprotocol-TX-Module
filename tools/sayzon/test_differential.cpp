#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cassert>

#define SGF22_NRF24L01_INO
#define debugln(...)
#define GET_FLAG(condition,flag) ((condition) ? (flag) : 0)
enum { AILERON, ELEVATOR, THROTTLE, RUDDER, CH5, CH6 };
enum { SGF22_F22, SGF22_F22S, SGF22_J20, SGF22_CX10, SGF22_T28, SGF22_F35 };
enum { TXRX_OFF, TX_EN, RX_EN };
enum { XN297_CRCEN=1, XN297_SCRAMBLED=1, XN297_1M=0 };
enum { CHANNEL_MIN_COMMAND=64, CHANNEL_MAX_COMMAND=192 };
uint8_t protocol_flags;
#define BIND_IN_PROGRESS protocol_flags &= uint8_t(~0x80)
#define BIND_DONE protocol_flags |= 0x80
#define IS_BIND_IN_PROGRESS ((protocol_flags & 0x80)==0)
bool CH6_SW;
enum { CH5_SW=0, CH7_SW=0, CH8_SW=0, CH9_SW=0, CH10_SW=0, CH11_SW=0, CH12_SW=0, CH13_SW=0 };
uint8_t sub_protocol=SGF22_F35, packet[32], packet_in[32], rx_tx_addr[5];
uint8_t Channel_data[16], flags, packet_sent, packet_count, phase, hopping_frequency[4];
uint16_t bind_counter;
uint8_t channel, tx_addr[5], rx_addr[5], rx_width, sent[32], sent_len;
bool tx_complete=true, ack=false;
uint8_t rx_result=0;
uint8_t convert_channel_8b(uint8_t i){ return Channel_data[i]; }
void trace(const char *tag){ std::printf("%s\n",tag); }
void XN297_RFChannel(uint8_t c){ channel=c; std::printf("H %u\n",c); }
void XN297_SetTXAddr(const uint8_t *p,uint8_t n){ memcpy(tx_addr,p,n); std::printf("TA %u %02X%02X%02X%02X%02X\n",n,p[0],p[1],p[2],p[3],p[4]); }
void XN297_SetRXAddr(const uint8_t *p,uint8_t n){ memcpy(rx_addr,p,5); rx_width=n; std::printf("RA %u %02X%02X%02X%02X%02X\n",n,p[0],p[1],p[2],p[3],p[4]); }
void XN297_WriteEnhancedPayload(uint8_t *p,uint8_t n,uint8_t){ memcpy(sent,p,n); sent_len=n; std::printf("TX %u",n); for(uint8_t i=0;i<n;i++) std::printf("%02X",p[i]); std::printf("\n"); }
void XN297_WritePayload(uint8_t*,uint8_t){}
void XN297_SetPower(){ trace("P"); }
void XN297_SetTxRxMode(int m){ std::printf("M %d\n",m); }
void XN297_Configure(bool,bool,bool){}
bool XN297_IsPacketSent(){ return tx_complete; }
bool XN297_IsRX(){ return ack; }
uint8_t XN297_ReadEnhancedPayload(uint8_t *p,uint8_t){ p[0]=0xD0; return rx_result; }
void XN297_Hopping(int){}
void XN297_ReSendPayload(){}
uint8_t crc8, crc8_polynomial;
void crc8_update(uint8_t byte){ crc8 ^= byte; for(uint8_t i=0;i<8;i++) crc8=(crc8&0x80)?uint8_t((crc8<<1)^crc8_polynomial):uint8_t(crc8<<1); }

#include SOURCE_FILE

static void callback(){ std::printf("C %u\n", SGF22_callback()); }

int main(){
    rx_tx_addr[2]=8; rx_tx_addr[3]=0x92; protocol_flags=0;
    SGF22_init();
    callback();                    // A0
    callback();                    // RX window
    ack=true; rx_result=0; callback(); // accepted empty response
    ack=false;
    for(int i=0;i<14;i++) callback(); // A1 sequence
    for(int i=0;i<240;i++) {       // two complete 120-slot cycles
        callback(); callback();
        if(i==0) { ack=true; rx_result=1; }
        else if(i==1) { ack=true; rx_result=255; }
        else ack=false;
        callback();
        if(i==7 || i==119 || i==127 || i==239) std::printf("MARK %d\n",i);
    }
    // Manual termination during each acquisition phase.
    for(int step=0;step<4;step++) {
        protocol_flags=0; SGF22_init();
        for(int i=0;i<step;i++) callback();
        bind_counter=2; callback(); callback();
    }
    // Manual termination during A1 confirmation must release bind after the
    // shortened confirmation count, not manufacture an ACK.
    protocol_flags=0; SGF22_init(); callback(); callback(); ack=true; rx_result=0; callback();
    bind_counter=2; callback(); callback();
    // All original SGF22 subtypes must retain their native callback path.
    for(uint8_t subtype=0; subtype<5; subtype++) {
        sub_protocol=subtype; protocol_flags=0; rx_tx_addr[2]=8; rx_tx_addr[3]=0x92;
        SGF22_init(); callback(); callback(); callback(); callback();
    }
    return 0;
}
