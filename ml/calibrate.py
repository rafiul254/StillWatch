"""Fit habitat weights from logged readings: python calibrate.py ../server/stillwatch.db
Label = a female-Aedes detection on the same node 24-72 h later."""
import json, sqlite3, sys
import numpy as np

rows = [(n, t, json.loads(b)) for n, t, b in
        sqlite3.connect(sys.argv[1]).execute("SELECT node_id,t,body FROM readings ORDER BY t")]
rows = [r for r in rows if not r[2].get("demo")]
X, y, end = [], [], {}
hits = {}
for n, t, d in rows:
    end[n] = t
    if d["vector_conf"] >= 0.8:
        hits.setdefault(n, []).append(t)
for n, t, d in rows:
    if d["water"] and end[n] - t >= 72 * 3600:
        temp, hum = d.get("temp_c", 0), d.get("hum_pct", 0)
        X.append([min(d["standing_h"] / 120, 1), 1 if 25 <= temp <= 30 else .6 if 20 <= temp <= 35 else .2,
                  1 if hum > 70 else .7 if hum >= 60 else .3, min(d.get("rain_mm", 0) / 10, 1)])
        y.append(any(24 * 3600 <= h - t <= 72 * 3600 for h in hits.get(n, [])))
if len(y) < 200 or len(set(y)) < 2:
    raise SystemExit(f"Not enough real labelled data ({len(y)} rows). Keep the starting weights.")
X, y = np.column_stack([np.ones(len(X)), X]), np.array(y, float)
w = np.zeros(5)
for _ in range(5000):
    w -= 0.3 * (X.T @ (1 / (1 + np.exp(-X @ w)) - y) / len(y) + 0.01 * w)
pos = np.clip(w[1:], 0, None)
for name, v in zip("STHR", pos / pos.sum()):
    print(f"#define W_{name} {v:.2f}f")
