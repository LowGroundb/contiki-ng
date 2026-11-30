import copy
import xml.etree.ElementTree as ET

tree = ET.parse("baseline.csc")
root = tree.getroot()
sim = root.find("simulation")

sim.find("title").text = "Edge-Aware RPL Two-Sink Evaluation"

# Identify server and client motetype IDs from baseline.csc
server_mtype = client_mtype = None
for mt in sim.findall("motetype"):
    src = mt.find("source").text or ""
    ident = mt.find("identifier").text.strip()
    if "udp-server.c" in src:
        server_mtype = ident
    elif "udp-client.c" in src:
        client_mtype = ident

assert server_mtype and client_mtype, "Could not find udp-server/udp-client motetypes"

# Grab one template <mote> of each type
server_tpl = client_tpl = None
for m in list(sim.findall("mote")):
    mid = m.find("motetype_identifier").text.strip()
    if mid == server_mtype and server_tpl is None:
        server_tpl = copy.deepcopy(m)
    elif mid == client_mtype and client_tpl is None:
        client_tpl = copy.deepcopy(m)
    sim.remove(m)

def make_mote(tpl, mote_id, x, y):
    m = copy.deepcopy(tpl)
    for ic in m.findall("interface_config"):
        if ic.find("x") is not None:
            ic.find("x").text = str(float(x))
            ic.find("y").text = str(float(y))
            ic.find("z").text = "0.0"
        if ic.find("id") is not None:
            ic.find("id").text = str(mote_id)
    return m

# Add 2 Edge Gateways (Sinks)
sim.append(make_mote(server_tpl, 1, 20, 50))
sim.append(make_mote(server_tpl, 2, 100, 50))

# Add 20 Sensor Clients in a 5x4 grid between Sink 1 and Sink 2
mote_id = 3
for x in [30, 45, 60, 75, 90]:
    for y in [25, 42, 58, 75]:
        sim.append(make_mote(client_tpl, mote_id, x, y))
        mote_id += 1

# Remove any existing ScriptRunner plugin and attach a 600s logger
for p in list(root.findall("plugin")):
    if p.text and "ScriptRunner" in p.text:
        root.remove(p)

plugin = ET.SubElement(root, "plugin")
plugin.text = "\n    org.contikios.cooja.plugins.ScriptRunner\n    "
cfg = ET.SubElement(plugin, "plugin_config")
script = ET.SubElement(cfg, "script")
script.text = """
TIMEOUT(600000, log.testOK());
while (true) {
  log.log(time + " ID:" + id + " " + msg + "\\n");
  YIELD();
}
"""
active = ET.SubElement(cfg, "active")
active.text = "true"

tree.write("two-sinks.csc", encoding="UTF-8", xml_declaration=True)
print(f"Generated two-sinks.csc with 2 sinks and {mote_id - 3} clients.")
