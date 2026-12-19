/*
 This project is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 Multiprotocol is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with Multiprotocol.  If not, see <http://www.gnu.org/licenses/>.
 */
// EXPERIMENTAL - UNTESTED ON HARDWARE.
// KF8XX is a provisional name for the 2.4GHz link of a class of two-motor (differential thrust) toy aircraft.
// Model compatibility is not established. Everything below comes from passive (receive-only) captures.
// Each constant is tagged with what backs it:
//   [M] measured over the air     [D] derived, holds byte-exactly on every captured frame
//   [I] inferred, never observed directly     [U] unresolved, value is a configurable guess
// Details: experimental/KF8XX/PROTOCOL_SPECIFICATION.md and EVIDENCE_AND_ASSUMPTIONS.csv

#if defined(KF8XX_NRF24L01_INO)

#include "iface_nrf24l01.h"

//
// Configuration. Every [U] and [I] value is here so that it can be changed without touching the code.
//
#define KF8XX_BIND_TX_CHANNEL	50		// [M] transmitter bind frames, same channel for the 3 transmitters captured
#define KF8XX_BIND_RX_CHANNEL	51		// [M] aircraft frames, same channel for the 3 aircraft captured
#define KF8XX_BASE_CHANNEL		52		// [M] 52 on two transmitters, 51 on one. [U] how a transmitter chooses it
#define KF8XX_PACKET_PERIOD		5003	// [M] operational frame period in us
#define KF8XX_DUP_SPACING		1316	// [M] start to start of the 2 copies of an operational frame in us (329 bits), 0 = single copy
#define KF8XX_BIND_PERIOD		5340	// [M] bind frame period in us, 5340..5359 depending on the transmitter
#define KF8XX_TX_TIME			1400	// 130us PLL settling + 1152us on air (36 bytes at 250kbps) + margin
#define KF8XX_LINK_QUIET		47		// [I] bind periods (~250ms) without aircraft frame before going operational.
										//     Measured: the stock transmitter stops its bind frames 140..560ms after the last aircraft frame.
										//     Must stay above 8: the aircraft sends nothing for 37.6ms out of every 109.7ms.
//#define KF8XX_BIND_ALTERNATE			// [U] alternate unpaired and paired bind frames once the aircraft ID is known (seen on one capture)
#define KF8XX_THROTTLE_GATE				// not part of the protocol: throttle stays at 0 until the throttle channel has been seen low once

// RF transport corrections under test, see experimental/KF8XX/diagnostics/RF_TRANSPORT_FIX.md
// CE of the NRF24L01 is tied high on the STM32 modules: NRF_CE_on/off do nothing there.
// bit 0: power down before going from RX to TX, and wait for the frame to be sent before going from TX to RX
// bit 1: flush the TX FIFO before each new frame
// 0 is the transport of the first experimental binaries, kept as the default until one variant is verified on a module.
#ifndef KF8XX_RF_FIX
	#define KF8XX_RF_FIX		0
#endif
#define KF8XX_FIX_POWERDOWN		1
#define KF8XX_FIX_FLUSH			2

// Operational channel schedule selected by the protocol option. [U] the captures do not show the link hopping.
enum {
	KF8XX_SCHED_BASE=0,					// [M] stay on the first channel of the advertised table
	KF8XX_SCHED_CH1,					// [U] stay on the 2nd channel of the table
	KF8XX_SCHED_CH2,					// [U] stay on the 3rd channel of the table
	KF8XX_SCHED_CH3,					// [U] stay on the 4th channel of the table
	KF8XX_SCHED_ROUND_ROBIN,			// [U] next channel of the table on every frame period
};

#define KF8XX_PLAIN_SIZE		15
#define KF8XX_PAYLOAD_SIZE		30		// rate 1/2 code
#define KF8XX_TABLE_SIZE		4

enum {
	KF8XX_BIND_TX=0,
	KF8XX_BIND_LISTEN,
	KF8XX_DATA,
	KF8XX_DATA_DUP,
};

// Flags
#define KF8XX_RX_KNOWN			0x01	// rx_id[0..2] holds the aircraft ID
#define KF8XX_RX_HEARD			0x02	// the aircraft has been heard since the protocol started
#define KF8XX_LEARN				0x04	// a bind has been requested, an aircraft ID can be learnt
#define KF8XX_THR_ARMED			0x08	// the throttle channel has been seen low
#define KF8XX_ALT				0x10	// next bind frame is the unpaired one
static uint8_t kf8xx_flags;
static uint8_t kf8xx_sched_first, kf8xx_sched_len;

//
// Frame coding [D]: plain(15) -> rate 1/2 K=3 convolutional code (7,5) -> 4x4 bit interleaver -> whitening -> coded(30)
//
// PN9 x^9+x^5+1, seed 0x1FF, each byte bit reversed. Checked against a generator in the host tests.
const uint8_t PROGMEM KF8XX_whitening[KF8XX_PAYLOAD_SIZE] = {
	0xFF, 0x87, 0xB8, 0x59, 0xB7, 0xA1, 0xCC, 0x24, 0x57, 0x5E, 0x4B, 0x9C, 0x0E, 0xE9, 0xEA,
	0x50, 0x2A, 0xBE, 0xB4, 0x1B, 0xB6, 0xB0, 0x5D, 0xF1, 0xE6, 0x9A, 0xE3, 0x45, 0xFD, 0x2C };

// 4x4 bit matrix transpose of a 16 bits word, it is its own inverse
static uint16_t __attribute__((unused)) KF8XX_interleave(uint16_t w)
{
	uint16_t t;
	t = (w ^ (w >> 3)) & 0x0A0A;
	w ^= t ^ (t << 3);
	t = (w ^ (w >> 6)) & 0x00CC;
	w ^= t ^ (t << 6);
	return w;
}

static void __attribute__((unused)) KF8XX_encode(const uint8_t *plain, uint8_t *coded)
{
	uint8_t s1=0, s2=0;					// the 2 previous input bits, encoder starts at 0, no tail bits
	for(uint8_t i=0; i<KF8XX_PLAIN_SIZE; i++)
	{
		uint8_t in=plain[i];
		uint16_t w=0;
		for(uint8_t b=0; b<8; b++)
		{// MSB first
			uint8_t u=in>>7;
			in<<=1;
			w = (w<<2) | ((u^s1^s2)<<1) | (u^s2);	// generators 111 and 101
			s2=s1;
			s1=u;
		}
		w=KF8XX_interleave(w);
		*coded++ = (w>>8)  ^ pgm_read_byte_near(&KF8XX_whitening[2*i]);
		*coded++ = (w&0xFF) ^ pgm_read_byte_near(&KF8XX_whitening[2*i+1]);
	}
}

//
// Integrity checks [D]
//
// CRC-16/MODBUS of plain[5..11]
static uint16_t __attribute__((unused)) KF8XX_inner_crc(const uint8_t *plain)
{
	uint16_t c=0xFFFF;
	for(uint8_t i=5; i<12; i++)
	{
		c^=plain[i];
		for(uint8_t b=0; b<8; b++)
			c = (c&1) ? (c>>1)^0xA001 : c>>1;
	}
	return c;
}

// CRC-16/CCITT-FALSE of the on air address E6 E7 E7 E7 E7 followed by plain[0..12]
#define KF8XX_CRC_SEED			0x130F	// CRC of the address alone, checked in the host tests
static uint16_t __attribute__((unused)) KF8XX_outer_crc(const uint8_t *plain)
{
	crc=KF8XX_CRC_SEED;
	for(uint8_t i=0; i<13; i++)
		crc16_update(plain[i],8);
	return crc;
}

// Add the outer check and code the frame
static void __attribute__((unused)) KF8XX_encode_packet(uint8_t *plain, uint8_t *coded)
{
	uint16_t c=KF8XX_outer_crc(plain);
	plain[13]=c>>8;
	plain[14]=c;
	KF8XX_encode(plain,coded);
}

// Add the checks of a transmitter frame and code it into packet[]
static void __attribute__((unused)) KF8XX_finish_packet(uint8_t *plain)
{
	uint16_t c;
	plain[0]=0x20;						// [M] constant on every frame, [U] meaning
	c=KF8XX_inner_crc(plain);
	plain[1]=c>>8;
	plain[12]=c;
	KF8XX_encode_packet(plain,packet);
}

//
// Identity
//
static bool __attribute__((unused)) KF8XX_valid_rx_id(const uint8_t *id)
{
	return (id[0] & id[1] & id[2]) != 0xFF;	// blank EEPROM
}

// [D] operational ID = transmitter ID + aircraft ID, byte by byte without carry (2 pairings captured)
static void __attribute__((unused)) KF8XX_operational_id(uint8_t *id)
{
	for(uint8_t i=0; i<3; i++)
		id[i]=rx_tx_addr[i+1]+rx_id[i];
}

static void __attribute__((unused)) KF8XX_initialize_txid()
{
	// Transmitter ID is rx_tx_addr[1..3] which depends on the module ID and the RX number
	// [M] advertised table: base, base+3, base+25, base+29
	hopping_frequency[0]=KF8XX_BASE_CHANNEL;
	hopping_frequency[1]=KF8XX_BASE_CHANNEL+3;
	hopping_frequency[2]=KF8XX_BASE_CHANNEL+25;
	hopping_frequency[3]=KF8XX_BASE_CHANNEL+29;
}

// The operational schedule is kept apart from the advertised table: first entry used and number of entries
static void __attribute__((unused)) KF8XX_initialize_schedule()
{
	kf8xx_sched_first=option;
	kf8xx_sched_len=1;
	if(kf8xx_sched_first>=KF8XX_SCHED_ROUND_ROBIN)
	{
		if(kf8xx_sched_first==KF8XX_SCHED_ROUND_ROBIN)
			kf8xx_sched_len=KF8XX_TABLE_SIZE;
		kf8xx_sched_first=KF8XX_SCHED_BASE;	// anything unknown falls back to the measured behaviour
	}
	hopping_frequency_no=0;
}

//
// Frames
//
static void __attribute__((unused)) KF8XX_build_bind_packet(bool paired)
{
	uint8_t plain[KF8XX_PLAIN_SIZE];
	memcpy(&plain[2],&rx_tx_addr[1],3);						// transmitter ID
	memcpy(&plain[5],hopping_frequency,KF8XX_TABLE_SIZE);	// advertised table
	if(paired)
		memcpy(&plain[9],rx_id,3);							// aircraft ID
	else
		memset(&plain[9],0xED,3);
	KF8XX_finish_packet(plain);
}

// Control mapping, kept apart from the frame layout
static void __attribute__((unused)) KF8XX_controls(uint8_t *plain)
{
	uint8_t thr=convert_channel_8b(THROTTLE);				// [M] 00..FF
	#ifdef KF8XX_THROTTLE_GATE
		if(Channel_data[THROTTLE] <= CHANNEL_MIN_100+10)
			kf8xx_flags |= KF8XX_THR_ARMED;
		if((kf8xx_flags & KF8XX_THR_ARMED)==0)
			thr=0;
	#endif
	plain[5]=thr;											// [I] throttle
	plain[6]=0x80;											// [M] constant, [U] meaning
	plain[7]=0x80;											// [M] constant, [U] meaning
	plain[8]=convert_channel_16b_limit(AILERON,0x0B,0xF5);	// [I] steering: [M] 0B..80..F8 seen, low is left
	plain[9]=0x00;											// [M] 00 20 60 on 98.9% of the frames
	plain[10]=0x20;											// [U] 1F seen, cause not recorded: left constant
	plain[11]=0x60;											// [U] A0 seen, cause not recorded: left constant
}

static void __attribute__((unused)) KF8XX_build_data_packet()
{
	uint8_t plain[KF8XX_PLAIN_SIZE];
	KF8XX_operational_id(&plain[2]);
	KF8XX_controls(plain);
	KF8XX_finish_packet(plain);
}

// An aircraft frame: 20 CA DE ID[3] SUM 00*6 CRC[2] with SUM=CA+DE+ID[0]+ID[1]+ID[2].
// The ID is read from the coded block, the frame this ID gives is coded again and has to be the block received bit for bit.
// No error correction: a block with a wrong bit is rejected.
static bool __attribute__((unused)) KF8XX_parse_rx_packet(const uint8_t *coded, uint8_t *id)
{
	uint8_t plain[KF8XX_PLAIN_SIZE];
	uint8_t tmp[KF8XX_PAYLOAD_SIZE];
	uint8_t x=0;
	for(uint8_t i=3; i<7; i++)
	{
		uint16_t w = (uint16_t)(coded[2*i] ^ pgm_read_byte_near(&KF8XX_whitening[2*i]))<<8;
		w |= coded[2*i+1] ^ pgm_read_byte_near(&KF8XX_whitening[2*i+1]);
		w=KF8XX_interleave(w);
		// The xor of the 2 output bits of a step is the input bit of the previous step
		for(uint8_t b=0; b<8; b++)
		{
			if(b==1 && i>3)
				id[i-4]=x;
			x = (x<<1) | (((w>>15)^(w>>14))&1);
			w<<=2;
		}
	}
	memset(plain,0,KF8XX_PLAIN_SIZE);
	plain[0]=0x20;
	plain[1]=0xCA;
	plain[2]=0xDE;
	memcpy(&plain[3],id,3);
	plain[6]=0xCA + 0xDE + id[0] + id[1] + id[2];
	KF8XX_encode_packet(plain,tmp);
	return memcmp(tmp,coded,KF8XX_PAYLOAD_SIZE)==0;
}

//
// Radio: NRF24L01 at 250kbps, 5 bytes address, no CRC, no auto ack, 30 bytes payload. On air: AA E6 E7 E7 E7 E7 + 30 bytes.
//
#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
	static uint8_t kf8xx_rf_mode;		// direction the radio was last set to

	// Let the frame finish before the channel and the direction change, as BAYANG does.
	// 1.5ms covers the longest start up after power down given by the datasheet.
	static void __attribute__((unused)) KF8XX_wait_sent()
	{
		uint16_t start=(uint16_t)micros();
		while((uint16_t)((uint16_t)micros()-start) < 1500)
			if(NRF24L01_ReadReg(NRF24L01_07_STATUS) & _BV(NRF24L01_07_TX_DS))
				break;
	}
#endif

static void __attribute__((unused)) KF8XX_SetTxRxMode(enum TXRX_State mode)
{
	#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
		if(mode!=kf8xx_rf_mode)
		{
			if(mode==TX_EN)
				NRF24L01_WriteReg(NRF24L01_00_CONFIG, 0);											// power down: the only way out of RX with CE high
			kf8xx_rf_mode=mode;
		}
	#endif
	NRF_CE_off;
	NRF24L01_WriteReg(NRF24L01_07_STATUS, _BV(NRF24L01_07_RX_DR) | _BV(NRF24L01_07_TX_DS) | _BV(NRF24L01_07_MAX_RT));
	if(mode==TX_EN)
	{
		#if KF8XX_RF_FIX & KF8XX_FIX_FLUSH
			NRF24L01_FlushTx();
		#endif
		NRF24L01_WriteReg(NRF24L01_00_CONFIG, _BV(NRF24L01_00_PWR_UP));								// no CRC
	}
	else
	{
		NRF24L01_FlushRx();
		NRF24L01_WriteReg(NRF24L01_00_CONFIG, _BV(NRF24L01_00_PWR_UP) | _BV(NRF24L01_00_PRIM_RX));	// no CRC
	}
	NRF_CE_on;
}

static void __attribute__((unused)) KF8XX_send(uint8_t ch)
{
	NRF24L01_WriteReg(NRF24L01_05_RF_CH, ch);
	NRF24L01_SetPower();
	KF8XX_SetTxRxMode(TX_EN);
	NRF24L01_WritePayload(packet, KF8XX_PAYLOAD_SIZE);
}

static void __attribute__((unused)) KF8XX_RF_init()
{
	NRF24L01_Initialize();
	#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
		kf8xx_rf_mode=TXRX_OFF;												// whatever state the radio is in, the first use powers it down
	#endif
	NRF24L01_SetBitrate(NRF24L01_BR_250K);									// [M] 250kbps
	// The NRF24L01 sends the address last byte first
	NRF24L01_WriteRegisterMulti(NRF24L01_10_TX_ADDR,    (uint8_t*)"\xE7\xE7\xE7\xE7\xE6", 5);
	NRF24L01_WriteRegisterMulti(NRF24L01_0A_RX_ADDR_P0, (uint8_t*)"\xE7\xE7\xE7\xE7\xE6", 5);
	NRF24L01_WriteReg(NRF24L01_11_RX_PW_P0, KF8XX_PAYLOAD_SIZE);
}

//
// Link state machine
//
// An aircraft frame has been received during the bind/link phase
static void __attribute__((unused)) KF8XX_rx_frame(const uint8_t *id)
{
	if(kf8xx_flags & KF8XX_RX_KNOWN)
	{
		if(memcmp(id,rx_id,3)==0)
		{// The aircraft we are bound to is there
			kf8xx_flags |= KF8XX_RX_HEARD;
			bind_counter=0;
		}
		return;
	}
	if(kf8xx_flags & KF8XX_LEARN)
	{// A bind has been requested: store the ID of the aircraft which answers. The frame has been checked bit for bit.
		uint16_t addr=KF8XX_EEPROM_OFFSET+RX_num*3;
		for(uint8_t i=0; i<3; i++)
		{
			rx_id[i]=id[i];
			eeprom_write_byte((EE_ADDR)(addr+i),id[i]);
		}
		kf8xx_flags |= KF8XX_RX_KNOWN | KF8XX_RX_HEARD;
		bind_counter=0;
	}
}

uint16_t KF8XX_callback()
{
	uint8_t id[3];

	switch(phase)
	{
		case KF8XX_BIND_LISTEN:
			#if KF8XX_RF_FIX & KF8XX_FIX_POWERDOWN
				KF8XX_wait_sent();
			#endif
			NRF24L01_WriteReg(NRF24L01_05_RF_CH, KF8XX_BIND_RX_CHANNEL);
			KF8XX_SetTxRxMode(RX_EN);
			phase=KF8XX_BIND_TX;
			return KF8XX_BIND_PERIOD-KF8XX_TX_TIME;
		case KF8XX_BIND_TX:
			// Result of the previous listen window
			if(NRF24L01_ReadReg(NRF24L01_07_STATUS) & _BV(NRF24L01_07_RX_DR))
			{
				NRF24L01_ReadPayload(packet_in, KF8XX_PAYLOAD_SIZE);
				if(KF8XX_parse_rx_packet(packet_in,id))
					KF8XX_rx_frame(id);
			}
			if((kf8xx_flags & (KF8XX_RX_KNOWN|KF8XX_RX_HEARD))!=(KF8XX_RX_KNOWN|KF8XX_RX_HEARD) || bind_counter++<KF8XX_LINK_QUIET)
			{
				#ifdef KF8XX_BIND_ALTERNATE
					kf8xx_flags ^= KF8XX_ALT;
					KF8XX_build_bind_packet((kf8xx_flags & KF8XX_RX_KNOWN) && (kf8xx_flags & KF8XX_ALT)==0);
				#else
					KF8XX_build_bind_packet(kf8xx_flags & KF8XX_RX_KNOWN);
				#endif
				KF8XX_send(KF8XX_BIND_TX_CHANNEL);				// [M] single copy
				phase=KF8XX_BIND_LISTEN;
				return KF8XX_TX_TIME;
			}
			// [I] the aircraft has stopped its bind frames: it is waiting for us on the operational channel
			BIND_DONE;
			phase=KF8XX_DATA;
			// fall through
		case KF8XX_DATA:
			#ifdef MULTI_SYNC
				telemetry_set_input_sync(KF8XX_PACKET_PERIOD);
			#endif
			KF8XX_build_data_packet();
			KF8XX_send(hopping_frequency[kf8xx_sched_first+hopping_frequency_no]);
			#if KF8XX_DUP_SPACING != 0
				phase=KF8XX_DATA_DUP;
				return KF8XX_DUP_SPACING;
			#else
				if(++hopping_frequency_no>=kf8xx_sched_len)
					hopping_frequency_no=0;
				return KF8XX_PACKET_PERIOD;
			#endif
		default: //KF8XX_DATA_DUP
			// [M] second copy of the same frame on the same channel
			NRF24L01_WritePayload(packet, KF8XX_PAYLOAD_SIZE);
			if(++hopping_frequency_no>=kf8xx_sched_len)
				hopping_frequency_no=0;
			phase=KF8XX_DATA;
			return KF8XX_PACKET_PERIOD-KF8XX_DUP_SPACING;
	}
}

void KF8XX_init()
{
	KF8XX_initialize_txid();
	KF8XX_initialize_schedule();
	KF8XX_RF_init();

	kf8xx_flags=0;
	bind_counter=0;
	if(IS_BIND_IN_PROGRESS)
		kf8xx_flags=KF8XX_LEARN;							// learn the ID of the aircraft which answers
	else
	{// Load the aircraft ID
		uint16_t addr=KF8XX_EEPROM_OFFSET+RX_num*3;
		for(uint8_t i=0; i<3; i++)
			rx_id[i]=eeprom_read_byte((EE_ADDR)(addr+i));
		if(KF8XX_valid_rx_id(rx_id))
			kf8xx_flags=KF8XX_RX_KNOWN;
		// Without a stored ID only unpaired bind frames are sent until a bind is requested
	}
	// [I] The aircraft has to be linked after each of its power up: always start with the bind frames.
	// No operational frame is sent before the aircraft has been heard.
	BIND_IN_PROGRESS;
	phase=KF8XX_BIND_TX;
}

#endif
