// Independent re-decode of raw receive-only captures with the reference codec (no firmware code, no handoff code).
// stdin: lines "<segment> <sync hex or -> <data hex> <timestamp us>" produced by corpus_extract.py
// stdout: per distinct plaintext "P <plaintext> <count> <zero error count> <one zero-error coded block or ->"
//         "D <kind> <id> <segment> <bits> <count>" start to start distance in bits of two copies found in one capture
//         "T <kind> <id> <segment> <frames> <intervals of 3..8ms> <their median in us>" frame spacing per capture segment
//         "S ..." totals
#include <stdio.h>
#include <map>
#include <string>
#include <algorithm>
#include "ref_codec.h"

struct Acc { long n, z; std::string blk; };

int main()
{
	std::map<std::string, Acc> seen;
	std::map<std::string, long> dup;
	char seg[128], sync[64];	// segment names are short file names
	static char data[4096];
	long lines = 0, valid = 0, room[3] = { 0, 0, 0 }, found[3] = { 0, 0, 0 };
	unsigned long long ts;
	std::map<std::string, std::vector<unsigned long long> > times;
	while(scanf("%127s %63s %4095s %llu", seg, sync, data, &ts) == 4)
	{
		lines++;
		std::vector<uint8_t> raw;
		std::string h = (sync[0] == '-' ? std::string() : std::string(sync)) + data;
		for(size_t i = 0; i + 1 < h.size(); i += 2) { unsigned v; if(sscanf(h.c_str() + i, "%2x", &v) != 1) break; raw.push_back(v); }
		Bits b = ref_bits(raw.data(), raw.size());
		for(size_t p = 0; p + 24 + 240 <= b.size(); p++)
		{// E7 E7 E7 at any bit offset, then 240 coded bits
			static const uint8_t anchor[24] = { 1,1,1,0,0,1,1,1, 1,1,1,0,0,1,1,1, 1,1,1,0,0,1,1,1 };
			if(memcmp(&b[p], anchor, 24)) continue;
			uint8_t blk[30], pt[15];
			ref_bytes(Bits(b.begin() + p + 24, b.begin() + p + 264), blk);
			int e = ref_decode(blk, pt);
			if(!ref_outer_ok(pt)) continue;
			valid++;
			char hx[64]; for(int i = 0; i < 15; i++) sprintf(hx + 2 * i, "%02X", pt[i]);
			Acc &a = seen[hx];
			a.n++;
			if(e == 0) { a.z++; if(a.blk.empty()) { char bx[64]; for(int i = 0; i < 30; i++) sprintf(bx + 2 * i, "%02X", blk[i]); a.blk = bx; } }
			// second copy: AA E6 E7 E7 after the block. Frame start = preamble, 48 bits before the block.
			{
				static const uint8_t pre[32] = { 1,0,1,0,1,0,1,0, 1,1,1,0,0,1,1,0, 1,1,1,0,0,1,1,1, 1,1,1,0,0,1,1,1 };
				bool rxf = pt[1] == 0xCA && pt[2] == 0xDE;
				bool bind = !rxf && pt[5] <= 83 && pt[6] <= 83 && pt[7] <= 83 && pt[8] <= 83 && pt[6] != 0x80;
				int kind = rxf ? 2 : bind ? 1 : 0;
				{
					char k[200]; snprintf(k, sizeof(k), "%s %02X%02X%02X %s", kind == 0 ? "operational" : kind == 1 ? "bind" : "receiver", pt[kind == 2 ? 3 : 2], pt[kind == 2 ? 4 : 3], pt[kind == 2 ? 5 : 4], seg);
					times[k].push_back(ts);
				}
				size_t blk0 = p + 24;
				if(blk0 + 240 + 41 + 32 <= b.size())	// room for a second address 41 bits after the block
				{
					room[kind]++;
					for(size_t q = blk0 + 240; q + 32 <= b.size(); q++)
						if(!memcmp(&b[q], pre, 32))
						{
							char k[200]; snprintf(k, sizeof(k), "%s %02X%02X%02X %s %d", kind == 0 ? "operational" : kind == 1 ? "bind" : "receiver", pt[kind == 2 ? 3 : 2], pt[kind == 2 ? 4 : 3], pt[kind == 2 ? 5 : 4], seg, (int)(q - (blk0 - 48)));
							dup[k]++; found[kind]++; break;
						}
				}
			}
			break;
		}
	}
	for(std::map<std::string, Acc>::iterator it = seen.begin(); it != seen.end(); ++it)
		printf("P %s %ld %ld %s\n", it->first.c_str(), it->second.n, it->second.z, it->second.blk.empty() ? "-" : it->second.blk.c_str());
	for(std::map<std::string, long>::iterator it = dup.begin(); it != dup.end(); ++it) printf("D %s %ld\n", it->first.c_str(), it->second);
	for(std::map<std::string, std::vector<unsigned long long> >::iterator it = times.begin(); it != times.end(); ++it)
	{
		std::vector<unsigned long long> &t = it->second, iv;
		for(size_t i = 1; i < t.size(); i++) if(t[i] > t[i - 1] && t[i] - t[i - 1] >= 3000 && t[i] - t[i - 1] <= 8000) iv.push_back(t[i] - t[i - 1]);
		if(iv.size() < 50) continue;
		std::sort(iv.begin(), iv.end());
		printf("T %s %zu %zu %llu\n", it->first.c_str(), t.size(), iv.size(), iv[iv.size() / 2]);
	}
	printf("S lines=%ld valid=%ld distinct=%zu\n", lines, valid, seen.size());
	printf("S captures long enough to hold a second copy / second copy found: operational %ld/%ld bind %ld/%ld receiver %ld/%ld\n", room[0], found[0], room[1], found[1], room[2], found[2]);
	return 0;
}
