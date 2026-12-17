// Host harness for Multiprotocol/SGF22_nrf24l01.ino (SAYZON F35 V13 validation).
// Compiles the UNMODIFIED protocol source (path given by -DSGF22_SRC) against recording stubs of the XN297 layer and the
// Multiprotocol globals it uses, so V11 and V13 can be run side by side on identical inputs.
//   trace SUB ID BIND N      event trace of N callbacks (SUB 0..5, ID = 32-bit MProtocol_id hex, BIND 0/1)
//   exhaustive               all 2^24 identity byte triples through F35_set_hops() vs an independent reference (V13 only)
//   generator                all 65536 generator identities: init + bind + flight, checks payload/address/CRC/hops (V13)
//   reinit                   re-initialisation with a changed identity, with and without bind (V13)
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SGF22_NRF24L01_INO
#define SGF22_HUB_TELEMETRY
#define AETR
#define NUM_CHN 16
#define CH5 4
#define CH6 5
#define CH13 12
#define AILERON 0
#define ELEVATOR 1
#define THROTTLE 2
#define RUDDER 3
#define CHANNEL_MIN_COMMAND 409
#define CHANNEL_SWITCH 1106
#define CHANNEL_MAX_COMMAND 1639
#define _BV(b) (1 << (b))
#define BIND_IN_PROGRESS	protocol_flags &= ~_BV(7)
#define BIND_DONE			protocol_flags |= _BV(7)
#define IS_BIND_IN_PROGRESS	((protocol_flags & _BV(7)) == 0)
#define GET_FLAG(ch, mask) (ch ? mask : 0)
#define CH5_SW	(Channel_AUX & _BV(0))
#define CH6_SW	(Channel_AUX & _BV(1))
#define CH7_SW	(Channel_AUX & _BV(2))
#define CH8_SW	(Channel_AUX & _BV(3))
#define CH9_SW	(Channel_AUX & _BV(4))
#define CH10_SW	(Channel_AUX & _BV(5))
#define CH11_SW	(Channel_AUX & _BV(6))
#define CH12_SW	(Channel_AUX & _BV(7))
#define CH13_SW	(Channel_data[CH13] > CHANNEL_SWITCH)
#define debug(...) do{}while(0)
#define debugln(...) do{}while(0)
#define debug_time(...) do{}while(0)
enum { SGF22_F22 = 0, SGF22_F22S = 1, SGF22_J20 = 2, SGF22_CX10 = 3, SGF22_T28 = 4, SGF22_F35 = 5 };
enum TXRX_State { TXRX_OFF, TX_EN, RX_EN };
#define XN297_CRCEN true
#define XN297_SCRAMBLED true
#define XN297_1M false

uint16_t Channel_data[NUM_CHN]; uint8_t Channel_AUX, phase, packet_count, packet_sent, crc8, crc8_polynomial, protocol_flags, sub_protocol;
uint16_t bind_counter; uint8_t rx_tx_addr[5], hopping_frequency[50], packet[50], packet_in[50];
uint8_t flags;
uint8_t v_lipo1, v_lipo2, RX_RSSI, telemetry_link, telemetry_lost; int8_t option;

// ---- recording radio stubs
static FILE *TR; static uint32_t T_US; static int TRACE;
static int plane_mode;            // 0 none, 1 F35 plane: ACKs A0 after 3 attempts, answers status every 2nd flight listen
static uint32_t a0_count, listen_count, rx_count; static uint8_t last_payload[16], last_len; static int last_tx_ch = -1;
static uint8_t tx_addr[5], tx_addr_len;
static void ev(const char *k, const uint8_t *b, int n, int v)
{	if(!TRACE) return; fprintf(TR, "%u %s", T_US, k);
	if(v >= 0) fprintf(TR, " %d", v);
	for(int i = 0; i < n; i++) { fprintf(TR, " %02X", b[i]); }
	fputc('\n', TR); }
static bool XN297_Configure(bool, bool, bool, bool = false) { ev("CFG", 0, 0, -1); return true; }
static void XN297_SetTXAddr(const uint8_t *a, uint8_t l) { memcpy(tx_addr, a, l); tx_addr_len = l; ev("TXADDR", a, l, -1); }
static void XN297_SetRXAddr(const uint8_t *a, uint8_t l) { ev("RXADDR", a, 5, l); }
static void XN297_SetTxRxMode(TXRX_State m) { ev("MODE", 0, 0, m); }
static void XN297_RFChannel(uint8_t c) { last_tx_ch = c; ev("RFCH", 0, 0, c); }
static void XN297_Hopping(uint8_t i) { last_tx_ch = hopping_frequency[i]; ev("RFCH", 0, 0, hopping_frequency[i]); }
static void XN297_SetPower() { ev("PWR", 0, 0, -1); }
static void XN297_WritePayload(uint8_t *m, uint8_t l) { memcpy(last_payload, m, l); last_len = l; ev("TX", m, l, -1); }
static void XN297_WriteEnhancedPayload(uint8_t *m, uint8_t l, uint8_t na)
{	memcpy(last_payload, m, l); last_len = l; if(l == 8 && m[0] == 0xA0) a0_count++; ev("TXE", m, l, na); }
static void XN297_ReSendPayload() { ev("RESEND", 0, 0, -1); }
static bool XN297_IsPacketSent() { return true; }
static bool XN297_IsRX()
{	if(plane_mode != 1) return false;
	if(IS_BIND_IN_PROGRESS) return a0_count >= 3;
	return (++listen_count & 1) == 0; }
static uint8_t XN297_ReadEnhancedPayload(uint8_t *m, uint8_t)
{	if(IS_BIND_IN_PROGRESS) return 0;
	m[0] = (uint8_t)(0x81 + 16 * (rx_count++ % 8)); return 1; }
static void crc8_update(uint8_t b)
{	crc8 ^= b; for(int i = 0; i < 8; i++) crc8 = (crc8 & 0x80) ? (uint8_t)((crc8 << 1) ^ crc8_polynomial) : (uint8_t)(crc8 << 1); }
static uint8_t convert_channel_8b(uint8_t num)
{	uint16_t val = Channel_data[num]; val = ((val << 2) + val) >> 5; if(val <= 32) return 0; if(val >= 288) return 255; return val - 32; }
static void __attribute__((unused)) telemetry_set_input_sync(uint16_t) {}

#include SGF22_SRC

// ---- Multiprotocol.ino behaviour reproduced: set_rx_tx_addr() before every protocol Init()
static void set_rx_tx_addr(uint32_t id)
{	rx_tx_addr[0] = id >> 24; rx_tx_addr[1] = id >> 16; rx_tx_addr[2] = id >> 8; rx_tx_addr[3] = id;
	rx_tx_addr[4] = (rx_tx_addr[2] & 0xF0) | (rx_tx_addr[3] & 0x0F); }
static void sticks(uint32_t k)    // deterministic stick and switch script
{	for(int c = 0; c < NUM_CHN; c++) Channel_data[c] = 1024;
	Channel_data[AILERON] = 204 + (k * 7) % 1640; Channel_data[ELEVATOR] = 1844 - (k * 11) % 1640;
	Channel_data[THROTTLE] = 204 + (k * 3) % 1640; Channel_data[RUDDER] = 204 + (k * 13) % 1640;
	Channel_data[CH5] = (k / 200) % 3 == 0 ? 204 : (k / 200) % 3 == 1 ? 1024 : 1844;
	Channel_AUX = ((k / 300) & 1) ? 0x22 : 0; }
static void start(int sub, uint32_t id, int bind)
{	sub_protocol = sub; protocol_flags = bind ? 0 : 0x80; crc8_polynomial = 0x31; option = 0;
	a0_count = listen_count = rx_count = 0; T_US = 0; plane_mode = (sub == SGF22_F35);
	set_rx_tx_addr(id); sticks(0); SGF22_init(); }
static void run(int n) { for(int k = 0; k < n; k++) { sticks(k); uint16_t d = SGF22_callback(); T_US += d; ev("RET", 0, 0, d); } }

#ifdef V13
// ---- independent reference (written from the research report, not from the firmware): rows as numerically sorted
// channels, permutations as indices into the SORTED channels, sum computed in 32-bit and reduced explicitly
static const uint8_t REF_SORTED[5][4] = { {12,27,42,57}, {15,30,45,61}, {18,33,49,65}, {21,36,52,68}, {24,39,55,71} };
static const uint8_t REF_PERM[4][4] = { {0,2,1,3}, {0,3,2,1}, {0,1,2,3}, {0,3,1,2} };
static void reference(uint32_t a, uint32_t b, uint32_t c, uint8_t out[4], int *row, int *sel)
{	uint32_t s = (a + b + c) % 256u; *row = (int)(s % 5u); *sel = (int)(s % 4u);
	for(int i = 0; i < 4; i++) out[i] = REF_SORTED[*row][REF_PERM[*sel][i]]; }
static int exhaustive()
{	uint32_t bad = 0, overflow = 0, rows[5] = {0}, sels[4] = {0};
	for(uint32_t id = 0; id < (1u << 24); id++)
	{	const uint8_t a = id >> 16, b = id >> 8, c = id;
		memset(hopping_frequency, 0xEE, sizeof hopping_frequency);
		rx_tx_addr[0] = 0x55; rx_tx_addr[1] = a; rx_tx_addr[2] = b; rx_tx_addr[3] = c; rx_tx_addr[4] = 0x99;
		F35_set_hops();
		uint8_t ref[4]; int row, sel; reference(a, b, c, ref, &row, &sel);
		bool ok = memcmp(hopping_frequency, ref, 4) == 0;
		for(int i = 4; i < 50; i++) ok &= hopping_frequency[i] == 0xEE;                     // nothing written past 4
		for(int i = 0; i < 4; i++) for(int j = i + 1; j < 4; j++) ok &= hopping_frequency[i] != hopping_frequency[j];
		ok &= rx_tx_addr[0] == 0x55 && rx_tx_addr[1] == a && rx_tx_addr[2] == b && rx_tx_addr[3] == c && rx_tx_addr[4] == 0x99;
		if(a + b + c > 255) overflow++;
		rows[row]++; sels[sel]++;
		if(!ok && bad++ < 10) printf("MISMATCH %02X %02X %02X\n", a, b, c); }
	printf("exhaustive: identities=%u mismatches=%u overflowing_sums=%u rows=%u/%u/%u/%u/%u selectors=%u/%u/%u/%u\n",
		1u << 24, bad, overflow, rows[0], rows[1], rows[2], rows[3], rows[4], sels[0], sels[1], sels[2], sels[3]);
	return bad != 0; }
static int generator()
{	uint32_t bad = 0, n = 0;
	for(uint32_t lo = 0; lo < 65536; lo++)
	{	const uint32_t id = 0xA5000000u | ((lo * 2654435761u) & 0x00FF0000u) | lo;   // vary bytes 0/1 too: must not matter
		start(SGF22_F35, id, 1);
		uint8_t init_hops[4]; memcpy(init_hops, hopping_frequency, 4);
		uint8_t bind_id[3] = {0}; int ch[8]; int nch = 0; uint8_t addr[5] = {0}; bool got_addr = false;
		TRACE = 0;
		for(int k = 0; k < 400 && nch < 8; k++)
		{	sticks(k); uint16_t d = SGF22_callback(); T_US += d;
			if(last_len == 8 && (last_payload[0] == 0xA0 || last_payload[0] == 0xA1)) memcpy(bind_id, last_payload + 5, 3);
			if(!IS_BIND_IN_PROGRESS && !got_addr) { memcpy(addr, tx_addr, 5); got_addr = tx_addr_len == 5; }
			if(!IS_BIND_IN_PROGRESS && last_len == 9 && (packet_count & 1) == 1) { ch[nch++] = last_tx_ch; last_len = 0; } }
		uint8_t ref[4]; int row, sel; reference(bind_id[0], bind_id[1], bind_id[2], ref, &row, &sel);
		crc8 = 0; crc8_polynomial = 0x07; crc8_update(0x55); crc8_update(bind_id[0]); crc8_update(bind_id[1]); crc8_update(bind_id[2]);
		bool ok = got_addr && nch == 8 && addr[0] == 0x55 && memcmp(addr + 1, bind_id, 3) == 0 && addr[4] == crc8
			&& bind_id[0] == (uint8_t)(lo >> 8) && bind_id[1] == 0 && bind_id[2] == (uint8_t)lo && memcmp(init_hops, ref, 4) == 0;
		for(int i = 0; i < 8; i++) ok &= ch[i] == ref[i & 3];
		n++; if(!ok && bad++ < 10) printf("GEN MISMATCH id=%08X bind=%02X %02X %02X\n", id, bind_id[0], bind_id[1], bind_id[2]); }
	printf("generator: identities=%u mismatches=%u (bind payload bytes 5-7 = flight address bytes 1-3, CRC, 8 flight hops)\n", n, bad);
	return bad != 0; }
static int reinit()
{	int bad = 0; uint8_t ref[4]; int row, sel;
	const uint32_t ids[] = { 0x00000892, 0x000008B1, 0x0000088E, 0x00000897, 0x00000893, 0x00002F3D, 0x00008892 };
	for(int bind = 0; bind < 2; bind++) for(unsigned i = 0; i < sizeof ids / 4; i++)
	{	start(SGF22_F35, ids[i], bind); run(60);                              // previous identity in flight
		const uint32_t nid = ids[(i + 3) % (sizeof ids / 4)];
		start(SGF22_F35, nid, bind);                                          // radio changes RX num / rebind
		reference(nid >> 8 & 0xFF, 0, nid & 0xFF, ref, &row, &sel);
		bad += memcmp(hopping_frequency, ref, 4) != 0; run(400);
		bad += memcmp(hopping_frequency, ref, 4) != 0 || IS_BIND_IN_PROGRESS; }
	printf("reinit: cases=14 failures=%d\n", bad); return bad != 0; }
#endif

int main(int argc, char **argv)
{	TR = stdout;
	if(argc >= 6 && !strcmp(argv[1], "trace")) { TRACE = 1; start(atoi(argv[2]), strtoul(argv[3], 0, 16), atoi(argv[4])); run(atoi(argv[5])); return 0; }
#ifdef V13
	if(argc >= 2 && !strcmp(argv[1], "exhaustive")) return exhaustive();
	if(argc >= 2 && !strcmp(argv[1], "generator")) return generator();
	if(argc >= 2 && !strcmp(argv[1], "reinit")) return reinit();
	if(argc >= 5 && !strcmp(argv[1], "ident"))       // firmware F35_set_hops() on given bytes: prints the 4 channels
	{	rx_tx_addr[0] = 0x55; for(int i = 0; i < 3; i++) rx_tx_addr[1 + i] = strtoul(argv[2 + i], 0, 16);
		F35_set_hops(); printf("%d %d %d %d\n", hopping_frequency[0], hopping_frequency[1], hopping_frequency[2], hopping_frequency[3]); return 0; }
#endif
	fprintf(stderr, "usage: see header\n"); return 2; }
