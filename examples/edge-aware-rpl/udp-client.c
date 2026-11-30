#include "contiki.h"
#include "net/routing/routing.h"
#include "random.h"
#include "net/netstack.h"
#include "net/ipv6/simple-udp.h"
#include "sys/node-id.h"
#include "sys/log.h"
#include <stdint.h>
#include <inttypes.h>
#include <string.h>

#define LOG_MODULE "App"
#define LOG_LEVEL LOG_LEVEL_INFO

#define UDP_CLIENT_PORT  8765
#define UDP_SERVER_PORT  5678
#define SEND_INTERVAL    (10 * CLOCK_SECOND)

typedef struct {
  uint32_t seq;
  uint32_t tx_ms;
} app_pkt_t;

static struct simple_udp_connection udp_conn;
static uint32_t rx_count = 0;

PROCESS(udp_client_process, "UDP client");
AUTOSTART_PROCESSES(&udp_client_process);
/*---------------------------------------------------------------------------*/
static uint32_t
now_ms(void)
{
  return (uint32_t)(((uint64_t)clock_time() * 1000ULL) / CLOCK_SECOND);
}
/*---------------------------------------------------------------------------*/
static void
udp_rx_callback(struct simple_udp_connection *c,
                const uip_ipaddr_t *sender_addr,
                uint16_t sender_port,
                const uip_ipaddr_t *receiver_addr,
                uint16_t receiver_port,
                const uint8_t *data,
                uint16_t datalen)
{
  if(datalen >= sizeof(app_pkt_t)) {
    app_pkt_t pkt;
    memcpy(&pkt, data, sizeof(app_pkt_t));
    uint32_t t_now = now_ms();
    uint32_t rtt = t_now - pkt.tx_ms;
    rx_count++;
    LOG_INFO("METRICS,RX,node=%u,seq=%" PRIu32 ",sink=%u,rtt_ms=%" PRIu32 ",t=%" PRIu32 "\n",
             (unsigned)node_id, pkt.seq, (unsigned)sender_addr->u8[15], rtt, t_now);
  }
}
/*---------------------------------------------------------------------------*/
PROCESS_THREAD(udp_client_process, ev, data)
{
  static struct etimer periodic_timer;
  uip_ipaddr_t dest_ipaddr;
  static uint32_t tx_count = 0;
  static uint32_t missed_tx_count = 0;

  PROCESS_BEGIN();

  simple_udp_register(&udp_conn, UDP_CLIENT_PORT, NULL,
                      UDP_SERVER_PORT, udp_rx_callback);

  etimer_set(&periodic_timer, random_rand() % SEND_INTERVAL);
  while(1) {
    PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&periodic_timer));

    if(NETSTACK_ROUTING.node_is_reachable() &&
       NETSTACK_ROUTING.get_root_ipaddr(&dest_ipaddr)) {
      app_pkt_t pkt;
      pkt.seq = tx_count;
      pkt.tx_ms = now_ms();

      LOG_INFO("METRICS,TX,node=%u,seq=%" PRIu32 ",sink=%u,t=%" PRIu32 "\n",
               (unsigned)node_id, pkt.seq, (unsigned)dest_ipaddr.u8[15], pkt.tx_ms);

      simple_udp_sendto(&udp_conn, &pkt, sizeof(pkt), &dest_ipaddr);
      tx_count++;
    } else if(tx_count > 0) {
      missed_tx_count++;
    }

    etimer_set(&periodic_timer, SEND_INTERVAL
               - CLOCK_SECOND + (random_rand() % (2 * CLOCK_SECOND)));
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
