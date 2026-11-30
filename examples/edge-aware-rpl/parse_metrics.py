import re
import sys
from collections import defaultdict

log_path = sys.argv[1] if len(sys.argv) > 1 else "COOJA.testlog"

phases = [
    ("Phase 1 (0-180s Normal)",     0,      180000),
    ("Phase 2 (180-420s Overload)", 180000, 420000),
    ("Phase 3 (420-600s Recovery)", 420000, 600000),
]

def get_phase(t_ms):
    for i, (_, lo, hi) in enumerate(phases):
        if lo <= t_ms < hi:
            return i
    return len(phases) - 1

tx = defaultdict(int)
rx = defaultdict(int)
rtts = defaultdict(list)
tx_by_sink = defaultdict(lambda: defaultdict(int))
drops = defaultdict(int)
dios = defaultdict(int)

with open(log_path, errors="ignore") as f:
    for line in f:
        if "Sending a multicast-DIO" in line or "Sending a unicast-DIO" in line:
            m_t = re.match(r"^\s*(\d+)\s+", line)
            if m_t:
                dios[get_phase(int(m_t.group(1)) // 1000)] += 1
            continue
        if "METRICS," not in line:
            continue
        kv = dict(re.findall(r"(\w+)=(\d+)", line))
        if "t" not in kv:
            continue
        ph = get_phase(int(kv["t"]))
        if "METRICS,TX," in line:
            tx[ph] += 1
            tx_by_sink[ph][int(kv["sink"])] += 1
        elif "METRICS,RX," in line:
            tx_ph = get_phase(int(kv["t"]) - int(kv["rtt_ms"])); rx[tx_ph] += 1
            rtts[tx_ph].append(int(kv["rtt_ms"]))
        elif "METRICS,DROP," in line:
            drops[ph] += 1

print(f"\n=== Results for {log_path} ===")
for i, (name, _, _) in enumerate(phases):
    pdr = (100.0 * rx[i] / tx[i]) if tx[i] else 0.0
    avg_rtt = (sum(rtts[i]) / len(rtts[i])) if rtts[i] else 0.0
    s1 = tx_by_sink[i][1]
    s2 = tx_by_sink[i][2]
    print(f"\n{name}:")
    print(f"  TX: {tx[i]:4d} | RX: {rx[i]:4d} | PDR: {pdr:5.1f}% | Drops: {drops[i]:3d}")
    print(f"  Avg RTT: {avg_rtt:6.1f} ms | Sink 1 TX: {s1:4d} | Sink 2 TX: {s2:4d} | DIOs: {dios[i]}")
