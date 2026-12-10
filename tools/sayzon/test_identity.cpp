// Build from repo root: c++ -std=c++11 tools/sayzon/test_identity.cpp -o /tmp/test_identity
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <cstdint>
#include <cstring>

#define SGF22_NRF24L01_INO
#define debugln(...)
#define GET_FLAG(condition,flag) ((condition) ? (flag) : 0)
#define BIND_IN_PROGRESS (binding=true)
#define BIND_DONE (binding=false)
#define IS_BIND_IN_PROGRESS binding
enum {AILERON,ELEVATOR,THROTTLE,RUDDER,CH5,CH6};
enum {SGF22_F22,SGF22_F22S,SGF22_J20,SGF22_CX10,SGF22_T28,SGF22_F35};
enum {TXRX_OFF,TX_EN,RX_EN};
enum {XN297_CRCEN=1,XN297_SCRAMBLED=1,XN297_1M=0};
enum {CHANNEL_MIN_COMMAND=64,CHANNEL_MAX_COMMAND=192};
bool binding, ack, CH6_SW;
enum {CH5_SW=0,CH7_SW=0,CH8_SW=0,CH9_SW=0,CH10_SW=0,CH11_SW=0,CH12_SW=0,CH13_SW=0};
uint8_t RX_num, sub_protocol=SGF22_F35, packet[32],packet_in[32],rx_tx_addr[5];
uint8_t Channel_data[16], flags, packet_sent,packet_count,phase,hopping_frequency[4];
uint16_t bind_counter;
uint8_t channel,tx_addr[5],rx_addr[5],rx_width,sent[12],sent_len;
uint8_t convert_channel_8b(uint8_t i){return Channel_data[i];}
void XN297_RFChannel(uint8_t c){channel=c;}
void XN297_SetTXAddr(const uint8_t *p,uint8_t n){assert(n==5);memcpy(tx_addr,p,5);}
void XN297_SetRXAddr(const uint8_t *p,uint8_t n){memcpy(rx_addr,p,5);rx_width=n;}
void XN297_WriteEnhancedPayload(uint8_t *p,uint8_t n,uint8_t){memcpy(sent,p,n);sent_len=n;}
bool tx_complete=true;
bool XN297_IsPacketSent(){return tx_complete;}
bool XN297_IsRX(){return ack;}
uint8_t XN297_ReadEnhancedPayload(uint8_t*,uint8_t){return 0;}
void XN297_SetPower(){}
void XN297_SetTxRxMode(int){}
void XN297_Hopping(int){}
void XN297_ReSendPayload(){}
void XN297_WritePayload(uint8_t*,uint8_t){}
void XN297_Configure(bool,bool,bool){}
uint8_t crc8, crc8_polynomial;
static inline void crc8_update(uint8_t byte){
    crc8 ^= byte;
    for(int i=0;i<8;++i)
        crc8 = (crc8 & 0x80) ? (crc8 << 1) ^ crc8_polynomial : crc8 << 1;
}
#include "../../Multiprotocol/SGF22_nrf24l01.ino"

int main(){
    const uint8_t addresses[][5]={{0x55,8,0,0x92,0x14},{0x55,8,0,0xb1,0xfd},
        {0x55,13,0,0x92,0xd4},{0x55,0x6e,0,0x92,0xac},{0x55,9,0,0x92,0x7f}};
    const uint8_t rows[][4]={{24,55,39,71},{12,42,27,57}};
    const uint8_t bind[]={0xc7,0x95,0x3c,0xbb,0xa5};
    for(int slot: {0,1,2,3,4,5,63}){
        RX_num=slot;
        const uint8_t *addr=addresses[slot<5?slot:0];
        const uint8_t *row=rows[slot==1 || slot==3 || slot==4];
        rx_tx_addr[2]=addr[1];
        rx_tx_addr[3]=addr[3];
        binding=true;
        SGF22_init();
        assert(binding && channel==28 && !memcmp(tx_addr,bind,5));
        assert(rx_width==0 && !memcmp(rx_addr,bind,5));
        for(int attempt=0;attempt<2;++attempt){
            ack=attempt;
            assert(SGF22_callback()==125 && sent_len==8);
            assert(!memcmp(sent,"\xA0\x09\x0B\x81\x00",5) && !memcmp(sent+5,addr+1,3));
            assert(SGF22_callback()==700);
            assert(SGF22_callback()==(ack?100:15085));
        }
        for(int n=0;n<14;++n){
            assert(SGF22_callback()==15910 && sent_len==8);
            assert(!memcmp(sent,"\xA1\0\0\0\0",5) && !memcmp(sent+5,addr+1,3));
        }
        assert(!binding && !memcmp(tx_addr,addr,5) && !memcmp(rx_addr,addr,5) && rx_width==1);
        ack=false;
        for(int n=0;n<248;++n){
            CH6_SW=n==10;
            Channel_data[CH5]=(n%3)*100;
            Channel_data[AILERON]=255;
            assert(SGF22_callback()==125 && channel==row[(n/2)%4] && sent_len==9);
            const uint8_t expected[]={uint8_t((n<10?128:0)+4*((n/8)%15)+n%2),
                1,1,1,255,uint8_t(0x10+4*(n%3)),uint8_t(CH6_SW?32:0),16,66};
            assert(!memcmp(sent,expected,9));
            assert(SGF22_callback()==700 && SGF22_callback()==3145);
        }
    }
    for(unsigned value=0;value<=255;++value){
        for(unsigned ch=0;ch<4;++ch)
            Channel_data[ch]=uint8_t(value+67*ch);
        F35_build_control_packet();
        assert(packet[1]==(Channel_data[THROTTLE] ? Channel_data[THROTTLE] : 1) && packet[2]==(Channel_data[RUDDER] ? Channel_data[RUDDER] : 1));
        assert(packet[3]==(Channel_data[ELEVATOR] ? Channel_data[ELEVATOR] : 1) && packet[4]==(Channel_data[AILERON] ? Channel_data[AILERON] : 1));
    }
    // Manual termination during each acquisition phase and confirmation.
    for(int phase_index=0;phase_index<4;++phase_index){
        binding=true;
        SGF22_init();
        ack=true;
        for(int step=0;step<phase_index;++step) SGF22_callback();
        bind_counter=2; // actual framework End_Bind effect
        assert(SGF22_callback()==15910 && bind_counter==1 && binding);
        assert(SGF22_callback()==15910 && bind_counter==0 && !binding);
        assert(SGF22_callback()==125 && sent_len==9);
    }
    binding=true;
    SGF22_init();
    tx_complete=false;
    assert(SGF22_callback()==125);
    for(int us=125;us<600;us+=25) assert(SGF22_callback()==25);
    assert(SGF22_callback()==15910-600);
    bind_counter=2;
    SGF22_callback(); SGF22_callback();
    assert(SGF22_callback()==125 && sent_len==9);
    for(int us=125;us<600;us+=25) assert(SGF22_callback()==25);
    assert(SGF22_callback()==3970-600);
    SGF22_set_hops(0x6e,0x92);
    assert(!memcmp(hopping_frequency,rows[1],4));
    // Align one stock observation, then advance solely from recorded time gaps.
    rx_tx_addr[2]=8;
    rx_tx_addr[3]=0xb1;
    binding=false;
    SGF22_init();
    assert(!binding && rx_width==1 && !memcmp(tx_addr,addresses[1],5));
    assert(!memcmp(rx_addr,addresses[1],5));
    CH6_SW=false;
    tx_complete=true;
    // First 20 stock observations from December 9 capture, research commit cac628697a4935f563d587900c8ae41d4c31b6e6.
    const unsigned stock[][3]={
        {27856,12,0x90},
        {3968,12,0x91},
        {27857,12,0x94},
        {3973,12,0x95},
        {27848,12,0x98},
        {3974,12,0x99},
        {27855,12,0x9C},
        {31822,12,0xA0},
        {3969,12,0xA1},
        {27854,12,0xA4},
        {3967,12,0xA5},
        {27852,12,0xA8},
        {31824,12,0xAC},
        {3972,12,0xAD},
        {27855,12,0xB0},
        {31827,12,0xB4},
        {31847,12,0xB8},
        {3951,12,0xB9},
        {31835,12,0x81},
        {59670,12,0x88}
    };
    int next=0, target=32;
    for(int i=0;i<20;++i){
        if(i) target+=(stock[i][0]+1988)/3977;
        while(next<=target){
            assert(SGF22_callback()==125);
            assert(SGF22_callback()==700 && SGF22_callback()==3145);
            ++next;
        }
        assert(channel==stock[i][1] && sent[0]==stock[i][2]);
    }
    // Representative row and carry vectors. Full-domain enumeration is
    // intentionally excluded: it cannot establish the nonzero-middle-byte
    // protocol rule and is not a stock-observation test.
    const uint8_t all_rows[5][4]={{12,42,27,57},{15,45,30,61},{18,49,33,65},{21,52,36,68},{24,55,39,71}};
    const uint8_t vectors[][2]={{0,0},{8,0x92},{8,0xb1},{0x0d,0x92},{0x09,0x92},
        {0xff,1},{0x80,0x80},{0xfe,0xff},{0x01,0x04}};
    for(const auto &vector : vectors){
        unsigned a=vector[0], z=vector[1];
        rx_tx_addr[2]=a;
        rx_tx_addr[3]=z;
        F35_initialize_identity();
        uint8_t previous[]={0x55,uint8_t(a),0,uint8_t(z),0};
        for(int i=0;i<4;++i){
            previous[4]^=previous[i];
            for(int bit=0;bit<8;++bit)
                previous[4]=(previous[4]<<1)^((previous[4]&0x80)?7:0);
        }
        assert(!memcmp(rx_tx_addr,previous,5));
        SGF22_set_hops(a,z);
        assert(!memcmp(hopping_frequency,all_rows[uint8_t(a+z)%5],4));
    }
    // Legacy SGF22 subtype bind channels, shared hop rows and CX10 overrides.
    const uint8_t bind_channels[]={78,10,28,48,28};
    for(uint8_t subtype=0;subtype<5;++subtype){
        sub_protocol=subtype;
        rx_tx_addr[2]=8; rx_tx_addr[3]=0x92;
        SGF22_init();
        assert(binding && bind_counter==50 && channel==bind_channels[subtype]);
        if(subtype!=SGF22_CX10) assert(!memcmp(hopping_frequency,rows[0],4));
        else {
            const uint8_t cx[]={0x3b,0x4b,0x46,0x41};
            assert(rx_tx_addr[2]==0x50 && rx_tx_addr[3]==0xe1);
            assert(!memcmp(hopping_frequency,cx,4));
        }
        assert(SGF22_callback()==1550 && bind_counter==49);
    }
}
