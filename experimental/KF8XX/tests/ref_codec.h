// Reference codec for KF8XX, host only.
#ifndef KF8XX_REF_CODEC_H
#define KF8XX_REF_CODEC_H
#include <stdint.h>
#include <string.h>
#include <vector>

// ---------------------------------------------------------------------------------------------------------------
// Reference codec written from PROTOCOL_SPECIFICATION.md, bit by bit, sharing no code with the firmware
// ---------------------------------------------------------------------------------------------------------------
typedef std::vector<uint8_t> Bits;
static Bits ref_bits(const uint8_t *d, int n) { Bits b; for(int i = 0; i < n; i++) for(int k = 7; k >= 0; k--) b.push_back((d[i] >> k) & 1); return b; }
static void ref_bytes(const Bits &b, uint8_t *out) { for(size_t i = 0; i + 7 < b.size(); i += 8) { uint8_t v = 0; for(int k = 0; k < 8; k++) v = (v << 1) | b[i + k]; out[i / 8] = v; } }
static Bits ref_conv(const Bits &in) { Bits o; int s1 = 0, s2 = 0; for(size_t i = 0; i < in.size(); i++) { int u = in[i]; o.push_back(u ^ s1 ^ s2); o.push_back(u ^ s2); s2 = s1; s1 = u; } return o; }
static Bits ref_interleave(const Bits &in) { Bits o(in.size()); for(size_t g = 0; g < in.size(); g += 16) for(int c = 0; c < 4; c++) for(int r = 0; r < 4; r++) o[g + 4 * c + r] = in[g + 4 * r + c]; return o; }
static Bits ref_deinterleave(const Bits &in) { Bits o(in.size()); for(size_t g = 0; g < in.size(); g += 16) for(int c = 0; c < 4; c++) for(int r = 0; r < 4; r++) o[g + 4 * r + c] = in[g + 4 * c + r]; return o; }
static void ref_pn9(uint8_t *out, int n)
{// x^9+x^5+1, seed 0x1FF, low 8 bits of the register taken every 8 shifts, then bit reversed
	uint16_t l = 0x1FF;
	for(int i = 0; i < n; i++)
	{
		uint8_t b = l & 0xFF, r = 0;
		for(int k = 0; k < 8; k++) if(b & (1 << k)) r |= 0x80 >> k;
		out[i] = r;
		for(int k = 0; k < 8; k++) { uint16_t fb = (l ^ (l >> 5)) & 1; l = (l >> 1) | (fb << 8); }
	}
}
static void ref_encode(const uint8_t *pt, uint8_t *out)
{
	uint8_t w[30];
	ref_bytes(ref_interleave(ref_conv(ref_bits(pt, 15))), out);
	ref_pn9(w, 30);
	for(int i = 0; i < 30; i++) out[i] ^= w[i];
}
// Hard decision Viterbi, 4 states, start state 0. Returns the number of corrected channel bits.
static int ref_viterbi(const Bits &rx, Bits &out)
{
	const int INF = 1 << 28;
	int n = rx.size() / 2;
	std::vector<int> cost(4, INF); cost[0] = 0;
	std::vector<std::vector<uint8_t> > from(n, std::vector<uint8_t>(4, 0));
	for(int k = 0; k < n; k++)
	{
		std::vector<int> nc(4, INF);
		for(int st = 0; st < 4; st++)
		{
			if(cost[st] >= INF) continue;
			int s1 = st >> 1, s2 = st & 1;
			for(int u = 0; u < 2; u++)
			{
				int c = cost[st] + ((u ^ s1 ^ s2) != rx[2 * k]) + ((u ^ s2) != rx[2 * k + 1]);
				int ns = (u << 1) | s1;
				if(c < nc[ns]) { nc[ns] = c; from[k][ns] = st; }
			}
		}
		cost = nc;
	}
	int best = 0;
	for(int s = 1; s < 4; s++) if(cost[s] < cost[best]) best = s;
	out.assign(n, 0);
	int st = best;
	for(int k = n - 1; k >= 0; k--) { out[k] = st >> 1; st = from[k][st]; }
	return cost[best];
}
static int ref_decode(const uint8_t *coded, uint8_t *pt)
{
	uint8_t w[30], d[30];
	ref_pn9(w, 30);
	for(int i = 0; i < 30; i++) d[i] = coded[i] ^ w[i];
	Bits o;
	int e = ref_viterbi(ref_deinterleave(ref_bits(d, 30)), o);
	ref_bytes(o, pt);
	return e;
}
static uint16_t ref_crc_ccitt(const uint8_t *d, int n, uint16_t c) { for(int i = 0; i < n; i++) { c ^= d[i] << 8; for(int k = 0; k < 8; k++) c = (c & 0x8000) ? (c << 1) ^ 0x1021 : c << 1; } return c; }
static uint16_t ref_crc_modbus(const uint8_t *d, int n) { uint16_t c = 0xFFFF; for(int i = 0; i < n; i++) { c ^= d[i]; for(int k = 0; k < 8; k++) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1; } return c; }
static const uint8_t REF_ADDR[5] = { 0xE6, 0xE7, 0xE7, 0xE7, 0xE7 };
static bool ref_outer_ok(const uint8_t *pt) { uint16_t c = ref_crc_ccitt(pt, 13, ref_crc_ccitt(REF_ADDR, 5, 0xFFFF)); return pt[13] == (c >> 8) && pt[14] == (c & 0xFF); }
static bool ref_inner_ok(const uint8_t *pt) { uint16_t c = ref_crc_modbus(pt + 5, 7); return pt[1] == (c >> 8) && pt[12] == (c & 0xFF); }
static void ref_tx_frame(uint8_t *pt)
{// pt[2..11] filled by the caller
	pt[0] = 0x20;
	uint16_t c = ref_crc_modbus(pt + 5, 7); pt[1] = c >> 8; pt[12] = c & 0xFF;
	c = ref_crc_ccitt(pt, 13, ref_crc_ccitt(REF_ADDR, 5, 0xFFFF)); pt[13] = c >> 8; pt[14] = c & 0xFF;
}
static void ref_rx_frame(const uint8_t *id, uint8_t *pt)
{
	memset(pt, 0, 15);
	pt[0] = 0x20; pt[1] = 0xCA; pt[2] = 0xDE; memcpy(pt + 3, id, 3);
	pt[6] = pt[1] + pt[2] + pt[3] + pt[4] + pt[5];
	uint16_t c = ref_crc_ccitt(pt, 13, ref_crc_ccitt(REF_ADDR, 5, 0xFFFF)); pt[13] = c >> 8; pt[14] = c & 0xFF;
}

#endif
