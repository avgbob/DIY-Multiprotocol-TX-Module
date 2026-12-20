// Compile the staged and baseline V13 dispatchers against the same radio stubs.
#include <initializer_list>
#include <cassert>
#include <cstdio>
#define main v13_test_main
#define SGF22_P51 6
static bool txDone=true;
#include "instrumented.cpp"
#undef main
static int reply=-1;
static unsigned width;
static uint8_t P51_read(uint8_t *out, uint8_t maxlen) {
    width=maxlen;
    if(reply<0 || reply>maxlen) return 255;
    if(reply==6) {
        memcpy(out,"\x51\0\0",3);
        memcpy(out+3,rx_tx_addr+1,3);
    }
    if(reply==1) out[0]=0xd0;
    return reply;
}
static unsigned tick() {
    unsigned delay=SGF22_callback();
    assert(delay>0 && delay<=15917);
    T_US+=delay;
    return delay;
}
static void slot(int answer,bool done=true) {
    reply=answer;
    txDone=done;
    const unsigned t=T_US;
    assert(p51::step==p51::Send);
    tick();
    while(p51::step!=p51::Send) tick();
    assert(T_US-t==p51::period);
}
int main() {
    const unsigned id=0x0814; // input vector, never fixed in the firmware
    // Exercise all possible TX completion poll results on the ACKed A0.
    for(unsigned done=125;done<=600;done+=25) {
        start(6,id,1);
        txDone=false;
        reply=0;
        tick();
        while(T_US<done) tick();
        txDone=true;
        assert(tick()==700 && T_US==done+700);
        tick();
        assert(p51::stage==p51::Tail && T_US==15917);
        slot(0);slot(0);
        assert(p51::stage==p51::Confirm && T_US==47751);
    }
    start(6,id,1);
    assert(last_tx_ch==28 && !memcmp(tx_addr,"\xc7\x95\x3c\xbb\xa5",5));
    for(int r : {-1,1,255}) {slot(r);assert(p51::stage==p51::Acquire);}
    slot(0,false);assert(p51::stage==p51::Acquire);
    slot(0);slot(0);slot(-1);
    assert(p51::stage==p51::Confirm);
    slot(6);assert(width==6 && p51::confirmations==2);
    slot(0,false);assert(p51::stage==p51::Acquire && !p51::confirmations);
    bind_counter=2;tick();tick();assert(p51::stage==p51::Stopped);
    start(6,0x1234,0);assert(p51::stage==p51::Control && rx_tx_addr[1]==0x12);
    slot(1);assert(width==1);
    start(6,id,1);
    slot(0);slot(-1);slot(0);
    for(int i=0;i<14;i++) slot(-1);
    assert(p51::stage==p51::Control && p51::confirmations==0);
    start(6,id,1);
    for(int i=0;i<NUM_CHN;i++) Channel_data[i]=1024;
    Channel_data[THROTTLE]=204; Channel_data[CH5]=1844; Channel_AUX=0;
    puts("time_us,channel,address,payload,pid_from_anchor");
    for(int k=0;k<17+241;k++) {
        unsigned t=T_US;
        uint8_t addr[5];memcpy(addr,tx_addr,5);
        slot(k==0 || k==1 ? 0 : k==9 ? 6 : -1);
        if(k<17) {
            assert(last_tx_ch==28 && last_len==8 && last_payload[0]==(k<3?0xa0:0xa1));
            assert(t==unsigned(k)*15917);
        } else {
            static const int hops[]={21,52,36,68};
            int s=(k-17)%120;
            assert(t==270589u+(k-17)/2*7960u+((k-17)%2)*3973u);
            assert(last_tx_ch==hops[(s/2)%4] && last_len==9);
            assert(last_payload[0]==(0x80|(s/8)*4|(s%2)));
            assert(!memcmp(last_payload+1,"\x01\x80\x80\x80\x18\x00\x10\x42",8));
            assert(!memcmp(addr,"\x55\x08\0\x14\x8f",5));
        }
        printf("%u,%d,",t,last_tx_ch);
        for(auto b:addr) printf("%02x",b);
        putchar(',');
        for(int j=0;j<last_len;j++)printf("%02x",last_payload[j]);
        printf(",%d\n",(2+k)%4);
    }
    assert(p51::confirmations==2);
    Channel_data[THROTTLE]=1844;
    Channel_AUX=0x02;slot(1);
    assert(last_payload[1]==255 && last_payload[6]==0x20 && !(last_payload[0]&128));
    Channel_AUX=0;slot(-1);assert(!(last_payload[0]&128));
}
