#include "contiki.h"
#include "net/routing/routing.h"
#include "net/routing/rpl-classic/rpl.h"
#include "net/netstack.h"
#include "net/ipv6/simple-udp.h"
#include "sys/node-id.h"
#include "sys/ctimer.h"
#include "sys/log.h"
#include <string.h>
#include <stdint.h>
#include <inttypes.h>

#define LOG_MODULE "App"
#define LOG_LEVEL LOG_LEVEL_INFO

#define WITH_SERVER_REPLY   1
#define UDP_CLIENT_PORT     8765
#define UDP_SERVER_PORT     5678

#define EDGE_QUEUE_SIZE     4
#define EDGE_MAX_PAYLOAD    32
#define LOAD_CONGESTED_THR  200 /* ~78% CPU load */

typedef struct {
  uip_ipaddr_t sender;
  uint8_t data[EDGE_MAX_PAYLOAD];
  uint16_t len;
} edge_pkt_t;

static struct simple_udp_connection udp_conn;
static edge_pkt_t edge_queue[EDGE_QUEUE_SIZE];
static uint8_t q_head = 0, q_tail = 0, q_count = 0;
static uint8_t queue_busy = 0;
static struct ctimer queue_timer;
static uint8_t current_load = 25;

PROCESS(udp_server_process, "UDP server");
AUTOSTART_PROCESSES(&udp_server_process);
/*---------------------------------------------------------------------------*/
static uint32_t
now_ms(void)
{
  return (uint32_t)(((uint64_t)clock_time() * 1000ULL) / CLOCK_SECOND);
}
/*---------------------------------------------------------------------------*/
static clock_time_t
get_service_time(uint8_t load)
{
  if(load >= LOAD_CONGESTED_THR) {
    /* Saturated Edge Gateway: 1.2s per packet (~0.83 pkt/s) */
    return (CLOCK_SECOND * 12) / 10;
  }
  /* Normal Edge Gateway: 50ms per packet (20 pkt/s) */
  clock_time_t t = CLOCK_SECOND / 20;
  return t > 0 ? t : 1;
}
/*---------------------------------------------------------------------------*/
static void
process_queue_cb(void *ptr)
{
  if(q_count == 0) {
    queue_busy = 0;
    return;
  }

  edge_pkt_t pkt = edge_queue[q_head];
  q_head = (q_head + 1) % EDGE_QUEUE_SIZE;
  q_count--;

#if WITH_SERVER_REPLY
  simple_udp_sendto(&udp_conn, pkt.data, pkt.len, &pkt.sender);
#endif

  if(q_count > 0) {
    ctimer_set(&queue_timer, get_service_time(current_load), process_queue_cb, NULL);
  } else {
    queue_busy = 0;
  }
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
  if(q_count >= EDGE_QUEUE_SIZE) {
    LOG_INFO("METRICS,DROP,sink=%u,from=%u,load=%u,t=%" PRIu32 "\n",
             (unsigned)node_id, (unsigned)sender_addr->u8[15],
             (unsigned)current_load, now_ms());
    return;
  }

  uint16_t copy_len = datalen > EDGE_MAX_PAYLOAD ? EDGE_MAX_PAYLOAD : datalen;
  uip_ipaddr_copy(&edge_queue[q_tail].sender, sender_addr);
  memcpy(edge_queue[q_tail].data, data, copy_len);
  edge_queue[q_tail].len = copy_len;
  q_tail = (q_tail + 1) % EDGE_QUEUE_SIZE;
  q_count++;

  if(!queue_busy) {
    queue_busy = 1;
    ctimer_set(&queue_timer, get_service_time(current_load), process_queue_cb, NULL);
  }
}
/*---------------------------------------------------------------------------*/
static void
apply_load(uint8_t load)
{
  current_load = load;
  rpl_set_external_cpu_load(load);
  LOG_INFO("METRICS,LOAD,sink=%u,load=%u,t=%" PRIu32 "\n",
           (unsigned)node_id, (unsigned)load, now_ms());
}
/*---------------------------------------------------------------------------*/
PROCESS_THREAD(udp_server_process, ev, data)
{
  static struct etimer phase_timer;

  PROCESS_BEGIN();

  NETSTACK_ROUTING.root_start();
  simple_udp_register(&udp_conn, UDP_SERVER_PORT, NULL,
                      UDP_CLIENT_PORT, udp_rx_callback);

  /* Phase 1 (0s - 180s): Low Edge load on both Sinks */
  etimer_set(&phase_timer, 5 * CLOCK_SECOND);
  PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&phase_timer));
  apply_load(node_id == 1 ? 25 : 38);

  /* Phase 2 (180s - 420s): Sink 1 saturates (90% CPU), Sink 2 stays light */
  etimer_set(&phase_timer, 175 * CLOCK_SECOND);
  PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&phase_timer));
  if(node_id == 1) {
    apply_load(230);
  }

  /* Phase 3 (420s+): Sink 1 recovers (15% CPU) */
  etimer_set(&phase_timer, 240 * CLOCK_SECOND);
  PROCESS_WAIT_EVENT_UNTIL(etimer_expired(&phase_timer));
  if(node_id == 1) {
    apply_load(38);
  }

  PROCESS_END();
}
/*---------------------------------------------------------------------------*/
