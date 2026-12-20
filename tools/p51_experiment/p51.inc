// Experimental SGF22 subtype 6. Included only in an isolated V13 sketch.
// Deadlines are relative to the slot, never to ACK arrival.
namespace p51 {
enum Stage { Acquire, Tail, Confirm, Control, Stopped };
enum Step { Send, Wait, Listen };
static Stage stage;
static Step step;
static uint8_t remaining;
static volatile uint8_t confirmations; // inspection only, not a link verdict
static uint16_t elapsed, period;
static const uint16_t bind_us = 15917;
static const uint8_t bind_addr[5] = {0xc7,0x95,0x3c,0xbb,0xa5};

static void init()
{
    F35_initialize_identity();
    SGF22_RF_init();
    step = Send;
    remaining = confirmations = 0;
    if (IS_BIND_IN_PROGRESS) {
        stage = Acquire;
        bind_counter = 0xffff;
        XN297_SetRXAddr(bind_addr, 0);
    } else {
        stage = Control;
        F35_start_flight();
    }
}

static uint16_t tick()
{
    if (stage == Stopped) return bind_us;
    if (stage != Control && bind_counter != 0xffff) {
        // An operator cancellation cannot count as a successful handshake.
        XN297_SetTxRxMode(TXRX_OFF);
        stage = Stopped;
        BIND_DONE;
        return bind_us;
    }
    if (step == Send) {
        if (stage == Control) {
            period = (packet_count & 1) ? 3987 : 3973;
            #ifdef SGF22_HUB_TELEMETRY
            F35_telem_tick();
            #endif
            if (!(packet_count & 1))
                XN297_RFChannel(hopping_frequency[(packet_count >> 1) & 3]);
            F35_build_control_packet();
            // Lowest observed P51 throttle code is 01 in both sessions.
            if (!packet[1]) packet[1] = 1;
            XN297_SetPower();
            XN297_SetTxRxMode(TX_EN);
            XN297_WriteEnhancedPayload(packet, SGF22_F35_PAYLOAD_SIZE, 0);
            if (++packet_count == 120) packet_count = 0;
            elapsed = F35_FLIGHT_FIRST_POLL_US;
        } else {
            period = bind_us;
            F35_send_bind(stage == Confirm ? 0xa1 : 0xa0);
            elapsed = F35_FIRST_POLL_US;
        }
        step = Wait;
        return elapsed;
    }
    if (step == Wait) {
        if (!XN297_IsPacketSent()) {
            if (elapsed < F35_TX_TIMEOUT_US) {
                uint16_t d = stage == Control ? F35_FLIGHT_POLL_US : F35_POLL_US;
                if (elapsed + d > F35_TX_TIMEOUT_US) d = F35_TX_TIMEOUT_US - elapsed;
                elapsed += d;
                return d;
            }
            XN297_SetTxRxMode(TXRX_OFF);
            if (stage != Control) {
                stage = Acquire;
                remaining = confirmations = 0;
                XN297_SetRXAddr(bind_addr, 0);
            }
            step = Send;
            return period - elapsed;
        }
        XN297_SetTxRxMode(RX_EN);
        elapsed += F35_RX_WINDOW_US;
        step = Listen;
        return F35_RX_WINDOW_US;
    }
    uint8_t len = 255;
    if (XN297_IsRX())
        len = P51_read(packet_in, stage == Confirm ? 6 : stage == Control ? 1 : 0);
    XN297_SetTxRxMode(TXRX_OFF);
    if (stage == Acquire && len == 0) {
        stage = Tail;
        remaining = 2;
    } else if (stage == Tail && --remaining == 0) {
        stage = Confirm;
        remaining = SGF22_F35_A1_COUNT; // retain 14 opportunities, stock total unknown
        XN297_SetRXAddr(bind_addr, 6);
    } else if (stage == Confirm) {
        // Retain evidence, never infer that either response is mandatory.
        if (len == 6 && (packet_in[0] == 0x50 || packet_in[0] == 0x51)
            && !packet_in[1] && !packet_in[2] && !memcmp(packet_in+3,rx_tx_addr+1,3))
            confirmations |= packet_in[0] == 0x50 ? 1 : 2;
        if (--remaining == 0) {
            stage = Control;
            bind_counter = 0;
            F35_start_flight();
        }
    }
    #ifdef SGF22_HUB_TELEMETRY
    else if (stage == Control && len == 1) F35_telem_decode(packet_in[0]);
    #endif
    step = Send;
    return period - elapsed;
}
}
