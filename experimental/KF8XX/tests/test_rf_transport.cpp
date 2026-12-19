// What each transport variant puts on air in the STM32 radio model. One build per variant and model:
//   -DKF8XX_RF_FIX=0..3   firmware transport variant
//   -DSIM_CE_CONTROLLED   the first, wrong, radio model in which the firmware drives CE
//   -DSIM_RX_TO_TX_DIRECT=1  a chip that leaves RX on a CONFIG write alone
// Prints one line per start-up time. Simulation only.
#include "harness.h"
#include "Convert.ino"
#include "NRF24l01_SPI.ino"
#include "KF8XX_nrf24l01.ino"
#include "ref_codec.h"

static const uint32_t AC_SLOT = 6388, AC_FRAMES = 12, AC_PERIOD = 109665, AIR = 1152;

int main()
{
	static const uint32_t tpd[] = { 0, 150, 700, 1500 };
	for(int k = 0; k < 4; k++)
	{
		sim_tpd2stby = tpd[k];
		sim_now = 1000; sim_nrf_reset();
		memset(sim_ee, 0xFF, sizeof(sim_ee));
		for(int i = 0; i < NUM_CHN; i++) Channel_data[i] = CHANNEL_MID;
		Channel_data[THROTTLE] = CHANNEL_MIN_100;
		protocol_flags = 0; option = 0; RX_num = 0; prev_power = 0xFD; crc16_polynomial = 0x1021;
		rx_tx_addr[1] = 0x3E; rx_tx_addr[2] = 0x2F; rx_tx_addr[3] = 0x44;
		uint8_t id[3] = { 0x4C, 0x91, 0x0E }, pt[15], coded[30];
		ref_rx_frame(id, pt); ref_encode(pt, coded);
		BIND_IN_PROGRESS;
		KF8XX_init();
		// 5 s alone, then 5 s with an aircraft that never stops (the worst case for the transmitter)
		long aired_alone = 0, unpaired = 0, paired = 0, bad = 0, received = 0; uint64_t nf = 0, t_on = sim_now + 5000000;
		uint64_t end = sim_now + 10000000, t_first_paired = 0;
		while(sim_now < end)
		{
			sim_busy = 0;
			uint16_t d = KF8XX_callback();
			uint64_t next = sim_now + d, from = sim_time();
			for(;;)
			{
				uint64_t t0 = t_on + (nf / AC_FRAMES) * AC_PERIOD + (nf % AC_FRAMES) * AC_SLOT;
				if(t0 + AIR > next) break;
				nf++;
				if(t0 >= from && sim_rx_offer(t0, 51, REF_ADDR, coded, 30)) received++;
			}
			sim_busy = 0; sim_now = next; sim_advance(sim_now);
			if(sim_now <= t_on) aired_alone = nrf.tx.size();
		}
		uint64_t worst_gap = 0, prev = 0;
		for(size_t i = 0; i < nrf.tx.size(); i++)
		{
			const SimTx &t = nrf.tx[i];
			if(ref_decode(t.pl, pt) != 0 || !ref_outer_ok(pt) || !ref_inner_ok(pt) || t.ch != 50 || t.len != 30) { bad++; continue; }
			if(pt[9] == 0xED) unpaired++; else if(!memcmp(pt + 9, id, 3)) { if(!paired) t_first_paired = t.t_air; paired++; } else bad++;
			if(prev && t.t_air - prev > worst_gap) worst_gap = t.t_air - prev;
			prev = t.t_air;
		}
		printf("tpd2stby=%u aired_alone_5s=%ld unpaired=%ld paired=%ld bad=%ld aircraft_frames_received=%ld id_learnt=%d first_paired_ms=%ld worst_gap_us=%llu stuck_in_fifo=%zu dropped_fifo_full=%u cut_short=%u flushed_unsent=%u\n",
			sim_tpd2stby, aired_alone, unpaired, paired, bad, received, (kf8xx_flags & KF8XX_RX_KNOWN) ? 1 : 0,
			t_first_paired ? (long)((t_first_paired - t_on) / 1000) : -1, (unsigned long long)worst_gap, nrf.fifo.size(), nrf.dropped_fifo_full, nrf.aborted, nrf.flushed_unsent);
	}
	return 0;
}
