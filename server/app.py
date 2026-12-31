"""StillWatch 2.0 server. See README.md for environment variables."""
import hashlib, hmac, json, os, re, sqlite3, threading, time, urllib.parse, urllib.request

from flask import Flask, abort, jsonify, request, send_from_directory

# "sw-01:key1,sw-02:key2"
NODE_KEYS = dict(p.split(":", 1) for p in os.environ.get("STILLWATCH_NODE_KEYS", "").split(",") if ":" in p)
ADMIN_KEY = os.environ.get("STILLWATCH_ADMIN_KEY", "")
DB_PATH = os.environ.get("STILLWATCH_DB", "stillwatch.db")
TIERS = {"NORMAL": 0, "HABITAT": 1, "CONFIRMED": 2}
EVENTS = {"", "TAMPER", "VERIFIED"}
NODE_RE = re.compile(r"^[A-Za-z0-9_-]{1,32}$")
app = Flask(__name__)
app.config["MAX_CONTENT_LENGTH"] = 4096
_sent, _weather = {}, {}


def db():
    c = sqlite3.connect(DB_PATH)
    c.executescript("""
      CREATE TABLE IF NOT EXISTS readings(id INTEGER PRIMARY KEY, node_id TEXT, t REAL,
        body TEXT, prev TEXT, hash TEXT UNIQUE, chain_ok INTEGER);
      CREATE TABLE IF NOT EXISTS interventions(id INTEGER PRIMARY KEY, node_id TEXT, t REAL, note TEXT);""")
    return c


def sign(key, prev, body):
    return hmac.new(key.encode(), prev.encode() + body, hashlib.sha256).hexdigest()


def weather(lat, lon):
    if os.environ.get("STILLWATCH_WEATHER", "1") != "1":
        return None
    k = (round(lat, 2), round(lon, 2))
    if k not in _weather or time.time() - _weather[k][0] > 600:
        url = "https://api.open-meteo.com/v1/forecast?" + urllib.parse.urlencode(
            {"latitude": k[0], "longitude": k[1], "current": "temperature_2m,relative_humidity_2m,precipitation"})
        try:
            with urllib.request.urlopen(url, timeout=2) as r:
                c = json.load(r)["current"]
            val = {"temp": c["temperature_2m"], "hum": c["relative_humidity_2m"], "rain": c["precipitation"]}
        except Exception:
            val = None
        _weather[k] = (time.time(), val)
    return _weather[k][1]


def message(d):
    n, r, h = d["node_id"], round(d["habitat_risk"]), round(d["standing_h"])
    link = f"https://maps.google.com/?q={d['lat']},{d['lon']}"
    if d["event"] == "VERIFIED":
        return "VERIFIED", f"✅ {n}: cleanup যাচাই সম্পন্ন, ঝুঁকি reset। ধন্যবাদ।"
    if d["event"] == "TAMPER":
        return "TAMPER", f"⚠️ {n} নাড়ানো হয়েছে, যাচাই করা হচ্ছে। {link}"
    if d["tier"] == "CONFIRMED":
        return "CONFIRMED", (f"🔴 CONFIRMED {n}: স্থির পানি {h} ঘণ্টা + স্ত্রী এডিস শনাক্ত "
                             f"({d['vector_conf']:.0%})। ঝুঁকি {r}/100। জরুরি cleanup প্রয়োজন। {link}")
    if d["tier"] == "HABITAT":
        return "HABITAT", f"🟡 {n}: স্থির পানি {h} ঘণ্টা, ঝুঁকি {r}/100। আজই পানি ফেলুন/পরিষ্কার করুন। {link}"
    return None


def telegram(text):
    token, chat = os.environ.get("TELEGRAM_BOT_TOKEN"), os.environ.get("TELEGRAM_CHAT_ID")
    if not (token and chat):
        return
    data = urllib.parse.urlencode({"chat_id": chat, "text": text}).encode()
    try:
        urllib.request.urlopen(f"https://api.telegram.org/bot{token}/sendMessage", data, timeout=8)
    except Exception as e:
        print("telegram failed:", type(e).__name__)   # never print the URL: it holds the token


def notify(d):
    m = message(d)
    if not m:
        return
    key = (d["node_id"], m[0])
    if time.time() - _sent.get(key, 0) < 600:
        return
    _sent[key] = time.time()
    text = ("[পরীক্ষা/DEMO] " if d.get("demo") else "") + m[1]
    threading.Thread(target=telegram, args=(text,), daemon=True).start()


def valid(d):
    num = lambda k, lo, hi: type(d.get(k)) in (int, float) and lo <= d[k] <= hi
    opt = lambda k, lo, hi: d.get(k) is None or num(k, lo, hi)
    return (num("lat", -90, 90) and num("lon", -180, 180) and num("habitat_risk", 0, 100)
            and num("standing_h", 0, 1e5) and num("vector_conf", 0, 1) and num("vector_rate_f", 0, 1e5)
            and opt("depth_cm", 0, 500) and opt("temp_c", -40, 85) and opt("hum_pct", 0, 100)
            and opt("rain_mm", 0, 1000) and isinstance(d.get("water"), bool)
            and d.get("tier") in TIERS and d.get("event") in EVENTS)


@app.get("/")
def dashboard():
    return send_from_directory(os.path.join(app.root_path, "templates"), "index.html")


@app.post("/api/data")
def ingest():
    node = request.headers.get("X-Node-ID", "")
    key = NODE_KEYS.get(node)
    if not NODE_RE.match(node) or not key or not hmac.compare_digest(
            request.headers.get("X-API-Key", "").encode(), key.encode()):
        abort(401)
    raw, prev = request.get_data(), request.headers.get("X-Prev-Hash", "")
    h = request.headers.get("X-Hash", "")
    if not hmac.compare_digest(h.encode(), sign(key, prev, raw).encode()):
        abort(401)
    try:
        d = json.loads(raw)
    except ValueError:
        abort(400)
    if not isinstance(d, dict) or d.get("node_id") != node or not valid(d):
        abort(400)
    ts = d.get("ts")
    t = ts if type(ts) in (int, float) and ts > 1.7e9 else time.time()
    c = db()
    with c:
        last = c.execute("SELECT hash FROM readings WHERE node_id=? ORDER BY id DESC LIMIT 1", (node,)).fetchone()
        chain_ok = int(prev == (last[0] if last else prev))
        new = c.execute("INSERT OR IGNORE INTO readings(node_id,t,body,prev,hash,chain_ok) VALUES(?,?,?,?,?,?)",
                        (node, t, raw.decode(), prev, h, chain_ok)).rowcount
        if new and d["event"] == "VERIFIED":
            c.execute("INSERT INTO interventions(node_id,t,note) VALUES(?,?,?)", (node, t, "sensor verified"))
    c.close()
    if new and time.time() - t < 900:      # do not alert on stale replayed data
        notify(d)
    return jsonify(ok=True, chain_ok=bool(chain_ok), weather=weather(d["lat"], d["lon"]))


@app.get("/api/nodes")
def nodes():
    c, out, now = db(), [], time.time()
    for node, t, body, ok in c.execute("""SELECT node_id,t,body,chain_ok FROM readings WHERE id IN
            (SELECT MAX(id) FROM readings GROUP BY node_id)"""):
        d = json.loads(body)
        r = d["habitat_risk"]
        out.append({**d, "risk": r, "level": "HIGH" if r >= 65 else "MEDIUM" if r >= 35 else "LOW",
                    "chain_ok": bool(ok), "age_s": round(now - t), "online": now - t < 45, "simulated": False})
    c.close()
    return jsonify(sorted(out, key=lambda n: (TIERS[n["tier"]], n["risk"]), reverse=True))  # ward priority


@app.get("/api/history/<node_id>")
def history(node_id):
    c = db()
    rows = c.execute("SELECT t,body FROM readings WHERE node_id=? ORDER BY id DESC LIMIT 720", (node_id,)).fetchall()
    c.close()
    return jsonify([{"t": t, "risk": json.loads(b)["habitat_risk"]} for t, b in reversed(rows)])


@app.post("/api/intervention/<node_id>")
def intervention(node_id):
    if not ADMIN_KEY or not hmac.compare_digest(request.headers.get("X-API-Key", "").encode(), ADMIN_KEY.encode()):
        abort(401)
    if not NODE_RE.match(node_id):
        abort(400)
    note = str((request.get_json(silent=True) or {}).get("note", ""))[:200]
    c = db()
    with c:
        c.execute("INSERT INTO interventions(node_id,t,note) VALUES(?,?,?)", (node_id, time.time(), note))
    c.close()
    return jsonify(ok=True)


if __name__ == "__main__":
    if not NODE_KEYS:
        raise SystemExit("Set STILLWATCH_NODE_KEYS, e.g. sw-01:long-random-key")
    app.run(host="0.0.0.0", port=5000)
