// KF8XX host tests. Simulation only: no radio, no hardware.
// Usage: test_kf8xx <data.txt> [results.json]
#include "harness.h"

// The firmware sources, unmodified
#include "Convert.ino"
#include "NRF24l01_SPI.ino"
#include "KF8XX_nrf24l01.ino"

#include <map>
#include <set>
#include <algorithm>

#include "ref_codec.h"

// Error free inverse of the coding, used where the Viterbi decoder would be too slow. Checked against it in T06.
static bool fast_decode(const uint8_t *coded, uint8_t *plain)
{
	static uint8_t wh[30]; static bool init = false;
	if(!init) { ref_pn9(wh, 30); init = true; }
	uint8_t prev = 0;
	for(int i = 0; i < 15; i++)
	{
		uint16_t w = KF8XX_interleave(((coded[2 * i] ^ wh[2 * i]) << 8) | (coded[2 * i + 1] ^ wh[2 * i + 1]));
		uint8_t x = 0;
		for(int b = 0; b < 8; b++) { x = (x << 1) | (((w >> 15) ^ (w >> 14)) & 1); w <<= 2; }
		if(i) plain[i - 1] = (prev << 1) | (x >> 7); else if(x & 0x80) return false;
		prev = x;
	}
	uint8_t t[30];
	plain[14] = prev << 1; ref_encode(plain, t); if(!memcmp(t, coded, 30)) return true;
	plain[14] |= 1; ref_encode(plain, t); return !memcmp(t, coded, 30);
}

// ---------------------------------------------------------------------------------------------------------------
// Test bookkeeping
// ---------------------------------------------------------------------------------------------------------------
struct Result { std::string name; long checks; long fails; std::string note; };
static std::vector<Result> results;
static Result *cur;
static void begin(const char *name) { results.push_back(Result{ name, 0, 0, "" }); cur = &results.back(); }
#define CHECK(c) do { cur->checks++; if(!(c)) { if(cur->fails < 5) printf("    FAIL %s:%d %s\n", __FILE__, __LINE__, #c); cur->fails++; } } while(0)
static void note(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void note(const char *fmt, ...) { char b[400]; va_list a; va_start(a, fmt); vsnprintf(b, sizeof(b), fmt, a); va_end(a); if(!cur->note.empty()) cur->note += "; "; cur->note += b; }

static bool hex2(const std::string &h, uint8_t *out, size_t n) { if(h.size() != 2 * n) return false; for(size_t i = 0; i < n; i++) { unsigned v; if(sscanf(h.c_str() + 2 * i, "%2x", &v) != 1) return false; out[i] = v; } return true; }

struct Vec { std::string name; uint8_t pt[15], coded[30], air[36]; };
struct Frame { std::string kind; uint8_t pt[15], coded[30]; long count; };
static std::vector<Vec> vecs;
static std::vector<Frame> frames;

static bool load(const char *path)
{
	FILE *f = fopen(path, "r");
	if(!f) return false;
	char t[8], a[80], b[80], c[80], d[100];
	long n;
	char line[600];
	while(fgets(line, sizeof(line), f))
	{
		if(sscanf(line, "%7s", t) != 1) continue;
		if(!strcmp(t, "V") && sscanf(line, "%*s %79s %79s %79s %99s", a, b, c, d) == 4)
		{
			Vec v; v.name = a;
			if(!hex2(b, v.pt, 15) || !hex2(c, v.coded, 30) || !hex2(d, v.air, 36)) return false;
			vecs.push_back(v);
		}
		else if(!strcmp(t, "F") && sscanf(line, "%*s %79s %79s %79s %ld", a, b, c, &n) == 4)
		{
			Frame fr; fr.kind = a; fr.count = n;
			if(!hex2(b, fr.pt, 15) || !hex2(c, fr.coded, 30)) return false;
			frames.push_back(fr);
		}
	}
	fclose(f);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------
// Simulation of the module main loop and of an aircraft (the aircraft behaviour is the INFERRED model of the spec)
// ---------------------------------------------------------------------------------------------------------------
static uint32_t rng_state = 12345;
static uint32_t rng() { rng_state ^= rng_state << 13; rng_state ^= rng_state >> 17; rng_state ^= rng_state << 5; return rng_state; }

struct Aircraft
{
	bool on;
	uint8_t id[3];
	uint64_t t_on;			// first frame
	int accept_needed;		// paired bind frames carrying its ID it wants to hear before it stops its own frames
	int accepted;
	bool linked;
	uint64_t t_linked;
	uint64_t next_frame;	// index of the next frame to offer
	uint8_t coded[30];
	long offered, received;
	bool corrupt;			// flip one random bit in every frame
};
static const uint32_t AC_SLOT = 6388, AC_FRAMES = 12, AC_PERIOD = 109665, AIR = 1152;
static uint64_t ac_frame_time(const Aircraft &a, uint64_t n) { return a.t_on + (n / AC_FRAMES) * AC_PERIOD + (n % AC_FRAMES) * AC_SLOT; }
static const uint32_t AC_TURNAROUND = 500;	// each side of the listen window: 37.6ms of RF silence gives about 36.6ms of reception
static bool ac_listening(const Aircraft &a, uint64_t t0, uint64_t t1)
{// between the end of its 12th frame and its next first frame, on channel 50
	if(!a.on || a.linked || t0 < a.t_on) return false;
	uint64_t p = (t0 - a.t_on) % AC_PERIOD;
	uint64_t lo = (AC_FRAMES - 1) * AC_SLOT + AIR + AC_TURNAROUND;
	return p >= lo && p + (t1 - t0) <= AC_PERIOD - AC_TURNAROUND;
}

struct Cb { uint64_t t; uint8_t phase_before; uint16_t ret; };
static std::vector<Cb> cblog;
static std::vector<Aircraft> fleet;
static size_t heard_idx = 0;

static void sim_reset_all()
{
	sim_now = 1000; cblog.clear(); fleet.clear(); sim_nrf_reset(); heard_idx = 0;
	memset(sim_ee, 0xFF, sizeof(sim_ee)); sim_ee_writes = 0; sim_ee_oob = 0;
	for(int i = 0; i < NUM_CHN; i++) Channel_data[i] = CHANNEL_MID;
	Channel_data[THROTTLE] = CHANNEL_MIN_100;
	protocol_flags = _BV(2) /* power flag: high power once linked */; option = 0; RX_num = 0; sub_protocol = 0; prev_power = 0xFD;
	crc16_polynomial = 0x1021;
	rx_tx_addr[0] = 0x9A; rx_tx_addr[1] = 0x31; rx_tx_addr[2] = 0xF7; rx_tx_addr[3] = 0xC4; rx_tx_addr[4] = 0x05;
	memset(rx_id, 0, sizeof(rx_id));
}
static Aircraft make_aircraft(uint8_t a, uint8_t b, uint8_t c, uint64_t t_on, int accept)
{
	Aircraft x; memset(&x, 0, sizeof(x));
	x.on = true; x.id[0] = a; x.id[1] = b; x.id[2] = c; x.t_on = t_on; x.accept_needed = accept;
	uint8_t pt[15]; ref_rx_frame(x.id, pt); ref_encode(pt, x.coded);
	return x;
}
static void sim_start(bool bind)
{
	if(bind) BIND_IN_PROGRESS; else BIND_DONE;
	KF8XX_init();
}
// Run the protocol callback as the main loop does, until the given time
static void sim_run(uint64_t until)
{
	while(sim_now < until)
	{
		sim_busy = 0;
		uint8_t ph = phase;
		uint16_t d = KF8XX_callback();
		cblog.push_back(Cb{ sim_now, ph, d });
		uint64_t next = sim_now + d, from = sim_time();
		for(size_t k = 0; k < fleet.size(); k++)
		{// what the module hears: the radio does not change between the end of this callback and the next one
			Aircraft &a = fleet[k];
			if(!a.on) continue;
			for(;;)
			{
				uint64_t t0 = ac_frame_time(a, a.next_frame);
				if(t0 + AIR > next) break;
				a.next_frame++;
				if(a.linked && t0 >= a.t_linked) continue;
				if(t0 < from) continue;							// radio was reconfigured during the frame
				uint8_t pl[30]; memcpy(pl, a.coded, 30);
				if(a.corrupt) { uint32_t r = rng() % 240; pl[r / 8] ^= 1 << (r % 8); }
				a.offered++;
				if(sim_rx_offer(t0, 51, REF_ADDR, pl, 30)) a.received++;
			}
		}
		sim_busy = 0; sim_now = next;
		sim_advance(sim_now);
		for(; heard_idx < nrf.tx.size(); heard_idx++)
		{// what the aircraft hear: frames that went on air completely
			const SimTx &t = nrf.tx[heard_idx];
			uint64_t t0 = t.t_air, t1 = t0 + AIR;
			for(size_t k = 0; k < fleet.size(); k++)
			{
				Aircraft &a = fleet[k];
				if(t.ch != 50 || t.len != 30 || memcmp(t.addr, REF_ADDR, 5) || !ac_listening(a, t0, t1)) continue;
				uint8_t pt[15];
				if(ref_decode(t.pl, pt) != 0 || !ref_outer_ok(pt) || !ref_inner_ok(pt)) continue;
				if(memcmp(pt + 9, a.id, 3)) continue;			// not a paired frame for this aircraft
				if(++a.accepted >= a.accept_needed) { a.linked = true; a.t_linked = t1; }
			}
		}
	}
}
static long first_tx_on_channel_not(uint8_t ch) { for(size_t i = 0; i < nrf.tx.size(); i++) if(nrf.tx[i].ch != ch) return i; return -1; }

// ---------------------------------------------------------------------------------------------------------------
int main(int argc, char **argv)
{
	if(argc < 2 || !load(argv[1])) { printf("cannot load data file\n"); return 2; }
	uint8_t a[64], b[64];

	begin("T01 whitening table equals PN9 x^9+x^5+1 seed 1FF bit reversed");
	ref_pn9(a, 30);
	for(int i = 0; i < 30; i++) CHECK(KF8XX_whitening[i] == a[i]);

	begin("T02 interleaver bit trick equals the 4x4 definition for all 65536 words and is its own inverse");
	for(uint32_t w = 0; w < 65536; w++)
	{
		uint8_t in[2] = { (uint8_t)(w >> 8), (uint8_t)w }, out[2];
		ref_bytes(ref_interleave(ref_bits(in, 2)), out);
		uint16_t x = KF8XX_interleave(w);
		CHECK(x == ((out[0] << 8) | out[1]));
		CHECK(KF8XX_interleave(x) == w);
	}

	begin("T03 reference vectors: firmware encoder, decoder and on air bytes are byte exact");
	CHECK(vecs.size() == 16);
	for(size_t i = 0; i < vecs.size(); i++)
	{
		const Vec &v = vecs[i];
		KF8XX_encode(v.pt, a); CHECK(memcmp(a, v.coded, 30) == 0);
		ref_encode(v.pt, a); CHECK(memcmp(a, v.coded, 30) == 0);
		CHECK(ref_decode(v.coded, a) == 0 && memcmp(a, v.pt, 15) == 0);
		CHECK(fast_decode(v.coded, a) && memcmp(a, v.pt, 15) == 0);
		// through the radio driver: preamble + address + payload as the NRF24L01 would send them
		sim_reset_all(); KF8XX_RF_init(); memcpy(packet, v.coded, 30); KF8XX_send(52);
		sim_now += 3000; sim_advance(sim_now);
		CHECK(nrf.tx.size() == 1);
		if(nrf.tx.size() == 1)
		{
			uint8_t air[36]; air[0] = (nrf.tx[0].addr[0] & 0x80) ? 0xAA : 0x55;
			memcpy(air + 1, nrf.tx[0].addr, 5); memcpy(air + 6, nrf.tx[0].pl, 30);
			CHECK(nrf.tx[0].len == 30 && memcmp(air, v.air, 36) == 0);
		}
	}
	note("%zu vectors", vecs.size());

	begin("T04 all captured frames: encode equals the captured block, decode, outer CRC, inner CRC, additive check");
	{
		long ntx = 0, nrx = 0; std::set<std::string> uniq;
		for(size_t i = 0; i < frames.size(); i++)
		{
			const Frame &f = frames[i];
			uniq.insert(std::string((const char *)f.pt, 15));
			KF8XX_encode(f.pt, a); CHECK(memcmp(a, f.coded, 30) == 0);
			ref_encode(f.pt, a); CHECK(memcmp(a, f.coded, 30) == 0);
			CHECK(ref_decode(f.coded, a) == 0 && memcmp(a, f.pt, 15) == 0);
			CHECK(fast_decode(f.coded, a) && memcmp(a, f.pt, 15) == 0);
			uint16_t c = KF8XX_outer_crc(f.pt); CHECK(f.pt[13] == (c >> 8) && f.pt[14] == (c & 0xFF)); CHECK(ref_outer_ok(f.pt));
			CHECK(ref_crc_ccitt(f.pt, 13, KF8XX_CRC_SEED) == ((f.pt[13] << 8) | f.pt[14]));
			CHECK(f.pt[0] == 0x20);
			if(f.kind == "receiver")
			{
				nrx++;
				uint8_t id[3]; CHECK(KF8XX_parse_rx_packet(f.coded, id) && memcmp(id, f.pt + 3, 3) == 0);
				CHECK(!ref_inner_ok(f.pt));
				ref_rx_frame(f.pt + 3, a); CHECK(memcmp(a, f.pt, 15) == 0);
			}
			else
			{
				ntx++;
				c = KF8XX_inner_crc(f.pt); CHECK(f.pt[1] == (c >> 8) && f.pt[12] == (c & 0xFF)); CHECK(ref_inner_ok(f.pt));
				uint8_t id[3]; CHECK(!KF8XX_parse_rx_packet(f.coded, id));
				// frame builder from the fields alone
				memcpy(a, f.pt, 15); a[0] = a[1] = a[12] = a[13] = a[14] = 0;
				KF8XX_finish_packet(a); CHECK(memcmp(packet, f.coded, 30) == 0 && memcmp(a, f.pt, 15) == 0);
			}
		}
		CHECK(frames.size() == 448); CHECK(uniq.size() == 448); CHECK(ntx == 445 && nrx == 3);
		note("%zu frames, %ld transmitter, %ld receiver", frames.size(), ntx, nrx);
	}

	begin("T05 frame builders reproduce the captured bind and operational frames from identities and stick values");
	{
		// inverse of the channel conversion
		int thr_of[256], st_of[256]; for(int i = 0; i < 256; i++) thr_of[i] = st_of[i] = -1;
		for(int v = 0; v < 2048; v++)
		{
			Channel_data[THROTTLE] = v; thr_of[convert_channel_8b(THROTTLE)] = v;
			Channel_data[AILERON] = v; st_of[(uint8_t)convert_channel_16b_limit(AILERON, 0x0B, 0xF5)] = v;
		}
		long bind = 0, op = 0, op_tail = 0, op_range = 0;
		for(size_t i = 0; i < frames.size(); i++)
		{
			const Frame &f = frames[i];
			if(f.kind == "receiver") continue;
			sim_reset_all();
			if(f.kind == "tx_operational")
			{
				if(f.pt[9] != 0x00 || f.pt[10] != 0x20 || f.pt[11] != 0x60) { op_tail++; continue; }	// tail variants are not generated
				if(st_of[f.pt[8]] < 0) { op_range++; continue; }										// steering beyond the mapped range
				CHECK(thr_of[f.pt[5]] >= 0);
				// choose identities whose byte sum is the captured operational ID
				rx_tx_addr[1] = 0x11; rx_tx_addr[2] = 0xF0; rx_tx_addr[3] = 0x80;
				for(int k = 0; k < 3; k++) rx_id[k] = f.pt[2 + k] - rx_tx_addr[1 + k];
				kf8xx_flags = 0;
				Channel_data[THROTTLE] = CHANNEL_MIN_100; KF8XX_build_data_packet();						// arms the throttle gate
				Channel_data[THROTTLE] = thr_of[f.pt[5]]; Channel_data[AILERON] = st_of[f.pt[8]];
				KF8XX_build_data_packet();
				CHECK(memcmp(packet, f.coded, 30) == 0);
				op++;
			}
			else
			{
				memcpy(rx_tx_addr + 1, f.pt + 2, 3);
				KF8XX_initialize_txid();
				CHECK(hopping_frequency[1] == hopping_frequency[0] + 3 && hopping_frequency[2] == hopping_frequency[0] + 25 && hopping_frequency[3] == hopping_frequency[0] + 29);
				for(int k = 3; k >= 0; k--) hopping_frequency[k] = f.pt[5] + (hopping_frequency[k] - hopping_frequency[0]);	// captured base channel
				CHECK(memcmp(hopping_frequency, f.pt + 5, 4) == 0);
				memcpy(rx_id, f.pt + 9, 3);
				KF8XX_build_bind_packet(f.kind == "tx_bind_paired");
				CHECK(memcmp(packet, f.coded, 30) == 0);
				bind++;
			}
		}
		CHECK(bind == 4); CHECK(op + op_tail + op_range == 441);
		note("%ld bind and %ld operational frames rebuilt byte exact; not generated by design: %ld with a tail other than 00 20 60, %ld with steering outside 0B..F5", bind, op, op_tail, op_range);
	}

	begin("T06 exhaustive throttle and steering inputs (2048 x 2048 channel values)");
	{
		sim_reset_all();
		rx_tx_addr[1] = 0xFE; rx_tx_addr[2] = 0x80; rx_tx_addr[3] = 0x01; rx_id[0] = 0x03; rx_id[1] = 0x80; rx_id[2] = 0xFF;
		kf8xx_flags = KF8XX_THR_ARMED;
		std::vector<uint8_t> seen(65536, 0);
		long uniq = 0; int prev_t = -1;
		std::set<int> tvals, svals;
		for(int t = 0; t < 2048; t++)
		{
			Channel_data[THROTTLE] = t;
			int prev_s = -1, tb = -1;
			for(int s = 0; s < 2048; s++)
			{
				Channel_data[AILERON] = s;
				KF8XX_build_data_packet();
				if(!fast_decode(packet, a)) { CHECK(false); continue; }
				tb = a[5]; int sb = a[8];
				if(sb < prev_s || sb < 0x0B || sb > 0xF5 || a[6] != 0x80 || a[7] != 0x80 || a[9] != 0x00 || a[10] != 0x20 || a[11] != 0x60
					|| a[0] != 0x20 || a[2] != 0x01 || a[3] != 0x00 || a[4] != 0x00) CHECK(false);
				cur->checks++;
				prev_s = sb;
				if(t == 0) svals.insert(sb);
				if(s <= CHANNEL_MIN_100 && sb != 0x0B) CHECK(false);
				if(s >= CHANNEL_MAX_100 && sb != 0xF5) CHECK(false);
				if(s == CHANNEL_MID && sb != 0x80) CHECK(false);
				if(!seen[(tb << 8) | sb])
				{// every distinct plaintext: checks and the reference codec
					seen[(tb << 8) | sb] = 1; uniq++;
					CHECK(ref_outer_ok(a) && ref_inner_ok(a));
					ref_encode(a, b); CHECK(memcmp(b, packet, 30) == 0);
					CHECK(ref_decode(packet, b) == 0 && memcmp(a, b, 15) == 0);
				}
			}
			CHECK(tb >= prev_t); prev_t = tb; tvals.insert(tb);
			if(t <= CHANNEL_MIN_100) CHECK(tb == 0);
			if(t >= CHANNEL_MAX_100) CHECK(tb == 0xFF);
		}
		CHECK(tvals.size() == 256); CHECK(svals.size() == 0xF5 - 0x0B + 1);
		note("%ld distinct plaintexts, throttle bytes %zu (00..FF), steering bytes %zu (0B..F5), centre 80", uniq, tvals.size(), svals.size());
	}

	begin("T07 identity arithmetic: byte wise sum, every overflow case, no carry between bytes");
	{
		sim_reset_all();
		for(int pos = 0; pos < 3; pos++)
			for(int x = 0; x < 256; x++) for(int y = 0; y < 256; y++)
			{
				rx_tx_addr[1] = 0x12; rx_tx_addr[2] = 0x34; rx_tx_addr[3] = 0x56; rx_id[0] = 0x01; rx_id[1] = 0x02; rx_id[2] = 0x03;
				rx_tx_addr[1 + pos] = x; rx_id[pos] = y;
				uint8_t id[3]; KF8XX_operational_id(id);
				CHECK(id[pos] == ((x + y) & 0xFF));
				for(int o = 0; o < 3; o++) if(o != pos) CHECK(id[o] == (uint8_t)(rx_tx_addr[1 + o] + rx_id[o]));		// neighbours untouched by a carry
			}
		// measured pairings and open predictions from the handoff (test data, not firmware constants)
		static const uint8_t P[4][9] = {
			{ 0x22,0xE4,0x56, 0x63,0xE1,0xE7, 0x85,0xC5,0x3D }, { 0x1A,0xFD,0x28, 0xFD,0xB4,0x51, 0x17,0xB1,0x79 },
			{ 0x43,0x44,0x6B, 0x63,0xE1,0xE7, 0xA6,0x25,0x52 }, { 0x43,0x44,0x6B, 0x78,0x25,0xAB, 0xBB,0x69,0x16 } };
		for(int i = 0; i < 4; i++)
		{
			memcpy(rx_tx_addr + 1, P[i], 3); memcpy(rx_id, P[i] + 3, 3);
			uint8_t id[3]; KF8XX_operational_id(id); CHECK(memcmp(id, P[i] + 6, 3) == 0);
		}
		// the two measured operational IDs were seen on air
		bool s1 = false, s2 = false;
		for(size_t i = 0; i < frames.size(); i++) if(frames[i].kind == "tx_operational") { s1 |= !memcmp(frames[i].pt + 2, P[0] + 6, 3); s2 |= !memcmp(frames[i].pt + 2, P[1] + 6, 3); }
		CHECK(s1 && s2);
		uint8_t z[3] = { 0xFF, 0xFF, 0xFF }; CHECK(!KF8XX_valid_rx_id(z)); z[2] = 0xFE; CHECK(KF8XX_valid_rx_id(z)); memset(z, 0, 3); CHECK(KF8XX_valid_rx_id(z));
		CHECK(ref_crc_ccitt(REF_ADDR, 5, 0xFFFF) == KF8XX_CRC_SEED);
		note("3 x 65536 byte pairs; 2 measured pairings; 2 predictions still unverified on air");
	}

	begin("T08 radio configuration: 250kbps, 5 byte address, no CRC, no auto ack, 30 byte payload");
	{
		sim_reset_all(); sim_start(true); sim_run(sim_now + 200000);
		CHECK(nrf.bad_cmd == 0); CHECK(nrf.dropped_fifo_full == 0 && nrf.aborted == 0 && nrf.flushed_unsent == 0); CHECK(nrf.tx.size() > 30);
		CHECK(nrf.reg[0x11] == 30); CHECK(nrf.reg[0x02] == 0x01); CHECK(nrf.reg[0x1C] == 0x00);
		for(size_t i = 0; i < nrf.tx.size(); i++)
		{
			const SimTx &t = nrf.tx[i];
			CHECK((t.rf_setup & 0x28) == 0x20);				// RF_DR_LOW=1, RF_DR_HIGH=0
			CHECK((t.config & 0x0F) == 0x02);				// PWR_UP, no EN_CRC, PRIM_TX
			CHECK(t.en_aa == 0 && t.aw == 3 && t.len == 30);
			CHECK(memcmp(t.addr, REF_ADDR, 5) == 0);
			CHECK(((t.rf_setup >> 1) & 3) == NRF_BIND_POWER);	// link phase runs at bind power
		}
	}

	begin("T09 bind: learn an aircraft, store it, paired frames, go operational");
	{
		sim_reset_all(); RX_num = 5;
		fleet.push_back(make_aircraft(0x4C, 0x91, 0x0E, 300000, 40));
		sim_start(true);
		sim_run(sim_now + 3000000);
		Aircraft &ac = fleet[0];
		CHECK(ac.linked); CHECK(IS_BIND_DONE); CHECK(phase == KF8XX_DATA || phase == KF8XX_DATA_DUP);
		CHECK(sim_ee_oob == 0 && sim_ee_writes == 3);
		CHECK(sim_ee[KF8XX_EEPROM_OFFSET + 15] == 0x4C && sim_ee[KF8XX_EEPROM_OFFSET + 16] == 0x91 && sim_ee[KF8XX_EEPROM_OFFSET + 17] == 0x0E);
		long unpaired = 0, paired = 0, data = 0, first_data = -1, bad = 0; uint64_t prev_bind = 0, t_first_paired = 0, t_last_bind = 0, t_first_rx_ok = 0;
		for(size_t i = 0; i < nrf.tx.size(); i++)
		{
			const SimTx &t = nrf.tx[i];
			if(ref_decode(t.pl, a) != 0 || !ref_outer_ok(a) || !ref_inner_ok(a)) { bad++; continue; }
			if(t.ch == 50)
			{
				CHECK(first_data < 0);						// no bind frame once operational
				CHECK(a[2] == rx_tx_addr[1] && a[3] == rx_tx_addr[2] && a[4] == rx_tx_addr[3]);
				CHECK(a[5] == 52 && a[6] == 55 && a[7] == 77 && a[8] == 81);
				if(a[9] == 0xED && a[10] == 0xED && a[11] == 0xED) { unpaired++; CHECK(paired == 0); }
				else { CHECK(a[9] == 0x4C && a[10] == 0x91 && a[11] == 0x0E); if(!paired) t_first_paired = t.t; paired++; }
				if(prev_bind) CHECK(t.t - prev_bind == KF8XX_BIND_PERIOD);
				prev_bind = t.t; t_last_bind = t.t;
			}
			else
			{
				if(first_data < 0) first_data = i;
				CHECK(t.ch == 52);
				CHECK(a[2] == (uint8_t)(rx_tx_addr[1] + 0x4C) && a[3] == (uint8_t)(rx_tx_addr[2] + 0x91) && a[4] == (uint8_t)(rx_tx_addr[3] + 0x0E));
				CHECK(a[5] == 0x00 && a[6] == 0x80 && a[7] == 0x80 && a[8] == 0x80 && a[9] == 0x00 && a[10] == 0x20 && a[11] == 0x60);
				data++;
			}
		}
		(void)t_first_rx_ok;
		CHECK(bad == 0); CHECK(unpaired > 0 && paired >= ac.accept_needed && data > 100);
		CHECK(t_first_paired > ac.t_on);					// nothing paired before the aircraft was heard
		CHECK(t_last_bind >= ac.t_linked - AIR - 130);		// bind frames continue until the aircraft has stopped
		CHECK(t_last_bind - ac.t_linked < 400000);
		note("%ld unpaired, %ld paired, %ld operational frames; aircraft frames offered %ld received %ld; module went operational %.0f ms after the aircraft stopped",
			unpaired, paired, data, ac.offered, ac.received, (nrf.tx[first_data].t - ac.t_linked) / 1000.0);
	}

	begin("T10 bind robustness: 300 random aircraft phases, IDs and acceptance delays");
	{
		long ok = 0, premature = 0; double tmax = 0, tsum = 0;
		for(int trial = 0; trial < 300; trial++)
		{
			sim_reset_all(); RX_num = rng() % 64;
			for(int k = 1; k < 4; k++) rx_tx_addr[k] = rng();
			uint8_t i0 = rng(), i1 = rng(), i2 = rng(); if(i0 == i1 && i1 == i2) i2 ^= 0x5A;
			uint64_t t_on = 50000 + rng() % 400000; int need = 1 + rng() % 300;
			fleet.push_back(make_aircraft(i0, i1, i2, t_on, need));
			sim_start(true);
			uint64_t t0 = sim_now;
			sim_run(sim_now + 12000000);
			long fd0 = first_tx_on_channel_not(50);
			if(fd0 > 0 && (!fleet[0].linked || nrf.tx[fd0].t < fleet[0].t_linked)) premature++;
			bool good = fleet[0].linked && IS_BIND_DONE && rx_id[0] == i0 && rx_id[1] == i1 && rx_id[2] == i2 && sim_ee_oob == 0 && sim_ee_writes == 3
				&& sim_ee[KF8XX_EEPROM_OFFSET + RX_num * 3] == i0 && sim_ee[KF8XX_EEPROM_OFFSET + RX_num * 3 + 2] == i2;
			long fd = first_tx_on_channel_not(50);
			good = good && fd > 0 && nrf.tx[fd].ch == 52 && nrf.tx[fd].t >= fleet[0].t_linked;
			if(good)
			{
				ref_decode(nrf.tx[fd].pl, a);
				good = a[2] == (uint8_t)(rx_tx_addr[1] + i0) && a[3] == (uint8_t)(rx_tx_addr[2] + i1) && a[4] == (uint8_t)(rx_tx_addr[3] + i2);
				double dt = (nrf.tx[fd].t - t0 - t_on) / 1000.0; tsum += dt; if(dt > tmax) tmax = dt;
			}
			CHECK(good); ok += good;
		}
		CHECK(premature == 0);
		note("%ld/300 linked, %ld went operational while the aircraft was still sending bind frames; aircraft power up to first operational frame: mean %.0f ms, max %.0f ms (includes the simulated acceptance delay)", ok, premature, tsum / (ok ? ok : 1), tmax);
	}

	begin("T11 link with a stored aircraft ID, without a bind request");
	{
		sim_reset_all(); RX_num = 2;
		sim_ee[KF8XX_EEPROM_OFFSET + 6] = 0xA1; sim_ee[KF8XX_EEPROM_OFFSET + 7] = 0xB2; sim_ee[KF8XX_EEPROM_OFFSET + 8] = 0xC3;
		sim_start(false);
		CHECK(IS_BIND_IN_PROGRESS);							// link phase reported as bind: low power, bind LED
		sim_run(sim_now + 20000000);						// 20s with no aircraft
		CHECK(first_tx_on_channel_not(50) < 0);				// never operational before the aircraft is heard
		for(size_t i = 0; i < nrf.tx.size(); i += 97) { ref_decode(nrf.tx[i].pl, a); CHECK(a[9] == 0xA1 && a[10] == 0xB2 && a[11] == 0xC3); }
		// another aircraft is on: ignored
		fleet.push_back(make_aircraft(0x10, 0x20, 0x30, sim_now + 1000, 1));
		sim_run(sim_now + 5000000);
		CHECK(first_tx_on_channel_not(50) < 0); CHECK(!fleet[0].linked); CHECK(fleet[0].received > 50);
		CHECK(sim_ee_writes == 0);
		// the bound aircraft is switched on
		fleet.push_back(make_aircraft(0xA1, 0xB2, 0xC3, sim_now + 777, 25));
		sim_run(sim_now + 3000000);
		CHECK(fleet[1].linked); CHECK(IS_BIND_DONE); CHECK(sim_ee_writes == 0);
		long fd = first_tx_on_channel_not(50); CHECK(fd > 0);
		if(fd > 0) { ref_decode(nrf.tx[fd].pl, a); CHECK(a[2] == (uint8_t)(rx_tx_addr[1] + 0xA1)); CHECK(nrf.tx[fd].t >= fleet[1].t_linked); CHECK(((nrf.tx[fd].rf_setup >> 1) & 3) == NRF_HIGH_POWER); }
	}

	begin("T12 no stored ID and no bind request: unpaired frames only, nothing learnt, never operational");
	{
		sim_reset_all();
		fleet.push_back(make_aircraft(0x77, 0x66, 0x55, 10000, 1));
		sim_start(false);
		sim_run(sim_now + 10000000);
		CHECK(first_tx_on_channel_not(50) < 0); CHECK(sim_ee_writes == 0); CHECK(fleet[0].received > 100); CHECK(!fleet[0].linked);
		for(size_t i = 0; i < nrf.tx.size(); i += 53) { ref_decode(nrf.tx[i].pl, a); CHECK(a[9] == 0xED && a[10] == 0xED && a[11] == 0xED); }
	}

	begin("T13 bind rejects corrupted frames, noise and alternating aircraft");
	{
		// every aircraft frame has one wrong bit: decoder must reject all of them
		sim_reset_all();
		fleet.push_back(make_aircraft(0x21, 0x43, 0x65, 10000, 1)); fleet[0].corrupt = true;
		sim_start(true); sim_run(sim_now + 6000000);
		CHECK(fleet[0].received > 100); CHECK(sim_ee_writes == 0); CHECK(first_tx_on_channel_not(50) < 0);
		// random payloads straight into the parser
		long acc = 0; for(int i = 0; i < 2000000; i++) { for(int k = 0; k < 30; k++) a[k] = rng(); uint8_t id[3]; acc += KF8XX_parse_rx_packet(a, id); }
		CHECK(acc == 0);
		// every single and double bit error of a valid aircraft frame is rejected
		Aircraft x = make_aircraft(0x9E, 0x01, 0xD7, 0, 1); long rej = 0, tot = 0;
		for(int i = 0; i < 240; i++) for(int j = i; j < 240; j++)
		{
			memcpy(a, x.coded, 30); a[i / 8] ^= 1 << (i % 8); if(j != i) a[j / 8] ^= 1 << (j % 8);
			uint8_t id[3]; tot++; rej += !KF8XX_parse_rx_packet(a, id);
		}
		CHECK(rej == tot);
		// transmitter frames and frames with a broken additive check or non zero filler are not aircraft frames
		ref_rx_frame(x.id, a); a[6] ^= 1; { uint16_t c = ref_crc_ccitt(a, 13, 0x130F); a[13] = c >> 8; a[14] = c; } ref_encode(a, b); { uint8_t id[3]; CHECK(!KF8XX_parse_rx_packet(b, id)); }
		ref_rx_frame(x.id, a); a[9] = 1; { uint16_t c = ref_crc_ccitt(a, 13, 0x130F); a[13] = c >> 8; a[14] = c; } ref_encode(a, b); { uint8_t id[3]; CHECK(!KF8XX_parse_rx_packet(b, id)); }
		// without a bind request nothing is learnt, with one the first bit exact frame is taken, later ones do not replace it
		sim_reset_all(); kf8xx_flags = 0;
		uint8_t A[3] = { 1, 2, 3 }, B[3] = { 4, 5, 6 };
		KF8XX_rx_frame(A);
		CHECK(!(kf8xx_flags & KF8XX_RX_KNOWN) && sim_ee_writes == 0);
		kf8xx_flags = KF8XX_LEARN; KF8XX_rx_frame(B); KF8XX_rx_frame(A);
		CHECK((kf8xx_flags & KF8XX_RX_KNOWN) && rx_id[0] == 4 && sim_ee_writes == 3);
		note("%ld single and double bit errors rejected, 2000000 random payloads rejected", tot);
	}

	begin("T14 EEPROM slots: one per RX number, inside the reserved area, no overlap with the previous area");
	{
		CHECK(KF8XX_EEPROM_OFFSET >= TFHSS_EEPROM_OFFSET + 64 * 4);
		std::set<int> used;
		for(int rn = 0; rn < 64; rn++)
		{
			sim_reset_all(); RX_num = rn; kf8xx_flags = KF8XX_LEARN;
			uint8_t id[3] = { (uint8_t)(rn + 1), 0x55, 0xAA };
			KF8XX_rx_frame(id);
			int n = 0; for(int i = 0; i < SIM_EE_SIZE; i++) if(sim_ee[i] != 0xFF || (i >= KF8XX_EEPROM_OFFSET + rn * 3 && i < KF8XX_EEPROM_OFFSET + rn * 3 + 3)) { n++; CHECK(i >= KF8XX_EEPROM_OFFSET && i < KF8XX_EEPROM_OFFSET + 192); CHECK(i / 1 >= 1783 && i < 1975); used.insert(i); }
			CHECK(n == 3 && sim_ee_oob == 0);
		}
		CHECK(used.size() == 192);
	}

	begin("T15 scheduler and timing: periods, duplicate spacing, no drift, option selects the schedule");
	{
		static const uint8_t table[4] = { 52, 55, 77, 81 };
		for(int opt = -3; opt <= 8; opt++)
		{
			sim_reset_all(); option = (uint8_t)opt;
			sim_ee[KF8XX_EEPROM_OFFSET] = 0x31; sim_ee[KF8XX_EEPROM_OFFSET + 1] = 0x32; sim_ee[KF8XX_EEPROM_OFFSET + 2] = 0x33;
			fleet.push_back(make_aircraft(0x31, 0x32, 0x33, 20000, 10));
			sim_start(false); sim_run(sim_now + 1500000);
			CHECK(memcmp(hopping_frequency, table, 4) == 0);		// advertised table untouched by the schedule
			long fd = first_tx_on_channel_not(50); CHECK(fd > 0); if(fd <= 0) continue;
			size_t n0 = nrf.tx.size();
			sim_run(sim_now + 5003ULL * 4000);					// 4000 periods
			CHECK(nrf.tx.size() - n0 >= 2 * 3999 && nrf.tx.size() - n0 <= 2 * 4001);
			long slots = 0; uint64_t tfirst = nrf.tx[fd].t;
			for(size_t i = fd; i + 1 < nrf.tx.size(); i += 2)
			{
				const SimTx &x = nrf.tx[i], &y = nrf.tx[i + 1];
				uint8_t want = opt == 4 ? table[slots % 4] : (opt >= 1 && opt <= 3) ? table[opt] : 52;
				CHECK(x.ch == want && y.ch == want);
				CHECK(y.t - x.t == KF8XX_DUP_SPACING);
				// On air, as far as the model goes (SPI time is not modelled). The first pair follows the power up of the
				// transmitter: its first copy starts late, the second is still waiting when it ends and follows 130us after it.
				if(slots) CHECK(y.t_air - x.t_air == KF8XX_DUP_SPACING); else CHECK(y.t_air - x.t_air >= 1152 + 130 && y.t_air - x.t_air <= KF8XX_DUP_SPACING);
				CHECK(memcmp(x.pl, y.pl, 30) == 0);			// second copy is the same frame
				CHECK(x.t - tfirst == (uint64_t)slots * KF8XX_PACKET_PERIOD);	// no drift
				slots++;
			}
			for(size_t i = 0; i < cblog.size(); i++) CHECK(cblog[i].ret >= 1000 && cblog[i].ret <= 6000);
			CHECK(sim_sync_calls > 0);
		}
		note("options -3..8, 4000 periods each: period %d us, copies %d us apart, bind period %d us", KF8XX_PACKET_PERIOD, KF8XX_DUP_SPACING, KF8XX_BIND_PERIOD);
	}

	begin("T16 initialisation, restart and safe defaults");
	{
		// throttle gate: stick high at link up gives throttle 0 until it has been low once
		sim_reset_all();
		sim_ee[KF8XX_EEPROM_OFFSET] = 0x31; sim_ee[KF8XX_EEPROM_OFFSET + 1] = 0x32; sim_ee[KF8XX_EEPROM_OFFSET + 2] = 0x33;
		fleet.push_back(make_aircraft(0x31, 0x32, 0x33, 20000, 10));
		Channel_data[THROTTLE] = CHANNEL_MAX_100; Channel_data[AILERON] = CHANNEL_MAX_100;
		sim_start(false); sim_run(sim_now + 1500000);
		long fd = first_tx_on_channel_not(50); CHECK(fd > 0);
		for(size_t i = fd > 0 ? fd : 0; i < nrf.tx.size(); i++) { ref_decode(nrf.tx[i].pl, a); CHECK(a[5] == 0x00); CHECK(a[8] == 0xF5); }
		size_t n = nrf.tx.size();
		Channel_data[THROTTLE] = CHANNEL_MIN_100; sim_run(sim_now + 50000);
		Channel_data[THROTTLE] = CHANNEL_MAX_100; sim_run(sim_now + 50000);
		ref_decode(nrf.tx.back().pl, a); CHECK(a[5] == 0xFF); CHECK(nrf.tx.size() > n);
		// restart: back to the link phase, gate closed again, schedule rebuilt, nothing operational
		Channel_data[THROTTLE] = CHANNEL_MAX_100;
		n = nrf.tx.size(); fleet.clear(); sim_start(false);
		CHECK(phase == KF8XX_BIND_TX && IS_BIND_IN_PROGRESS && (kf8xx_flags & (KF8XX_RX_HEARD | KF8XX_THR_ARMED)) == 0 && bind_counter == 0);
		sim_run(sim_now + 3000000);
		for(size_t i = n; i < nrf.tx.size(); i++) CHECK(nrf.tx[i].ch == 50);
		// restart with a bind request forgets the loaded ID until an aircraft answers
		sim_start(true); CHECK((kf8xx_flags & KF8XX_RX_KNOWN) == 0 && (kf8xx_flags & KF8XX_LEARN));
		// neutral inputs
		sim_reset_all(); kf8xx_flags = 0; KF8XX_controls(a);
		CHECK(a[5] == 0x00 && a[6] == 0x80 && a[7] == 0x80 && a[8] == 0x80 && a[9] == 0x00 && a[10] == 0x20 && a[11] == 0x60);
		note("the protocol has no failsafe frame (none observed): none is sent, failsafe support is off in the protocol table");
	}

	// ---- summary
	long tc = 0, tf = 0;
	printf("\n");
	for(size_t i = 0; i < results.size(); i++)
	{
		printf("%s %s  (%ld checks)%s%s\n", results[i].fails ? "FAIL" : "ok  ", results[i].name.c_str(), results[i].checks, results[i].note.empty() ? "" : "\n       ", results[i].note.c_str());
		tc += results[i].checks; tf += results[i].fails;
	}
	printf("\n%zu tests, %ld checks, %ld failed\n", results.size(), tc, tf);
	if(argc > 2)
	{
		FILE *f = fopen(argv[2], "w");
		if(f)
		{
			fprintf(f, "{\n \"kind\": \"host simulation, no hardware\",\n \"tests\": [\n");
			for(size_t i = 0; i < results.size(); i++)
				fprintf(f, "  {\"name\": \"%s\", \"checks\": %ld, \"failed\": %ld, \"note\": \"%s\"}%s\n", results[i].name.c_str(), results[i].checks, results[i].fails, results[i].note.c_str(), i + 1 < results.size() ? "," : "");
			fprintf(f, " ],\n \"checks\": %ld,\n \"failed\": %ld\n}\n", tc, tf);
			fclose(f);
		}
	}
	return tf ? 1 : 0;
}
