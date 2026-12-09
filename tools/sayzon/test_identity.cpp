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
    // Manual termination during each acquisition phase and confirmation.
    for(int phase_index=0;phase_index<4;++phase_index){
        SGF22_init();
        ack=true;
        for(int step=0;step<phase_index;++step) SGF22_callback();
        bind_counter=2; // actual framework End_Bind effect
        assert(SGF22_callback()==15910 && bind_counter==1 && binding);
        assert(SGF22_callback()==15910 && bind_counter==0 && !binding);
        assert(SGF22_callback()==125 && sent_len==9);
    }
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
    SGF22_init();
    F35_start_flight();
    CH6_SW=false;
    tx_complete=true;
    FILE *scan=fopen("docs/captures/2026-12-09/scan.txt","r");
    assert(scan);
    int next=0, target=32;
    char line[256];
    for(int i=0;i<20;++i){
        unsigned gap, observed_channel, sequence;
        assert(fgets(line,sizeof(line),scan));
        assert(sscanf(line,"RX: %uus C=%u Enhanced pid=%*u S=Y A= 55 08 00 B1 FD P(9)= %x",
                      &gap,&observed_channel,&sequence)==3);
        if(i) target+=(gap+1988)/3977;
        while(next<=target){
            assert(SGF22_callback()==125);
            assert(SGF22_callback()==700 && SGF22_callback()==3145);
            ++next;
        }
        assert(channel==observed_channel && sent[0]==sequence);
    }
    fclose(scan);
}
