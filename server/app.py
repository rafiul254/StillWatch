"""StillWatch server: receives node readings and serves the risk-map dashboard.

Run:
    pip install -r requirements.txt
    set STILLWATCH_API_KEY=your-key        (Windows)
    export STILLWATCH_API_KEY=your-key     (macOS / Linux)
    python app.py
Then open http://localhost:5000
"""
import hmac
import os
import re
import time
from collections import defaultdict, deque

from flask import Flask, abort, jsonify, request, send_from_directory

API_KEY = os.environ.get("STILLWATCH_API_KEY", "change-this-long-random-key")
SHOW_SIMULATED = os.environ.get("STILLWATCH_SIM", "1") == "1"
OFFLINE_AFTER_S = 45
HISTORY_LEN = 720
MAX_NODES = 50
NODE_RE = re.compile(r"^[A-Za-z0-9_-]{1,32}$")
LEVELS = {"LOW", "MEDIUM", "HIGH"}

app = Flask(__name__)
app.config["MAX_CONTENT_LENGTH"] = 4096  # readings are tiny; reject anything larger

nodes = {}
history = defaultdict(lambda: deque(maxlen=HISTORY_LEN))

SIMULATED = [
    {"node_id": "sim-ward-a", "lat": 23.7806, "lon": 90.4193, "depth_cm": 6.5, "temp_c": 29.0,
     "hum_pct": 78.0, "water": True, "standing_h": 70.0, "risk": 82.0, "level": "HIGH"},
    {"node_id": "sim-ward-b", "lat": 23.7461, "lon": 90.3742, "depth_cm": 3.0, "temp_c": 27.5,
     "hum_pct": 66.0, "water": True, "standing_h": 20.0, "risk": 52.0, "level": "MEDIUM"},
    {"node_id": "sim-ward-c", "lat": 23.8223, "lon": 90.3654, "depth_cm": 0.0, "temp_c": 31.0,
     "hum_pct": 58.0, "water": False, "standing_h": 0.0, "risk": 0.0, "level": "LOW"},
]


def num(data, key, lo, hi, required=False):
    """Return a validated float, None if optional and missing, or abort with 400."""
    value = data.get(key)
    if value is None:
        if required:
            abort(400)
        return None
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        abort(400)
    if not lo <= value <= hi:  # also rejects NaN
        abort(400)
    return float(value)


@app.get("/")
def dashboard():
    return send_from_directory(os.path.join(app.root_path, "templates"), "index.html")


@app.post("/api/data")
def ingest():
    key = request.headers.get("X-API-Key", "")
    if not hmac.compare_digest(key.encode(), API_KEY.encode()):
        abort(401)

    data = request.get_json(silent=True)
    if not isinstance(data, dict):
        abort(400)

    node_id = data.get("node_id")
    if not isinstance(node_id, str) or not NODE_RE.match(node_id):
        abort(400)
    if node_id not in nodes and len(nodes) >= MAX_NODES:
        abort(429)
    if data.get("level") not in LEVELS or not isinstance(data.get("water"), bool):
        abort(400)

    now = time.time()
    record = {
        "node_id": node_id,
        "lat": num(data, "lat", -90, 90, True),
        "lon": num(data, "lon", -180, 180, True),
        "depth_cm": num(data, "depth_cm", 0, 500),
        "temp_c": num(data, "temp_c", -40, 85),
        "hum_pct": num(data, "hum_pct", 0, 100),
        "standing_h": num(data, "standing_h", 0, 100000, True),
        "risk": num(data, "risk", 0, 100, True),
        "water": data["water"],
        "level": data["level"],
        "demo": bool(data.get("demo", False)),
        "simulated": False,
        "updated": now,
    }
    nodes[node_id] = record
    history[node_id].append({"t": now, "risk": record["risk"]})
    return jsonify(ok=True)


@app.get("/api/nodes")
def list_nodes():
    now = time.time()
    out = []
    for rec in nodes.values():
        age = now - rec["updated"]
        out.append({**rec, "age_s": round(age, 1), "online": age < OFFLINE_AFTER_S})
    if SHOW_SIMULATED:
        for rec in SIMULATED:
            out.append({**rec, "demo": False, "simulated": True, "updated": now,
                        "age_s": 0, "online": True})
    return jsonify(out)


@app.get("/api/history/<node_id>")
def node_history(node_id):
    if not NODE_RE.match(node_id):
        abort(400)
    return jsonify(list(history.get(node_id, [])))


if __name__ == "__main__":
    if API_KEY == "change-this-long-random-key":
        print("WARNING: using the default API key. Set STILLWATCH_API_KEY before the demo.")
    app.run(host="0.0.0.0", port=5000)
