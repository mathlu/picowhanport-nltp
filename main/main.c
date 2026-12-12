/*
 * Reads telegrams from an electricity meter's HAN port over UART, converts them to JSON and sends
 * each one to a receiver over NLTP/UDP via Wi-Fi. Reconnects to Wi-Fi when the link is lost.
 *
 * Onboard LED (driven by the Wi-Fi chip, so dark until that has started):
 *   3 quick flashes          booted. Repeating every few seconds: the board keeps resetting (e.g.
 *                            brown-out). About every WIFI_REBOOT_AFTER_MS: deliberate reboot, below.
 *   slow blink               connecting to Wi-Fi, or waiting to reconnect
 *   bursts of 2 flashes      Wi-Fi network (SSID) not found
 *   bursts of 3 flashes      wrong Wi-Fi password
 *   bursts of 4 flashes      Wi-Fi connect failed or timed out
 *   bursts of 5 flashes      joined the Wi-Fi network but got no IP address (DHCP)
 *   steady on                connected; flickers off when a transfer completes
 */
#include <stdbool.h>
#include <stdio.h>

#include "pico/stdlib.h"
#include "pico/cyw43_arch.h"
#include "pico/unique_id.h"
#include "hardware/uart.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "hardware/watchdog.h"
#include "lwip/udp.h"
#include "lwip/pbuf.h"

#include "nltp_core.h"
#include "byte_ring.h"
#include "han_framer.h"
#include "han_json.h"
#include "han_sample_telegram.h"
#include "status_led.h"
#include "wifi_monitor.h"

/* --- configuration ------------------------------------------------------- */

#define WIFI_CONNECT_TIMEOUT_MS 60000   /* give up on one connect attempt after this */
#define WIFI_REBOOT_AFTER_MS    (5u * 60u * 1000u)  /* reboot (and reset the Wi-Fi chip) when not
                                                       connected for this long */
#define WIFI_RETRY_DELAY_MS     5000    /* wait between attempts, and after losing the link */
#define LED_BLINK_MS            150     /* LED off-flicker when a transfer completes */
#define LED_CODE_NO_NETWORK     2       /* failure bursts, see the top of this file */
#define LED_CODE_BAD_PASSWORD   3
#define LED_CODE_CONNECT_FAILED 4
#define LED_CODE_NO_IP_ADDRESS  5

/*
 * HAN_LOOPBACK_TEST = 1: no meter needed. The sample telegram is written to GPIO0 (UART0 TX) every
 *                        HAN_LOOPBACK_INTERVAL_MS; jumper GPIO0 to GPIO1 (UART0 RX) to read it back.
 * HAN_LOOPBACK_TEST = 0: a real meter's HAN port on GPIO5 (UART1 RX). The HAN port is receive-only,
 *                        so no TX pin is configured.
 *
 * Each GPIO can only serve one UART instance (GPIO0/1 -> uart0, GPIO5 -> uart1), so the two modes
 * use different UARTs, not just different pins.
 */
#ifndef HAN_LOOPBACK_TEST
#define HAN_LOOPBACK_TEST 1
#endif
#define HAN_LOOPBACK_INTERVAL_MS 2000

#if HAN_LOOPBACK_TEST
#define HAN_UART        uart0
#define HAN_UART_IRQ    UART0_IRQ
#define HAN_TX_PIN      0
#define HAN_RX_PIN      1
#else
#define HAN_UART        uart1
#define HAN_UART_IRQ    UART1_IRQ
#define HAN_RX_PIN      5
#endif
#define HAN_BAUD_RATE   115200
#define HAN_DATA_BITS   8
#define HAN_STOP_BITS   1
#define HAN_PARITY      UART_PARITY_NONE

#define TELEGRAM_MAX_LEN 2048
#define JSON_MAX_LEN     4096   /* room for the readings plus the escaped raw telegram */

/*
 * Set to 1 to add the whole telegram as "raw_telegram" to the JSON, to see what the meter actually
 * sends. Roughly doubles the payload.
 */
#ifndef JSON_INCLUDE_RAW_TELEGRAM
#define JSON_INCLUDE_RAW_TELEGRAM 0
#endif

/*
 * "node_id" in the JSON (the receiver uses it in the MQTT topic). Define NODE_ID to name this
 * installation, e.g. #define NODE_ID "home". Without it: the Ident of a "/XXXZ\Ident" meter header if
 * the meter sends one, otherwise this Pico's unique board ID.
 */
/* #define NODE_ID "home" */
#define UART_RX_BUF_SIZE 2048

/*
 * Wi-Fi credentials and the NLTP receiver come from the local settings at the top of CMakeLists.txt
 * (copy CMakeLists.txt.example to create it): WIFI_SSID, WIFI_PSK, NLTP_PEER_IP, NLTP_PEER_PORT,
 * NLTP_LOCAL_PORT (the receiver sends NLTP ACKs back to this port) and NLTP_CONN_ID.
 */
#if !defined(WIFI_SSID) || !defined(WIFI_PSK) || !defined(NLTP_PEER_IP) || \
    !defined(NLTP_PEER_PORT) || !defined(NLTP_LOCAL_PORT) || !defined(NLTP_CONN_ID)
#error "Wi-Fi or NLTP settings missing: copy CMakeLists.txt.example to CMakeLists.txt and fill them in"
#endif
#define NLTP_MAX_KBPS   0       /* 0 = unpaced */
#define NLTP_FILE_NAME  "han.json"
#define NLTP_TRANSFER_TIMEOUT_MS 5000  /* cancel a transfer that has not completed by then */

/* --- state --------------------------------------------------------------- */

typedef struct {
    struct udp_pcb *pcb;
    ip_addr_t peer_ip;
    u16_t peer_port;
    nltp_endpoint_t *endpoint;
    uint8_t rx[NLTP_PKT_MAX + 64u];
    err_t send_error;           /* last error from udp_link_send, reported by the main loop */
} udp_link_t;

static volatile uint8_t uart_rx_storage[UART_RX_BUF_SIZE];
static byte_ring_t uart_rx;

static char telegram_buf[TELEGRAM_MAX_LEN];
static char json_buf[JSON_MAX_LEN];
static char board_id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];

static nltp_endpoint_t endpoint;
static udp_link_t link;
static bool transfer_in_progress;   /* a telegram was handed to NLTP and has not completed yet */
static uint32_t transfer_started_ms;

static wifi_monitor_t wifi;
static status_led_t led;
static bool led_level;

static uint32_t now_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

/* --- NLTP over UDP ------------------------------------------------------- */

static void udp_link_send(void *user, const uint8_t *data, size_t len) {
    udp_link_t *l = user;
    if (len > UINT16_MAX) {
        l->send_error = ERR_BUF;
        return;
    }

    struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, (u16_t)len, PBUF_RAM);
    if (!p) {
        l->send_error = ERR_MEM;
        return;
    }

    err_t err = pbuf_take(p, data, (u16_t)len);
    if (err == ERR_OK) {
        err = udp_sendto(l->pcb, p, &l->peer_ip, l->peer_port);
    }
    pbuf_free(p);
    if (err != ERR_OK) {
        l->send_error = err;
    }
}

static void udp_link_receive(void *arg, struct udp_pcb *pcb, struct pbuf *p,
                             const ip_addr_t *addr, u16_t port) {
    (void)pcb;
    udp_link_t *l = arg;
    if (!p) {
        return;
    }

    bool from_peer = ip_addr_cmp(addr, &l->peer_ip) && port == l->peer_port;
    if (from_peer && p->tot_len <= sizeof(l->rx)) {
        u16_t len = p->tot_len;
        if (pbuf_copy_partial(p, l->rx, len, 0) == len) {
            nltp_on_datagram(l->endpoint, l->rx, len);
        }
    }
    pbuf_free(p);
}

static uint32_t nltp_now_ms(void *user) {
    (void)user;
    return now_ms();
}

static bool nltp_link_open(void) {
    link.endpoint = &endpoint;
    link.peer_port = NLTP_PEER_PORT;
    link.send_error = ERR_OK;
    if (!ipaddr_aton(NLTP_PEER_IP, &link.peer_ip)) {
        printf("Invalid peer IP address: %s\n", NLTP_PEER_IP);
        return false;
    }

    link.pcb = udp_new_ip_type(IPADDR_TYPE_V4);
    if (!link.pcb) {
        printf("Failed to allocate UDP PCB.\n");
        return false;
    }

    err_t err = udp_bind(link.pcb, IP_ADDR_ANY, NLTP_LOCAL_PORT);
    if (err != ERR_OK) {
        printf("Failed to bind UDP PCB: %d\n", err);
        udp_remove(link.pcb);
        return false;
    }
    udp_recv(link.pcb, udp_link_receive, &link);

    nltp_init(&endpoint, NLTP_CONN_ID, NLTP_MAX_KBPS, udp_link_send, nltp_now_ms, &link);
    return true;
}

/*
 * NLTP has no cancel call, so this re-initialises the endpoint. The stream id counter is carried over:
 * nltp_init restarts it at 1, and the receiver could take a reused id for a stream it already has.
 */
static void nltp_cancel_transfer(void) {
    uint32_t next_stream_id = endpoint.next_stream_id;
    nltp_init(&endpoint, NLTP_CONN_ID, NLTP_MAX_KBPS, udp_link_send, nltp_now_ms, &link);
    endpoint.next_stream_id = next_stream_id;
}

/* --- Wi-Fi and status LED -------------------------------------------------- */

static bool wifi_init(void) {
    if (cyw43_arch_init_with_country(CYW43_COUNTRY_SWEDEN)) {
        printf("Failed to initialize hardware.\n");
        return false;
    }
    cyw43_arch_enable_sta_mode();    /* uses the SDK's power saving, CYW43_PERFORMANCE_PM */

    led_level = false;
    cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, led_level);
    status_led_init(&led, now_ms(), LED_BLINK_MS);
    wifi_monitor_init(&wifi, now_ms(), WIFI_CONNECT_TIMEOUT_MS, WIFI_RETRY_DELAY_MS);
    return true;
}

static wifi_link_t wifi_link_from_status(int status) {
    if (status == CYW43_LINK_UP) {
        return WIFI_LINK_UP;
    }
    if (status == CYW43_LINK_JOIN || status == CYW43_LINK_NOIP) {
        return WIFI_LINK_JOINING;
    }
    if (status < 0) {
        return WIFI_LINK_FAILED;    /* CYW43_LINK_FAIL, _NONET or _BADAUTH */
    }
    return WIFI_LINK_DOWN;
}

/* Keeps the Wi-Fi connection up; call every main-loop iteration. */
static void wifi_service(void) {
    uint32_t now = now_ms();

    /* Like a power cycle: also restarts the Wi-Fi chip, in case it is stuck. */
    if (wifi_monitor_offline_ms(&wifi, now) >= WIFI_REBOOT_AFTER_MS) {
        printf("No Wi-Fi connection for %u s; rebooting.\n", WIFI_REBOOT_AFTER_MS / 1000u);
        stdio_flush();
        watchdog_reboot(0, 0, 0);
        while (true) {
            tight_loop_contents();
        }
    }
    wifi_state_t before = wifi.state;
    int status = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);

    if (wifi_monitor_update(&wifi, now, wifi_link_from_status(status))) {
        printf("Connecting to Wi-Fi...\n");
        if (cyw43_arch_wifi_connect_async(WIFI_SSID, WIFI_PSK, CYW43_AUTH_WPA2_MIXED_PSK) != 0) {
            printf("Failed to start Wi-Fi connect.\n");
            wifi_monitor_connect_failed(&wifi, now);
            status_led_set_failed(&led, now, LED_CODE_CONNECT_FAILED);
            return;
        }
    }

    if (wifi.state == before) {
        return;
    }
    switch (wifi.state) {
        case WIFI_UP:
            printf("Connected.\n");
            printf("IP: %s\n", ip4addr_ntoa(netif_ip_addr4(netif_default)));
            printf("Mask: %s\n", ip4addr_ntoa(netif_ip_netmask4(netif_default)));
            printf("Gateway: %s\n", ip4addr_ntoa(netif_ip_gw4(netif_default)));
            status_led_set_connected(&led, now);
            break;

        case WIFI_CONNECTING:
            status_led_set_connecting(&led, now);
            break;

        case WIFI_DOWN:
            if (before == WIFI_UP) {
                printf("Wi-Fi connection lost.\n");
                status_led_set_connecting(&led, now);   /* reconnects after the retry delay */
            } else if (status == CYW43_LINK_NONET) {
                printf("Wi-Fi network not found; retrying in %d ms.\n", WIFI_RETRY_DELAY_MS);
                status_led_set_failed(&led, now, LED_CODE_NO_NETWORK);
            } else if (status == CYW43_LINK_NOIP) {
                printf("Joined Wi-Fi but got no IP address (DHCP); retrying in %d ms.\n",
                       WIFI_RETRY_DELAY_MS);
                status_led_set_failed(&led, now, LED_CODE_NO_IP_ADDRESS);
            } else if (status == CYW43_LINK_BADAUTH) {
                printf("Wi-Fi password rejected; retrying in %d ms.\n", WIFI_RETRY_DELAY_MS);
                status_led_set_failed(&led, now, LED_CODE_BAD_PASSWORD);
            } else {
                printf("Wi-Fi connect failed (status %d); retrying in %d ms.\n",
                       status, WIFI_RETRY_DELAY_MS);
                status_led_set_failed(&led, now, LED_CODE_CONNECT_FAILED);
            }
            break;
    }
}

static void led_service(void) {
    bool level = status_led_level(&led, now_ms());
    if (level != led_level) {   /* the LED sits on the Wi-Fi chip: only write changes */
        led_level = level;
        cyw43_arch_gpio_put(CYW43_WL_GPIO_LED_PIN, level);
    }
}

/* --- HAN UART -------------------------------------------------------------- */

static void on_han_uart_rx(void) {
    while (uart_is_readable(HAN_UART)) {
        byte_ring_put(&uart_rx, (uint8_t)uart_getc(HAN_UART));   /* drops the byte if full */
    }
}

static void han_uart_init(void) {
    byte_ring_init(&uart_rx, uart_rx_storage, UART_RX_BUF_SIZE);

    uart_init(HAN_UART, HAN_BAUD_RATE);

    /* The HAN port signal is inverted. */
    gpio_set_function(HAN_RX_PIN, UART_FUNCSEL_NUM(HAN_UART, HAN_RX_PIN));
    gpio_set_inover(HAN_RX_PIN, GPIO_OVERRIDE_INVERT);
#if HAN_LOOPBACK_TEST
    /* Inverted too, so the loopback signal looks like a real HAN port. */
    gpio_set_function(HAN_TX_PIN, UART_FUNCSEL_NUM(HAN_UART, HAN_TX_PIN));
    gpio_set_outover(HAN_TX_PIN, GPIO_OVERRIDE_INVERT);
#endif

    uart_set_hw_flow(HAN_UART, false, false);
    uart_set_format(HAN_UART, HAN_DATA_BITS, HAN_STOP_BITS, HAN_PARITY);

    irq_set_exclusive_handler(HAN_UART_IRQ, on_han_uart_rx);
    irq_set_enabled(HAN_UART_IRQ, true);
    uart_set_irq_enables(HAN_UART, true, false);
}

static bool take_uart_overflow(void) {
    uint32_t irq_state = save_and_disable_interrupts();
    bool overflowed = uart_rx.overflow;
    uart_rx.overflow = false;
    restore_interrupts(irq_state);
    return overflowed;
}

/* --- telegram handling ----------------------------------------------------- */

static void publish_telegram(const char *telegram) {
    if (!wifi_monitor_is_up(&wifi)) {
        printf("Wi-Fi not connected; dropping received message.\n");
        return;
    }
    if (!nltp_tx_idle(&endpoint)) {
        printf("NLTP transfer still active; dropping received message.\n");
        return;
    }

    han_json_options_t options = {
#ifdef NODE_ID
        .node_id = NODE_ID,
#endif
        .fallback_node_id = board_id,
        .include_raw = JSON_INCLUDE_RAW_TELEGRAM,
    };
    size_t json_len;
    bool formatted = han_telegram_to_json(telegram, &options, json_buf, sizeof(json_buf), &json_len);
    if (!formatted && options.include_raw) {
        printf("Raw telegram does not fit in the JSON; sending the readings only.\n");
        options.include_raw = false;
        formatted = han_telegram_to_json(telegram, &options, json_buf, sizeof(json_buf), &json_len);
    }
    if (!formatted) {
        printf("Failed to format received message as JSON.\n");
        return;
    }
    printf("%s\n", json_buf);

    if (nltp_send_buffer(&endpoint, (const uint8_t *)json_buf, (uint32_t)json_len,
                         NLTP_FILE_NAME) == 0) {
        printf("Failed to start NLTP transfer.\n");
        return;
    }
    transfer_in_progress = true;
    transfer_started_ms = now_ms();
}

/*
 * Blinks the LED once when the transfer started by publish_telegram completes, and cancels it if it
 * has not completed within NLTP_TRANSFER_TIMEOUT_MS (receiver gone, Wi-Fi lost mid-transfer, ...),
 * so later telegrams are not dropped forever.
 */
static void service_transfer(void) {
    if (!transfer_in_progress) {
        return;
    }

    uint32_t now = now_ms();
    if (nltp_tx_done(&endpoint)) {
        transfer_in_progress = false;
        if (!nltp_tx_verified(&endpoint)) {
            printf("NLTP transfer completed, but the receiver reported a checksum mismatch.\n");
        }
        status_led_blink(&led, now);
    } else if (now - transfer_started_ms >= NLTP_TRANSFER_TIMEOUT_MS) {
        transfer_in_progress = false;
        printf("NLTP transfer not completed after %d ms; cancelling.\n", NLTP_TRANSFER_TIMEOUT_MS);
        nltp_cancel_transfer();
    }
}

static void process_uart_input(han_framer_t *framer) {
    uint8_t ch;
    while (byte_ring_get(&uart_rx, &ch)) {
        if (take_uart_overflow()) {
            printf("UART receive overflow; dropping telegram.\n");
            han_framer_discard(framer);
        }

        switch (han_framer_push(framer, (char)ch)) {
            case HAN_FRAMER_COMPLETE:
                publish_telegram(han_framer_telegram(framer));
                break;
            case HAN_FRAMER_TOO_LONG:
                printf("Warning: message exceeded %d bytes, dropping\n", TELEGRAM_MAX_LEN - 1);
                break;
            case HAN_FRAMER_PENDING:
                break;
        }
    }
}

int main(void) {
    stdio_init_all();
    pico_get_unique_board_id_string(board_id, sizeof(board_id));

    if (!wifi_init()) {
        return 1;
    }
    if (!nltp_link_open()) {
        cyw43_arch_deinit();
        return 1;
    }
    han_uart_init();

    han_framer_t framer;
    han_framer_init(&framer, telegram_buf, sizeof(telegram_buf));

#if HAN_LOOPBACK_TEST
    absolute_time_t next_loopback = get_absolute_time();
#endif

    while (true) {
        cyw43_arch_poll();
        wifi_service();
        nltp_poll(&endpoint);

        if (link.send_error != ERR_OK) {
            /* Sends fail while the link is down; only report them when it is supposed to work. */
            if (wifi_monitor_is_up(&wifi)) {
                printf("NLTP UDP send failed: %d\n", link.send_error);
            }
            link.send_error = ERR_OK;
        }

        process_uart_input(&framer);
        service_transfer();
        led_service();

#if HAN_LOOPBACK_TEST
        if (time_reached(next_loopback)) {
            uart_puts(HAN_UART, HAN_SAMPLE_TELEGRAM);
            next_loopback = delayed_by_ms(next_loopback, HAN_LOOPBACK_INTERVAL_MS);
        }
#endif
    }
}
