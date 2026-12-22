/* Host regression for XN297_ReadEnhancedPayload.
 *
 * The fixed reader below follows Multiprotocol/XN297_EMU.ino on this
 * branch. The stock reader is pascallanger bcf063c. Neither function
 * is allowed to depend on bytes the radio copy did not write.
 *
 * len is a maximum, not an exact size. A shorter PCF is legal.
 * A longer PCF is not, and must not be turned into a success by
 * whatever happens to sit past the copied prefix.
 *
 * Build: see run.sh. Requires AddressSanitizer and UBSan.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>

#define XN297_SCRAMBLE_SEED 0xE3B14BE0u
#define XN297_NRF 0
#define XN297_CC2500 1

uint16_t crc;
uint16_t crc16_polynomial;
uint32_t xn297_lfsr;
int xn297_scramble_enabled, xn297_crc, xn297_rf;
uint8_t xn297_addr_len;
uint8_t xn297_tx_addr[5], xn297_rx_addr[5];
static uint8_t xn297_pid;

static uint8_t air[96];
static int air_len;
static int radio_ask;
static int radio_ask_max;
static int radio_overflows;
static int read_calls_nrf, read_calls_cc;
static int failures;

static void fail(const char *msg)
{
	printf("FAIL %s\n", msg);
	failures++;
}

static void failf(const char *msg, int a, int b)
{
	printf("FAIL %s (%d vs %d)\n", msg, a, b);
	failures++;
}

static uint8_t bit_reverse(uint8_t b_in)
{
	uint8_t b_out = 0;
	for (uint8_t i = 0; i < 8; ++i) {
		b_out = (uint8_t)((b_out << 1) | (b_in & 1));
		b_in >>= 1;
	}
	return b_out;
}

static void crc16_update(uint8_t a, uint8_t bits)
{
	crc ^= (uint16_t)a << 8;
	while (bits--) {
		if (crc & 0x8000)
			crc = (uint16_t)((crc << 1) ^ crc16_polynomial);
		else
			crc = (uint16_t)(crc << 1);
	}
}

static uint8_t XN297_scramble_byte(void)
{
	uint8_t s = (uint8_t)(xn297_lfsr >> 24);
	xn297_lfsr = (xn297_lfsr << 8) | ((uint32_t)(uint8_t)(s ^ (xn297_lfsr >> 8)) << 4);
	return s;
}

static void XN297_scramble_init(void)
{
	xn297_lfsr = xn297_scramble_enabled ? XN297_SCRAMBLE_SEED : 0;
}

static uint8_t XN297_crc_scramble(uint8_t b)
{
	crc16_update(b, 8);
	return (uint8_t)(b ^ XN297_scramble_byte());
}

static uint8_t XN297_unscramble_crc(uint8_t b)
{
	b = (uint8_t)(b ^ XN297_scramble_byte());
	crc16_update(b, 8);
	return b;
}

/* Both transceivers clock out exactly `length` bytes. Bytes the caller
 * did not ask for stay untouched. Asking for more than 32 walks off
 * uint8_t buffer[32] in the reader (ASan). */
static void radio_read(uint8_t *msg, uint8_t length)
{
	radio_ask = length;
	if (length > radio_ask_max)
		radio_ask_max = length;
	if (length > 32)
		radio_overflows++;
	for (uint8_t i = 0; i < length; i++)
		msg[i] = (i < air_len) ? air[i] : 0x00;
}

static void NRF24L01_ReadPayload(uint8_t *data, uint8_t length)
{
	read_calls_nrf++;
	radio_read(data, length);
}

static void CC2500_ReadData(uint8_t *dpbuffer, uint8_t len)
{
	read_calls_cc++;
	radio_read(dpbuffer, len);
}

static void XN297_ReceivePayload(uint8_t *msg, uint8_t len)
{
	if (xn297_crc)
		len = (uint8_t)(len + 2);
	if (xn297_rf == XN297_NRF)
		NRF24L01_ReadPayload(msg, len);
	else
		CC2500_ReadData(msg, len);
}

static void XN297_SendPayload(uint8_t *msg, uint8_t len)
{
	int skip = xn297_addr_len;
	if (xn297_rf == XN297_NRF && xn297_addr_len < 4)
		skip += 1;
	if (skip > len)
		skip = len;
	air_len = len - skip;
	if (air_len > (int)sizeof air)
		air_len = (int)sizeof air;
	if (air_len < 0)
		air_len = 0;
	memcpy(air, msg + skip, (size_t)air_len);
}

/* Upstream writer, with a staging buffer wider than the firmware's
 * uint8_t buf[32] so a boundary frame can be built. CRC-off sends
 * last+1: upstream passes the index and drops the final byte. No
 * enhanced caller disables CRC, and this file is a reader test. */
static void XN297_WriteEnhancedPayload(uint8_t *msg, uint8_t len, uint8_t noack)
{
	uint8_t buf[80];
	uint8_t last = 0;

	if (xn297_rf == XN297_NRF && xn297_addr_len < 4)
		buf[last++] = 0x55;

	crc = 0xFFFF;
	XN297_scramble_init();
	for (uint8_t i = 0; i < xn297_addr_len; ++i)
		buf[last++] = XN297_crc_scramble(xn297_tx_addr[xn297_addr_len - i - 1]);

	buf[last++] = XN297_crc_scramble((uint8_t)((len << 1) | (xn297_pid >> 1)));
	buf[last] = (uint8_t)((xn297_pid << 7) | (noack << 6));

	if (len) {
		buf[last] = XN297_crc_scramble((uint8_t)(buf[last] | (bit_reverse(msg[0]) >> 2)));
		for (uint8_t i = 0; i < (uint8_t)(len - 1); ++i) {
			last++;
			buf[last] = XN297_crc_scramble((uint8_t)((bit_reverse(msg[i]) << 6) | (bit_reverse(msg[i + 1]) >> 2)));
		}
		last++;
		buf[last] = (uint8_t)(bit_reverse(msg[len - 1]) << 6);
	}
	crc16_update(buf[last], 2);
	buf[last] = (uint8_t)(buf[last] ^ ((xn297_lfsr >> 24) & 0xc0));

	if (xn297_crc) {
		crc = (uint16_t)(~crc ^ (xn297_lfsr >> 14));
		buf[last++] |= (uint8_t)((crc >> 8) >> 2);
		buf[last++] = (uint8_t)(((crc >> 8) << 6) | ((crc & 0xff) >> 2));
		buf[last++] = (uint8_t)((crc & 0xff) << 6);
		xn297_pid = (uint8_t)((xn297_pid + 1) & 0x03);
		XN297_SendPayload(buf, last);
	} else {
		xn297_pid = (uint8_t)((xn297_pid + 1) & 0x03);
		XN297_SendPayload(buf, (uint8_t)(last + 1));
	}
}

/* STOCK. XN297_ReadEnhancedPayload at bcf063c, no inserted memset. */
static uint8_t read_stock(uint8_t *msg, uint8_t len)
{
	uint8_t buffer[32];
	uint8_t pcf_size;

	XN297_ReceivePayload(buffer, (uint8_t)(len + 2));
	crc = 0xFFFF;
	XN297_scramble_init();
	for (uint8_t i = 0; i < xn297_addr_len; ++i)
		XN297_unscramble_crc(xn297_rx_addr[xn297_addr_len - i - 1]);
	pcf_size = XN297_unscramble_crc(buffer[0]) >> 1;
	if (pcf_size > 32)
		return 255;
	for (uint8_t i = 0; i < pcf_size; i++) {
		msg[i] = bit_reverse((uint8_t)(((buffer[i + 1] << 2) | (buffer[i + 2] >> 6)) ^ (xn297_lfsr >> 22)));
		XN297_unscramble_crc(buffer[i + 1]);
	}
	crc16_update((uint8_t)((buffer[pcf_size + 1] ^ (xn297_lfsr >> 24)) & 0xc0), 2);

	if (!xn297_crc)
		return pcf_size;

	crc = (uint16_t)(~crc ^ (xn297_lfsr >> 14));
	uint16_t crcxored = (uint16_t)((buffer[pcf_size + 1] << 10) | (buffer[pcf_size + 2] << 2) | (buffer[pcf_size + 3] >> 6));
	if (crc == crcxored)
		return pcf_size;
	return 255;
}

/* FIXED. Same control flow as the patched XN297_EMU.ino. */
static uint8_t read_fixed(uint8_t *msg, uint8_t len)
{
	uint8_t buffer[32];
	uint8_t pcf_size;
	uint8_t rx_len = len;

	if (xn297_crc) {
		if (rx_len > 28)
			rx_len = 28;
	} else if (rx_len > 30)
		rx_len = 30;

	XN297_ReceivePayload(buffer, (uint8_t)(rx_len + 2));
	if (rx_len != len)
		return 255;
	crc = 0xFFFF;
	XN297_scramble_init();
	for (uint8_t i = 0; i < xn297_addr_len; ++i)
		XN297_unscramble_crc(xn297_rx_addr[xn297_addr_len - i - 1]);
	pcf_size = XN297_unscramble_crc(buffer[0]) >> 1;
	if (pcf_size > 32)
		return 255;
	uint8_t n = pcf_size;
	if (n > len)
		n = len;
	for (uint8_t i = 0; i < n; i++) {
		msg[i] = bit_reverse((uint8_t)(((buffer[i + 1] << 2) | (buffer[i + 2] >> 6)) ^ (xn297_lfsr >> 22)));
		XN297_unscramble_crc(buffer[i + 1]);
	}
	if (pcf_size > len)
		return 255;
	crc16_update((uint8_t)((buffer[pcf_size + 1] ^ (xn297_lfsr >> 24)) & 0xc0), 2);

	if (!xn297_crc)
		return pcf_size;

	crc = (uint16_t)(~crc ^ (xn297_lfsr >> 14));
	uint16_t crcxored = (uint16_t)((buffer[pcf_size + 1] << 10) | (buffer[pcf_size + 2] << 2) | (buffer[pcf_size + 3] >> 6));
	if (crc == crcxored)
		return pcf_size;
	return 255;
}

/* Shadow of the FIXED control flow. Every buffer index is checked.
 * A read of a byte the radio was not asked for, or of index >= 32,
 * increments sh_bad. sh_mem is fully defined, so a match against
 * read_fixed also shows the real function did not use stack garbage. */
static int sh_bad;
static int sh_copied;
static uint8_t sh_mem[40];
static uint8_t sh_have[40];

static uint8_t SH(int i)
{
	if (i < 0 || i >= 32 || !sh_have[i])
		sh_bad++;
	if (i < 0 || i >= (int)sizeof sh_mem)
		return 0;
	return sh_mem[i];
}

static uint8_t read_shadow(uint8_t *msg, uint8_t len)
{
	uint8_t rx_len = len;
	uint8_t pcf_size;
	sh_bad = 0;
	memset(sh_have, 0, sizeof sh_have);
	memset(sh_mem, 0xA5, sizeof sh_mem);

	if (xn297_crc) {
		if (rx_len > 28)
			rx_len = 28;
	} else if (rx_len > 30)
		rx_len = 30;

	{
		unsigned n = (unsigned)rx_len + 2u;
		if (xn297_crc)
			n += 2u;
		sh_copied = (int)n;
		if (n > 32)
			sh_bad++;
		for (unsigned i = 0; i < n && i < 32; i++) {
			sh_mem[i] = (i < (unsigned)air_len) ? air[i] : 0x00;
			sh_have[i] = 1;
		}
	}
	if (rx_len != len)
		return 255;

	crc = 0xFFFF;
	XN297_scramble_init();
	for (uint8_t i = 0; i < xn297_addr_len; ++i)
		XN297_unscramble_crc(xn297_rx_addr[xn297_addr_len - i - 1]);
	pcf_size = XN297_unscramble_crc(SH(0)) >> 1;
	if (pcf_size > 32)
		return 255;
	uint8_t n = pcf_size;
	if (n > len)
		n = len;
	for (uint8_t i = 0; i < n; i++) {
		uint8_t b1 = SH(i + 1);
		uint8_t b2 = SH(i + 2);
		msg[i] = bit_reverse((uint8_t)(((b1 << 2) | (b2 >> 6)) ^ (xn297_lfsr >> 22)));
		XN297_unscramble_crc(b1);
	}
	if (pcf_size > len)
		return 255;
	crc16_update((uint8_t)((SH(pcf_size + 1) ^ (xn297_lfsr >> 24)) & 0xc0), 2);
	if (!xn297_crc)
		return pcf_size;
	crc = (uint16_t)(~crc ^ (xn297_lfsr >> 14));
	uint16_t crcxored = (uint16_t)((SH(pcf_size + 1) << 10) | (SH(pcf_size + 2) << 2) | (SH(pcf_size + 3) >> 6));
	return crc == crcxored ? pcf_size : 255;
}

/* ---- fixtures ---- */

#define PRE 8
#define MSG 48
#define POST 8

struct canary {
	uint8_t pre[PRE];
	uint8_t msg[MSG];
	uint8_t post[POST];
};

static const uint8_t ADDRS[3][5] = {
	{0x11, 0x22, 0x33, 0x00, 0x00},
	{0xC7, 0x95, 0x3C, 0xBB, 0x00},
	{0xC7, 0x95, 0x3C, 0xBB, 0xA5},
};

static void set_addr(const uint8_t *addr, uint8_t n)
{
	xn297_addr_len = n;
	memcpy(xn297_tx_addr, addr, n);
	crc16_polynomial = 0x1021;
	XN297_scramble_init();
	for (uint8_t i = n; i--;)
		xn297_rx_addr[i] = (uint8_t)(addr[i] ^ XN297_scramble_byte());
}

static void fill_pattern(uint8_t *m, int n, uint8_t seed)
{
	for (int i = 0; i < n; i++)
		m[i] = (uint8_t)(seed + i * 17);
}

static void arm(struct canary *c)
{
	memset(c->pre, 0xA5, PRE);
	memset(c->msg, 0x5A, MSG);
	memset(c->post, 0xC3, POST);
}

static int canary_edges(const struct canary *c)
{
	for (int i = 0; i < PRE; i++)
		if (c->pre[i] != 0xA5)
			return 0;
	for (int i = 0; i < POST; i++)
		if (c->post[i] != 0xC3)
			return 0;
	return 1;
}

/* Bytes at and after `from` must still be the canary fill. */
static int tail_untouched(const struct canary *c, int from)
{
	for (int i = from; i < MSG; i++)
		if (c->msg[i] != 0x5A)
			return 0;
	return 1;
}

static void expect_edges(const struct canary *c, const char *what)
{
	if (!canary_edges(c))
		fail(what);
}

static int stock_oob(uint8_t len, uint8_t pcf)
{
	if (xn297_crc) {
		if (len > 28)
			return 1;
		if (pcf >= 29)
			return 1;
	} else {
		if (len > 30)
			return 1;
		if (pcf >= 31)
			return 1;
	}
	return 0;
}

static int child_fixed(uint8_t len)
{
	pid_t p = fork();
	if (p < 0)
		return -1;
	if (p == 0) {
		int dn = open("/dev/null", O_WRONLY);
		if (dn >= 0) {
			dup2(dn, 2);
			close(dn);
		}
		struct canary c;
		arm(&c);
		uint8_t r = read_fixed(c.msg, len);
		_exit(r);
	}
	int st = 0;
	waitpid(p, &st, 0);
	if (WIFEXITED(st))
		return WEXITSTATUS(st);
	return -2; /* signalled */
}

static int child_stock_aborted(uint8_t len)
{
	pid_t p = fork();
	if (p < 0)
		return 0;
	if (p == 0) {
		int dn = open("/dev/null", O_WRONLY);
		if (dn >= 0) {
			dup2(dn, 2);
			close(dn);
		}
		uint8_t msg[48];
		memset(msg, 0x5A, sizeof msg);
		(void)read_stock(msg, len);
		_exit(0);
	}
	int st = 0;
	waitpid(p, &st, 0);
	if (!WIFEXITED(st))
		return 1;
	/* ASan may _exit(1) instead of raising. A clean return is 0. */
	return WEXITSTATUS(st) != 0;
}

/* Bytes stock actually clocks into buffer[32], after the uint8_t
 * narrowings in the call and in XN297_ReceivePayload. */
static int stock_copy_len(uint8_t len)
{
	unsigned n = (uint8_t)(len + 2u);
	if (xn297_crc)
		n = (uint8_t)(n + 2u);
	return (int)n;
}

static void emit(uint8_t *payload, uint8_t n)
{
	xn297_pid = 0;
	XN297_WriteEnhancedPayload(payload, n, 0);
}

static void check_pair(const struct canary *fx, uint8_t rfx, const struct canary *sh, uint8_t rsh, int keep, const char *what)
{
	if (rfx != rsh)
		failf(what, rfx, rsh);
	if (memcmp(fx->msg, sh->msg, MSG) != 0)
		fail(what);
	expect_edges(fx, what);
	expect_edges(sh, what);
	if (!tail_untouched(fx, keep))
		fail(what);
	(void)what;
}

/* Legal frame: PCF length == payload length, read with `req`. */
static void one_frame(uint8_t *payload, uint8_t n, uint8_t req, int expect_ok)
{
	struct canary fx, sh, st;
	emit(payload, n);
	arm(&fx);
	arm(&sh);
	uint8_t rfx = read_fixed(fx.msg, req);
	uint8_t rsh = read_shadow(sh.msg, req);
	int keep = (n <= req && n <= 32) ? n : (n > 32 ? 0 : req);
	if (req > (xn297_crc ? 28 : 30))
		keep = 0; /* width refusal writes nothing */
	check_pair(&fx, rfx, &sh, rsh, keep, "fixed/shadow diverge");
	if (sh_bad)
		fail("shadow read outside the copied prefix");
	if (radio_ask > 32)
		fail("fixed reader asked for more than 32 bytes");

	if (expect_ok) {
		if (rfx != n)
			failf("legal frame return", rfx, n);
		if (n && memcmp(fx.msg, payload, n) != 0)
			fail("legal frame payload");
		if (!tail_untouched(&fx, n))
			fail("legal frame wrote past pcf_size");
	}

	/* Stock is comparable only when every index it uses was copied
	 * and stays inside buffer[32]. That is pcf<=len and the request
	 * itself fits. Those results are a compatibility contract. */
	if (!stock_oob(req, n) && n <= req && req <= (xn297_crc ? 28 : 30)) {
		arm(&st);
		uint8_t rst = read_stock(st.msg, req);
		if (rst != rfx || memcmp(st.msg, fx.msg, MSG) != 0)
			fail("stock/fixed diverge on an in-bounds frame");
	}
}

static void test_roundtrip(void)
{
	const uint8_t lens[] = {0, 1, 3, 6, 8, 10, 12, 15, 16, 28};
	const int nlens = 10;
	uint8_t payload[32];
	int cases = 0;

	for (int crc_on = 0; crc_on <= 1; crc_on++) {
		for (int scr = 0; scr <= 1; scr++) {
			for (int rf = 0; rf <= 1; rf++) {
				for (int ai = 0; ai < 3; ai++) {
					uint8_t alen = (uint8_t)(ai + 3);
					xn297_crc = crc_on;
					xn297_scramble_enabled = scr;
					xn297_rf = rf;
					set_addr(ADDRS[ai], alen);
					for (int li = 0; li < nlens; li++) {
						uint8_t n = lens[li];
						if (!crc_on && n > 30)
							continue;
						if (crc_on && n > 28)
							continue;
						fill_pattern(payload, n, (uint8_t)(0x20 + n));
						int before = failures;
						one_frame(payload, n, n, 1);
						if (failures != before)
							printf("  context crc=%d scr=%d rf=%d addr=%u len=%u\n",
								crc_on, scr, rf, alen, n);
						cases++;
					}
				}
			}
		}
	}
	printf("roundtrip frames %d\n", cases);
}

static void test_short_callers(void)
{
	uint8_t payload[16];
	const uint8_t addr[5] = {0xC7, 0x95, 0x3C, 0xBB, 0xA5};
	xn297_crc = 1;
	xn297_scramble_enabled = 1;
	xn297_rf = XN297_NRF;
	set_addr(addr, 5);

	/* SGF22: request 12, telemetry is 3, address in the first two. */
	payload[0] = addr[2];
	payload[1] = addr[3];
	payload[2] = 0x00;
	one_frame(payload, 3, 12, 1);
	{
		struct canary c;
		emit(payload, 3);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 12);
		if (!(r == 3 && c.msg[0] == addr[2] && c.msg[1] == addr[3]))
			fail("SGF22 3-in-12");
		if (!tail_untouched(&c, 3))
			fail("SGF22 clobbered bytes past the 3-byte body");
	}

	/* REALACC WLV8TX: request 6, bind reply is 3. */
	payload[0] = 0xB3;
	payload[1] = 0x41;
	payload[2] = 0x42;
	one_frame(payload, 3, 6, 1);
	{
		struct canary c;
		emit(payload, 3);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 6);
		if (r != 3 || c.msg[0] != 0xB3)
			fail("REALACC 3-in-6");
	}
	payload[0] = 0xB5;
	one_frame(payload, 3, 6, 1);

	/* XERALL: request 10, accepts 10 or empty. */
	fill_pattern(payload, 10, 0x11);
	payload[0] = 0x11;
	one_frame(payload, 10, 10, 1);
	{
		struct canary c;
		emit(payload, 10);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 10);
		if (r != 10 || c.msg[0] != 0x11)
			fail("XERALL 10");
		/* pause-on-empty must not fire */
		if (r == 0)
			fail("XERALL 10 looked empty");
	}
	one_frame(payload, 0, 10, 1);
	{
		struct canary c;
		emit(payload, 0);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 10);
		if (r != 0)
			failf("XERALL empty", r, 0);
		if (!tail_untouched(&c, 0))
			fail("XERALL empty wrote payload bytes");
		/* dump: res++ of a real 0 becomes 1, a success */
		if ((uint8_t)(r + 1) == 0)
			fail("dump would hide a real empty payload");
	}
}

static void test_crc_fail_stores(void)
{
	uint8_t payload[16];
	struct canary fx, st;
	xn297_crc = 1;
	xn297_scramble_enabled = 1;
	xn297_rf = XN297_NRF;
	set_addr(ADDRS[2], 5);
	fill_pattern(payload, 16, 0x01);
	payload[0] = 0x01;
	payload[1] = 0x00;
	payload[2] = 0x98;
	payload[3] = 0x2C;
	emit(payload, 16);
	/* Flip the last CRC byte. The payload bytes themselves stay. */
	if (air_len < 1)
		fail("crc-fail frame empty");
	air[air_len - 1] ^= 0xFF;

	arm(&fx);
	arm(&st);
	uint8_t rfx = read_fixed(fx.msg, 16);
	uint8_t rst = read_stock(st.msg, 16);
	if (rfx != 255 || rst != 255)
		fail("fitting CRC failure must return 255");
	if (memcmp(fx.msg, payload, 16) != 0 || memcmp(st.msg, payload, 16) != 0)
		fail("OMP salvage bytes differ on a fitting CRC failure");
	if (memcmp(fx.msg, st.msg, MSG) != 0)
		fail("stock/fixed CRC-fail image differs");
	if (!tail_untouched(&fx, 16))
		fail("CRC-fail wrote past len");
	/* OMP else-branch: prefix 01 00 is visible because the store
	 * happens before the CRC result. That is a compatibility contract
	 * for frames whose PCF length fits, not an accident. */
	if (!(rfx != 16 && fx.msg[0] == 0x01 && fx.msg[1] == 0x00))
		fail("OMP would miss the salvage prefix");
}

static void test_oversize_stable(void)
{
	uint8_t payload[32];
	xn297_crc = 1;
	xn297_scramble_enabled = 1;
	xn297_rf = XN297_CC2500;
	set_addr(ADDRS[2], 5);

	/* Valid 9-byte frame, maximum 8. Return must not depend on the
	 * byte the copy never wrote. The first 8 payload bytes are inside
	 * the copied window and are stored; byte 8 of msg is not. */
	fill_pattern(payload, 9, 0x40);
	emit(payload, 9);
	for (int pass = 0; pass < 2; pass++) {
		struct canary c;
		arm(&c);
		/* Re-copy the air image; the reader does not modify it. */
		uint8_t r = read_fixed(c.msg, 8);
		uint8_t shmsg[MSG];
		struct canary sh;
		arm(&sh);
		uint8_t rs = read_shadow(sh.msg, 8);
		memcpy(shmsg, sh.msg, MSG);
		if (r != 255 || rs != 255)
			failf("9-in-8 return", r, 255);
		if (sh_bad)
			fail("9-in-8 shadow touched an uncopied byte");
		if (memcmp(c.msg, payload, 8) != 0)
			fail("9-in-8 dropped the in-window prefix");
		if (!tail_untouched(&c, 8))
			fail("9-in-8 wrote past the requested maximum");
		if (memcmp(c.msg, shmsg, MSG) != 0)
			fail("9-in-8 fixed/shadow");
		/* A second call with the same air image must match. Stack
		 * reuse would diverge if the CRC tail were consulted. */
		struct canary c2;
		arm(&c2);
		uint8_t r2 = read_fixed(c2.msg, 8);
		if (r2 != r || memcmp(c.msg, c2.msg, MSG) != 0)
			fail("9-in-8 is not stable across calls");
	}

	/* Same frame requested as 9 still succeeds. */
	one_frame(payload, 9, 9, 1);

	/* UDIRC: any return other than 255 is a bind hit. An oversize
	 * PCF must not be a hit. A real 15-byte frame must still be one.
	 * A real shorter frame is also a hit today; do not change that. */
	fill_pattern(payload, 15, 0x70);
	{
		struct canary c;
		emit(payload, 15);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 15);
		if (r == 255)
			fail("UDIRC lost a legal 15-byte frame");
	}
	{
		struct canary c;
		emit(payload, 14);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 15);
		if (r != 14)
			failf("UDIRC shorter frame", r, 14);
	}
	{
		struct canary c;
		emit(payload, 16);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 15);
		if (r != 255)
			fail("UDIRC oversize was treated as a bind hit");
		if (memcmp(c.msg, payload, 15) != 0)
			fail("UDIRC oversize dropped the in-window prefix");
		if (!tail_untouched(&c, 15))
			fail("UDIRC oversize wrote past 15");
	}

	/* XERALL must not treat oversize as the empty pause. */
	{
		struct canary c;
		fill_pattern(payload, 11, 0x11);
		emit(payload, 11);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 10);
		if (r == 0 || r != 255)
			failf("XERALL oversize pause", r, 255);
	}

	/* OMP: oversize whose in-window prefix is 01 00 still leaves that
	 * prefix for the salvage branch, and does not look like a full hit. */
	{
		struct canary c;
		fill_pattern(payload, 17, 0x01);
		payload[0] = 0x01;
		payload[1] = 0x00;
		emit(payload, 17);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 16);
		if (r == 16 || r != 255)
			fail("OMP oversize accepted");
		if (c.msg[0] != 0x01 || c.msg[1] != 0x00)
			fail("OMP oversize hid the received prefix");
		if (!tail_untouched(&c, 16))
			fail("OMP oversize wrote past 16");
	}
}

static void test_grid(void)
{
	uint8_t payload[40];
	int cells = 0;
	int shadow_bad = 0;

	for (int crc_on = 0; crc_on <= 1; crc_on++) {
		for (int scr = 0; scr <= 1; scr++) {
			xn297_crc = crc_on;
			xn297_scramble_enabled = scr;
			xn297_rf = (crc_on ? XN297_NRF : XN297_CC2500);
			set_addr(ADDRS[1], 4);
			int max_req = 32;
			for (int pcf = 0; pcf <= 32; pcf++) {
				if (pcf > 32)
					continue;
				fill_pattern(payload, pcf, (uint8_t)pcf);
				if (pcf <= (crc_on ? 28 : 30))
					emit(payload, (uint8_t)pcf);
				else {
					/* Still build the air image. The writer staging
					 * buffer is wider than the firmware's. */
					emit(payload, (uint8_t)pcf);
				}
				for (int req = 0; req <= max_req; req++) {
					struct canary fx, sh;
					arm(&fx);
					arm(&sh);
					int ask_before = radio_overflows;
					uint8_t rfx = read_fixed(fx.msg, (uint8_t)req);
					uint8_t rsh = read_shadow(sh.msg, (uint8_t)req);
					if (rfx != rsh || memcmp(fx.msg, sh.msg, MSG) != 0)
						fail("grid fixed/shadow");
					if (sh_bad)
						shadow_bad++;
					if (radio_overflows != ask_before)
						fail("grid overflowed the local buffer");
					if (!canary_edges(&fx))
						fail("grid canary");

					int fits = req <= (crc_on ? 28 : 30);
					if (!fits) {
						if (rfx != 255 || !tail_untouched(&fx, 0))
							fail("wide request was not rejected cleanly");
					} else if (pcf > 32) {
						if (rfx != 255 || !tail_untouched(&fx, 0))
							fail("pcf>32 wrote or returned a length");
					} else if (pcf > req) {
						if (rfx != 255)
							failf("oversize grid return", rfx, 255);
						if (pcf <= (crc_on ? 28 : 30) && memcmp(fx.msg, payload, (size_t)req) != 0)
							fail("oversize grid prefix");
						if (!tail_untouched(&fx, req))
							fail("oversize grid wrote past len");
					} else {
						/* pcf <= req, frame was generated at this pcf. */
						if (rfx != pcf)
							failf("grid legal return", rfx, pcf);
						if (pcf && memcmp(fx.msg, payload, (size_t)pcf) != 0)
							fail("grid legal payload");
						if (!tail_untouched(&fx, pcf))
							fail("grid legal wrote past pcf");
						if (!stock_oob((uint8_t)req, (uint8_t)pcf)) {
							struct canary st;
							arm(&st);
							uint8_t rst = read_stock(st.msg, (uint8_t)req);
							if (rst != rfx || memcmp(st.msg, fx.msg, MSG) != 0)
								fail("grid stock/fixed in-bounds mismatch");
						}
					}
					cells++;
				}
			}
		}
	}
	printf("grid cells %d shadow_bad %d\n", cells, shadow_bad);
	if (shadow_bad)
		fail("grid shadow saw an uncopied or out-of-buffer index");
}

static void test_boundaries(void)
{
	uint8_t payload[32];
	struct canary c;
	xn297_scramble_enabled = 1;
	xn297_rf = XN297_NRF;
	xn297_crc = 1;
	set_addr(ADDRS[0], 3);
	fill_pattern(payload, 28, 0x80);
	one_frame(payload, 28, 28, 1);
	emit(payload, 28);
	if (air_len != 32)
		failf("28-byte air length", air_len, 32);
	air[31] ^= 0xC0; /* top two bits are the last CRC fragment; the low six are unused */
	arm(&c);
	uint8_t r = read_fixed(c.msg, 28);
	if (r != 255)
		fail("boundary CRC flip was accepted");
	if (memcmp(c.msg, payload, 28) != 0)
		fail("boundary CRC flip dropped the payload");
	if (!tail_untouched(&c, 28))
		fail("boundary CRC flip wrote past 28");

	/* CRC off, 30-byte payload: highest index is buffer[31]. */
	xn297_crc = 0;
	xn297_rf = XN297_CC2500;
	fill_pattern(payload, 30, 0x90);
	one_frame(payload, 30, 30, 1);
	emit(payload, 30);
	if (air_len != 32)
		failf("30-byte CRC-off air length", air_len, 32);

	/* CRC on, zero length. CRC bytes are buffer[1..3], the whole copy. */
	xn297_crc = 1;
	xn297_rf = XN297_NRF;
	one_frame(payload, 0, 0, 1);
	emit(payload, 0);
	if (air_len != 4)
		failf("empty air length", air_len, 4);
	air[3] ^= 0xFF;
	arm(&c);
	r = read_fixed(c.msg, 0);
	if (r != 255)
		fail("empty CRC flip accepted");
	if (!tail_untouched(&c, 0))
		fail("empty CRC flip wrote");

	/* CRC off, zero length. */
	xn297_crc = 0;
	one_frame(payload, 0, 0, 1);
}

static void forge_pcf(uint8_t pcf_size)
{
	crc = 0xFFFF;
	XN297_scramble_init();
	for (uint8_t i = 0; i < xn297_addr_len; ++i)
		(void)XN297_crc_scramble(xn297_tx_addr[xn297_addr_len - i - 1]);
	memset(air, 0x00, sizeof air);
	air[0] = XN297_crc_scramble((uint8_t)(pcf_size << 1));
	air_len = 1; /* only the PCF is defined on air; the pipe supplies 0x00 after that */
}

static void test_malformed_and_asan(void)
{
	struct canary c;
	xn297_scramble_enabled = 1;
	xn297_crc = 1;
	xn297_rf = XN297_NRF;
	set_addr(ADDRS[2], 5);

	const uint8_t big[] = {33, 40, 63, 127};
	for (unsigned i = 0; i < sizeof big; i++) {
		forge_pcf(big[i]);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 16);
		struct canary sh;
		arm(&sh);
		uint8_t rs = read_shadow(sh.msg, 16);
		if (r != 255 || rs != 255 || sh_bad)
			fail("pcf>32 was not a clean rejection");
		if (!tail_untouched(&c, 0))
			fail("pcf>32 wrote the caller buffer");
		/* Stock has the same early return. In-bounds, no ASan. */
		struct canary st;
		arm(&st);
		uint8_t rst = read_stock(st.msg, 16);
		if (rst != 255 || memcmp(st.msg, c.msg, MSG) != 0)
			fail("pcf>32 stock/fixed diverge");
	}

	/* PCF 29..32 is inside the old >32 test and outside the array
	 * once the CRC bytes are indexed. Stock must abort. Fixed must not. */
	const uint8_t oob_pcf[] = {29, 30, 31, 32};
	for (unsigned i = 0; i < sizeof oob_pcf; i++) {
		forge_pcf(oob_pcf[i]);
		int st = child_stock_aborted(16);
		int fx = child_fixed(16);
		if (!st)
			failf("stock did not abort", oob_pcf[i], st);
		if (fx != 255)
			failf("fixed aborted or accepted", oob_pcf[i], fx);
		arm(&c);
		uint8_t r = read_fixed(c.msg, 16);
		uint8_t rs = read_shadow(c.msg, 16);
		(void)rs;
		if (r != 255 || sh_bad)
			fail("pcf 29..32 shadow");
		/* Prefix of a zero-filled pipe is defined. 16 bytes stored. */
		if (!tail_untouched(&c, 16))
			fail("pcf 29..32 wrote past len");
	}

	/* Request that cannot fit. Stock's receive copy is the overflow.
	 * Fixed clamps the SPI read to 32 and returns 255 without decoding. */
	for (int crc_on = 0; crc_on <= 1; crc_on++) {
		xn297_crc = crc_on;
		const uint8_t wides[] = {29, 31, 32, 40, 255};
		for (unsigned i = 0; i < sizeof wides; i++) {
			uint8_t req = wides[i];
			int too_wide = crc_on ? req > 28 : req > 30;
			if (!too_wide)
				continue;
			forge_pcf(1);
			int before = radio_overflows;
			arm(&c);
			uint8_t r = read_fixed(c.msg, req);
			if (r != 255 || !tail_untouched(&c, 0))
				fail("wide request not rejected");
			if (radio_ask != 32)
				failf("wide request SPI length", radio_ask, 32);
			if (radio_overflows != before)
				fail("wide request overflowed");
			int fx = child_fixed(req);
			if (fx != 255)
				failf("wide request child", req, fx);
			if (stock_copy_len(req) > 32) {
				if (!child_stock_aborted(req))
					failf("stock wide request did not abort", req, stock_copy_len(req));
			} else if (child_stock_aborted(req)) {
				failf("stock wide request aborted via uint8 wrap", req, stock_copy_len(req));
			}
		}
	}
	printf("asan stock-abort cases passed\n");
}

static void test_crc_off_uninit_dependency(void)
{
	/* CRC off, PCF 5, request 2. Stock returns 5 and msg[2] is a
	 * function of the uncopied byte. Fixed returns 255 and does not
	 * write msg[2]. Two explicit poison values, not stack garbage:
	 * the radio stub returns 0x00 only for bytes it was asked for,
	 * so the uncopied byte is whatever the stock buffer happens to
	 * contain. That is exactly the defect. The shadow is the proof
	 * for the fixed function; here we only check the fixed contract. */
	struct canary c;
	xn297_crc = 0;
	xn297_scramble_enabled = 0;
	xn297_rf = XN297_NRF;
	set_addr(ADDRS[1], 4);
	forge_pcf(5);
	arm(&c);
	uint8_t r = read_fixed(c.msg, 2);
	uint8_t rs = read_shadow(c.msg, 2);
	if (r != 255 || rs != 255 || sh_bad)
		fail("crc-off oversize");
	if (!tail_untouched(&c, 2))
		fail("crc-off oversize wrote past len");
	/* And a legal CRC-off short packet still returns its real size. */
	uint8_t payload[4] = {0x10, 0x20, 0x30, 0x00};
	one_frame(payload, 1, 4, 1);
	one_frame(payload, 3, 6, 1);
}

static int contains_fn_guards(const char *path)
{
	FILE *f = fopen(path, "r");
	char *buf;
	long n;
	const char *p;
	const char *end;
	if (!f)
		return 0;
	if (fseek(f, 0, SEEK_END) != 0) {
		fclose(f);
		return 0;
	}
	n = ftell(f);
	if (n < 0 || n > 2000000) {
		fclose(f);
		return 0;
	}
	rewind(f);
	buf = malloc((size_t)n + 1);
	if (!buf) {
		fclose(f);
		return 0;
	}
	if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
		free(buf);
		fclose(f);
		return 0;
	}
	buf[n] = 0;
	fclose(f);
	p = strstr(buf, "XN297_ReadEnhancedPayload");
	if (!p) {
		free(buf);
		return 0;
	}
	/* Second hit is the definition; the header has a declaration. */
	{
		const char *q = strstr(p + 1, "XN297_ReadEnhancedPayload");
		if (q)
			p = q;
	}
	end = strstr(p, "XN297_IsPacketSent");
	if (!end)
		end = buf + n;
	{
		char saved = buf[end - buf];
		buf[end - buf] = 0;
		int ok = strstr(p, "if(rx_len!=len)") && strstr(p, "if(pcf_size>32)") &&
			strstr(p, "if(n>len)") && strstr(p, "if(pcf_size>len)") &&
			strstr(p, "if(rx_len>28)") && strstr(p, "rx_len>30");
		buf[end - buf] = saved;
		free(buf);
		return ok != 0;
	}
}

static void test_source(const char *path)
{
	if (!contains_fn_guards(path))
		fail("production function is missing the length guards");
	else
		printf("source guards present in %s\n", path);
}

int main(int argc, char **argv)
{
	const char *src = argc > 1 ? argv[1] : "Multiprotocol/XN297_EMU.ino";
	printf("XN297 enhanced payload regression\n");
	test_source(src);
	test_roundtrip();
	test_short_callers();
	test_crc_fail_stores();
	test_oversize_stable();
	test_boundaries();
	test_crc_off_uninit_dependency();
	test_grid();
	test_malformed_and_asan();
	printf("radio_ask_max %d overflows %d nrf_reads %d cc_reads %d\n",
		radio_ask_max, radio_overflows, read_calls_nrf, read_calls_cc);
	if (read_calls_nrf == 0 || read_calls_cc == 0)
		fail("one transceiver path was never used");
	if (radio_ask_max != 32)
		failf("expected the clamp to request 32", radio_ask_max, 32);
	printf("failures %d\n", failures);
	return failures ? 1 : 0;
}
