import json, os, sys
import pytest
sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
os.environ["STILLWATCH_WEATHER"] = "0"
import app as s  # noqa: E402

GOOD = {"node_id": "sw-01", "lat": 23.8, "lon": 90.4, "water": True, "standing_h": 70,
        "habitat_risk": 72, "tier": "HABITAT", "event": "", "vector_conf": 0, "vector_rate_f": 0}


@pytest.fixture()
def c(tmp_path, monkeypatch):
    monkeypatch.setattr(s, "DB_PATH", str(tmp_path / "t.db"))
    monkeypatch.setattr(s, "NODE_KEYS", {"sw-01": "k"})
    monkeypatch.setattr(s, "ADMIN_KEY", "admin")
    s.sent = []
    monkeypatch.setattr(s, "telegram", s.sent.append)
    s._sent.clear()
    return s.app.test_client()


def send(c, d=GOOD, prev="0", key="k", tamper=b""):
    body = json.dumps(d).encode()
    h = s.sign(key, prev, body)
    return c.post("/api/data", data=body + tamper, headers={
        "X-Node-ID": "sw-01", "X-API-Key": key, "X-Prev-Hash": prev, "X-Hash": h}), h


def test_auth_and_tamper(c):
    assert send(c, key="bad")[0].status_code == 401
    assert send(c, tamper=b" ")[0].status_code == 401


def test_validation(c):
    assert send(c, {**GOOD, "habitat_risk": 500})[0].status_code == 400
    assert send(c, {**GOOD, "tier": "X"})[0].status_code == 400


def test_chain_order_and_break(c):
    r, h = send(c)
    r2, _ = send(c, {**GOOD, "standing_h": 71}, prev=h)
    r3, _ = send(c, {**GOOD, "standing_h": 72}, prev="wrong")
    assert r.json["chain_ok"] and r2.json["chain_ok"] and not r3.json["chain_ok"]


def test_replay_is_idempotent_and_persisted(c):
    send(c); send(c)
    assert len(c.get("/api/history/sw-01").json) == 1
    assert c.get("/api/nodes").json[0]["tier"] == "HABITAT"


def test_telegram_dedupe(c):
    import threading
    send(c); send(c, {**GOOD, "standing_h": 71})
    for t in threading.enumerate():
        if t is not threading.current_thread():
            t.join(1)
    assert len(s.sent) == 1


def test_intervention_needs_admin(c):
    assert c.post("/api/intervention/sw-01").status_code == 401
    assert c.post("/api/intervention/sw-01", headers={"X-API-Key": "admin"}).status_code == 200
