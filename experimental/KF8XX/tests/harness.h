// Host harness for KF8XX: compiles the unmodified firmware sources (KF8XX_nrf24l01.ino, NRF24l01_SPI.ino,
// Convert.ino, Multiprotocol.h, TX_Def.h, iface_nrf24l01.h) against an SPI level model of an NRF24L01+.
// Nothing here talks to hardware.
#ifndef KF8XX_HARNESS_H
#define KF8XX_HARNESS_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>

// ---- Arduino / board shims
#define PROGMEM
#define pgm_read_byte_near(p) (*(const uint8_t *)(p))
#define _BV(b) (1 << (b))
typedef uint16_t uint16;
#define EE_ADDR uint16
#define STM32_BOARD
#define DISABLE_FLASH_SIZE_CHECK

// ---- virtual time
static uint64_t sim_now = 0;		// us
static uint32_t sim_delay_total = 0;
static void delayMicroseconds(uint32_t us) { sim_delay_total += us; }

// ---- EEPROM model
#define SIM_EE_SIZE 2048
static uint8_t sim_ee[SIM_EE_SIZE];
static uint32_t sim_ee_writes = 0;
static int sim_ee_oob = 0;
static void eeprom_write_byte(EE_ADDR a, uint8_t v) { if(a >= SIM_EE_SIZE) { sim_ee_oob++; return; } sim_ee[a] = v; sim_ee_writes++; }
static uint8_t eeprom_read_byte(EE_ADDR a) { if(a >= SIM_EE_SIZE) { sim_ee_oob++; return 0xFF; } return sim_ee[a]; }

// ---- NRF24L01+ model at the SPI level
// States and transitions follow the nRF24L01+ state diagram. Three things matter here and were missing from the
// first version of this model:
//  - CE. On the STM32 modules CE is tied high and NRF_CE_on/NRF_CE_off are empty macros (Pins.h). The default
//    model does the same. -DSIM_CE_CONTROLLED restores the old, wrong, model in which the firmware drives CE.
//  - Leaving RX. The diagram has no path from RX mode to TX with CE high: RX is left through CE low or power
//    down. With CE high a write that only clears PRIM_RX is modelled as leaving the chip in RX
//    (SIM_RX_TO_TX_DIRECT=1 models a chip that does switch, for comparison). TX to RX with CE high is modelled
//    as working, as BAYANG relies on it.
//  - The TX FIFO holds 3 payloads. A payload written while the chip cannot transmit waits there. When the
//    chip can transmit, waiting payloads go out back to back with 130us of settling between them.
// Start-up after power down takes sim_tpd2stby microseconds (unknown on real modules, tests sweep it).
#ifndef SIM_RX_TO_TX_DIRECT
	#define SIM_RX_TO_TX_DIRECT 0
#endif
struct SimTx {
	uint64_t t;			// time of the payload write
	uint64_t t_air;		// start of the frame on air
	uint8_t ch, rf_setup, config, en_aa, aw;
	uint8_t addr[5];	// on air order
	uint8_t len;
	uint8_t pl[32];
};
enum { SIM_PD = 0, SIM_STBY, SIM_TX, SIM_RX };	// SIM_STBY is standby-I (CE low), SIM_TX covers standby-II and TX
struct SimNrf {
	uint8_t reg[0x20];
	uint8_t tx_addr[5], rx_addr0[5];
	bool ce, csn_low;
	std::vector<uint8_t> spi;
	size_t spi_read_pos;
	uint8_t rx_fifo[32];
	bool rx_has;
	uint8_t state;
	uint64_t ready;		// time the current state becomes effective (start-up and settling done)
	uint64_t rx_since;	// time reception is possible from
	std::vector<SimTx> tx;			// frames that went on air completely
	std::vector<SimTx> fifo;		// payloads waiting in the TX FIFO
	bool airing; uint64_t air_end;	// front of the FIFO is on air until air_end
	uint64_t last_air_end;
	uint32_t bad_cmd, dropped_fifo_full, aborted, flushed_unsent, max_fifo;
};
static SimNrf nrf;
static uint32_t sim_tpd2stby = 150;
static uint32_t sim_busy = 0;			// time spent inside the current callback (busy waits)
static uint64_t sim_time() { return sim_now + sim_busy; }
static uint32_t micros() { sim_busy += 8; return (uint32_t)sim_time(); }

static bool sim_in_rx() { return nrf.state == SIM_RX; }

static void sim_nrf_reset()
{
	memset(&nrf.reg, 0, sizeof(nrf.reg));
	nrf.reg[0x00] = 0x08; nrf.reg[0x01] = 0x3F; nrf.reg[0x02] = 0x03; nrf.reg[0x03] = 0x03; nrf.reg[0x04] = 0x03;
	nrf.reg[0x05] = 0x02; nrf.reg[0x06] = 0x0E; nrf.reg[0x07] = 0x0E;
	memset(nrf.tx_addr, 0xE7, 5); memset(nrf.rx_addr0, 0xE7, 5);
	#ifdef SIM_CE_CONTROLLED
		nrf.ce = false;
	#else
		nrf.ce = true;
	#endif
	nrf.csn_low = false; nrf.spi.clear(); nrf.rx_has = false; nrf.rx_since = 0;
	nrf.state = SIM_PD; nrf.ready = 0; nrf.airing = false; nrf.air_end = 0; nrf.last_air_end = 0;
	nrf.tx.clear(); nrf.fifo.clear();
	nrf.bad_cmd = nrf.dropped_fifo_full = nrf.aborted = nrf.flushed_unsent = nrf.max_fifo = 0;
	sim_busy = 0;
}

static uint32_t sim_airtime(uint8_t len)
{// preamble + 5 address bytes + payload, no CRC
	uint32_t bits = (uint32_t)(1 + 5 + len) * 8;
	return (nrf.reg[0x06] & 0x20) ? bits * 4 : (nrf.reg[0x06] & 0x08) ? bits / 2 : bits;	// 250k, 2M, 1M
}

// Bring the transmitter up to time 'now': finish the frame on air, start the next waiting payload
static void sim_advance(uint64_t now)
{
	for(;;)
	{
		if(nrf.airing)
		{
			if(nrf.air_end > now) return;
			nrf.tx.push_back(nrf.fifo.front()); nrf.fifo.erase(nrf.fifo.begin());
			nrf.airing = false; nrf.last_air_end = nrf.air_end;
			nrf.reg[0x07] |= 0x20;							// TX_DS
		}
		if(nrf.state != SIM_TX || !nrf.ce || nrf.fifo.empty()) return;
		uint64_t start = nrf.fifo.front().t;
		if(start < nrf.ready) start = nrf.ready;
		if(start < nrf.last_air_end) start = nrf.last_air_end;
		start += 130;										// TX settling
		if(start > now) return;
		SimTx &f = nrf.fifo.front();
		f.t_air = start; f.ch = nrf.reg[0x05]; f.rf_setup = nrf.reg[0x06]; f.config = nrf.reg[0x00]; f.en_aa = nrf.reg[0x01]; f.aw = nrf.reg[0x03];
		for(int i = 0; i < 5; i++) f.addr[i] = nrf.tx_addr[4 - i];
		nrf.airing = true; nrf.air_end = start + sim_airtime(f.len);
	}
}

// State after a CONFIG or CE change
static void sim_update_state(uint8_t old_config)
{
	uint64_t now = sim_time();
	uint8_t c = nrf.reg[0x00];
	uint8_t want = !(c & 0x02) ? SIM_PD : !nrf.ce ? SIM_STBY : (c & 0x01) ? SIM_RX : SIM_TX;
	if(want == nrf.state) return;
	if(nrf.state == SIM_RX && want == SIM_TX && !SIM_RX_TO_TX_DIRECT) return;	// no such transition with CE high
	if(nrf.airing && want != SIM_STBY) { nrf.aborted++; nrf.fifo.erase(nrf.fifo.begin()); nrf.airing = false; }	// frame cut short
	uint64_t ready = now;
	if(nrf.state == SIM_PD || !(old_config & 0x02)) ready += sim_tpd2stby;
	nrf.state = want; nrf.ready = ready;
	if(want == SIM_RX) nrf.rx_since = ready + 130;		// RX settling
}

static void sim_csn(bool low)
{
	if(low) { nrf.csn_low = true; nrf.spi.clear(); nrf.spi_read_pos = 0; return; }
	if(!nrf.csn_low) return;
	nrf.csn_low = false;
	if(nrf.spi.empty()) return;
	sim_advance(sim_time());
	uint8_t cmd = nrf.spi[0];
	size_t n = nrf.spi.size() - 1;
	const uint8_t *d = nrf.spi.data() + 1;
	if((cmd & 0xE0) == 0x20)
	{// W_REGISTER
		uint8_t r = cmd & 0x1F;
		if(r == 0x10 && n >= 1) memcpy(nrf.tx_addr, d, n > 5 ? 5 : n);
		else if(r == 0x0A && n >= 1) memcpy(nrf.rx_addr0, d, n > 5 ? 5 : n);
		else if(r == 0x07 && n >= 1) nrf.reg[0x07] &= ~(d[0] & 0x70);	// write 1 to clear
		else if(n >= 1)
		{
			uint8_t old = nrf.reg[r];
			nrf.reg[r] = d[0];
			if(r == 0x00) sim_update_state(old);
		}
	}
	else if((cmd & 0xE0) == 0x00) {}						// R_REGISTER
	else if(cmd == 0xA0 || cmd == 0xB0)
	{// W_TX_PAYLOAD
		if(nrf.fifo.size() >= 3) nrf.dropped_fifo_full++;
		else
		{
			SimTx t;
			memset(&t, 0, sizeof(t));
			t.t = sim_time();
			t.len = n > 32 ? 32 : n;
			memcpy(t.pl, d, t.len);
			nrf.fifo.push_back(t);
			if(nrf.fifo.size() > nrf.max_fifo) nrf.max_fifo = nrf.fifo.size();
		}
	}
	else if(cmd == 0x61) { nrf.rx_has = false; nrf.reg[0x07] &= ~0x40; }	// R_RX_PAYLOAD
	else if(cmd == 0xE1)
	{// FLUSH_TX
		if(nrf.airing) { nrf.aborted++; nrf.airing = false; }
		else nrf.flushed_unsent += nrf.fifo.size();
		nrf.fifo.clear();
	}
	else if(cmd == 0xE2) { nrf.rx_has = false; }			// FLUSH_RX
	else if(cmd == 0xFF) {}									// NOP
	else nrf.bad_cmd++;
	sim_advance(sim_time());
}

static void sim_ce(bool on)
{
	#ifdef SIM_CE_CONTROLLED
		sim_advance(sim_time());
		nrf.ce = on;
		sim_update_state(nrf.reg[0x00]);
		sim_advance(sim_time());
	#else
		(void)on;											// tied high on the module
	#endif
}

static void SPI_Write(uint8_t v) { if(nrf.csn_low) nrf.spi.push_back(v); }
static uint8_t SPI_Read(void)
{
	if(!nrf.csn_low || nrf.spi.empty()) return 0;
	uint8_t cmd = nrf.spi[0];
	uint8_t v = 0;
	if((cmd & 0xE0) == 0x00)
	{
		uint8_t r = cmd & 0x1F;
		sim_advance(sim_time());
		v = nrf.reg[r];
		if(r == 0x07) v = (nrf.reg[0x07] & 0x70) | (nrf.rx_has ? 0x00 : 0x0E);
	}
	else if(cmd == 0x61)
	{
		v = nrf.spi_read_pos < 32 ? nrf.rx_fifo[nrf.spi_read_pos] : 0;
		nrf.spi_read_pos++;
	}
	nrf.spi.push_back(0);
	return v;
}

// A frame is on air from t0 for 36 bytes at 250kbps (1152us). It is received when the receiver was ready before it
// on the right channel with the right address and stays in reception until the end (checked by the caller).
static bool sim_rx_offer(uint64_t t0, uint8_t ch, const uint8_t *addr_on_air, const uint8_t *payload, uint8_t len)
{
	if(!sim_in_rx() || nrf.rx_has) return false;
	if(nrf.reg[0x05] != ch || nrf.reg[0x11] != len || nrf.rx_since > t0) return false;
	for(int i = 0; i < 5; i++) if(nrf.rx_addr0[4 - i] != addr_on_air[i]) return false;
	memcpy(nrf.rx_fifo, payload, len);
	nrf.rx_has = true;
	nrf.reg[0x07] |= 0x40;									// RX_DR
	return true;
}

#define NRF_CSN_off sim_csn(true)
#define NRF_CSN_on  sim_csn(false)
#define NRF_CE_on   sim_ce(true)
#define NRF_CE_off  sim_ce(false)

// ---- firmware headers and globals (declarations copied from Multiprotocol.ino)
// _Config.h is not included: it instantiates board tables. The few options the sources need are set here.
#ifndef KF8XX_TEST_ORDER
	#define AETR
#endif
#define NRF24L01_INSTALLED
#define NRF24L01_ENABLE_LOW_POWER
#define MULTI_SYNC
#define KF8XX_NRF24L01_INO
#ifndef KF8XX_RF_FIX
	#define KF8XX_RF_FIX 3		// the tests run the corrected transport unless told otherwise
#endif
#define NUM_CHN 16
#include "Multiprotocol.h"
#include "TX_Def.h"
#include "iface_nrf24l01.h"

uint32_t MProtocol_id;
uint8_t  packet[50];
uint16_t Channel_data[NUM_CHN];
uint8_t  rx_tx_addr[5];
uint8_t  rx_id[5];
uint8_t  phase;
uint16_t bind_counter;
uint8_t  packet_count;
uint8_t  hopping_frequency[50];
uint8_t  hopping_frequency_no = 0;
uint16_t crc;
uint16_t crc16_polynomial = 0x1021;
uint8_t  protocol_flags = 0, protocol_flags2 = 0, protocol_flags3 = 0;
uint8_t  option;
uint8_t  RX_num;
uint8_t  sub_protocol;
uint8_t  prev_power = 0xFD;
#define TELEMETRY_BUFFER_SIZE 32
uint8_t packet_in[TELEMETRY_BUFFER_SIZE];
// Prototypes the Arduino builder generates
uint16_t limit_channel_100(uint8_t num);
void NRF24L01_FlushTx(); void NRF24L01_FlushRx(); void NRF24L01_WriteReg(uint8_t reg, uint8_t data);
void NRF24L01_SetBitrate(uint8_t bitrate); void NRF24L01_SetPower(); void NRF24L01_SetTxRxMode(enum TXRX_State mode);
// Copied from Multiprotocol.ino
static uint8_t __attribute__((unused)) bit_reverse(uint8_t b_in)
{
	uint8_t b_out = 0;
	for (uint8_t i = 0; i < 8; ++i)
	{
		b_out = (b_out << 1) | (b_in & 1);
		b_in >>= 1;
	}
	return b_out;
}
static uint32_t sim_sync_calls = 0;
static void telemetry_set_input_sync(uint16_t) { sim_sync_calls++; }

// Copied from Multiprotocol.ino
static void __attribute__((unused)) crc16_update(uint8_t a, uint8_t bits)
{
	crc ^= a << 8;
	while(bits--)
		if (crc & 0x8000)
			crc = (crc << 1) ^ crc16_polynomial;
		else
			crc = crc << 1;
}

#endif
