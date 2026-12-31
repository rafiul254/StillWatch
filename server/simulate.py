"""Send signed DEMO readings without hardware: python simulate.py sw-01 KEY"""
import json, sys, time, urllib.request
from app import sign

node, key = sys.argv[1], sys.argv[2]
url = sys.argv[3] if len(sys.argv) > 3 else "http://127.0.0.1:5000/api/data"
prev = "0"
for i, (risk, hours, tier, event, conf) in enumerate([
        (0, 0, "NORMAL", "", 0), (48, 10, "NORMAL", "", 0), (72, 70, "HABITAT", "", 0),
        (80, 90, "CONFIRMED", "", .93), (0, 0, "NORMAL", "VERIFIED", 0)]):
    body = json.dumps({"node_id": node, "seq": i, "ts": int(time.time()), "lat": 23.81, "lon": 90.41,
                       "water": risk > 0, "standing_h": hours, "habitat_risk": risk, "tier": tier,
                       "event": event, "vector_conf": conf, "vector_rate_f": 2 if conf else 0,
                       "demo": True}).encode()
    h = sign(key, prev, body)
    req = urllib.request.Request(url, body, {"Content-Type": "application/json", "X-Node-ID": node,
                                 "X-API-Key": key, "X-Prev-Hash": prev, "X-Hash": h})
    print(tier, event, urllib.request.urlopen(req).status)
    prev = h
    time.sleep(3)
