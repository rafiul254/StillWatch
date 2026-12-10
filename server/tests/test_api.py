"""API tests for the StillWatch server.

Run from the server/ folder:
    pip install -r requirements-dev.txt
    pytest
"""
import os
import sys

import pytest

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))

import app as server  # noqa: E402

HEADERS = {"X-API-Key": server.API_KEY}
GOOD = {
    "node_id": "node-01", "lat": 23.8103, "lon": 90.4125,
    "depth_cm": 3.0, "temp_c": 25.5, "hum_pct": 69, "water": True,
    "standing_h": 0.0, "risk": 44, "level": "MEDIUM", "demo": False,
}


@pytest.fixture()
def client():
    server.nodes.clear()
    server.history.clear()
    return server.app.test_client()


def test_accepts_valid_reading(client):
    r = client.post("/api/data", json=GOOD, headers=HEADERS)
    assert r.status_code == 200
    assert r.get_json() == {"ok": True}


def test_rejects_wrong_api_key(client):
    r = client.post("/api/data", json=GOOD, headers={"X-API-Key": "wrong"})
    assert r.status_code == 401


def test_rejects_missing_api_key(client):
    assert client.post("/api/data", json=GOOD).status_code == 401


def test_rejects_unsafe_node_id(client):
    r = client.post("/api/data", json={**GOOD, "node_id": "../etc"}, headers=HEADERS)
    assert r.status_code == 400


@pytest.mark.parametrize("field,value", [("risk", 500), ("risk", -1), ("temp_c", 200), ("hum_pct", 150)])
def test_rejects_out_of_range_values(client, field, value):
    r = client.post("/api/data", json={**GOOD, field: value}, headers=HEADERS)
    assert r.status_code == 400


def test_rejects_unknown_level(client):
    r = client.post("/api/data", json={**GOOD, "level": "EXTREME"}, headers=HEADERS)
    assert r.status_code == 400


def test_optional_fields_may_be_missing(client):
    reading = {k: v for k, v in GOOD.items() if k not in ("temp_c", "hum_pct", "depth_cm")}
    assert client.post("/api/data", json=reading, headers=HEADERS).status_code == 200


def test_node_appears_online_with_latest_reading(client):
    client.post("/api/data", json=GOOD, headers=HEADERS)
    nodes = {n["node_id"]: n for n in client.get("/api/nodes").get_json()}
    assert nodes["node-01"]["online"] is True
    assert nodes["node-01"]["risk"] == 44


def test_simulated_sites_are_labelled(client):
    nodes = client.get("/api/nodes").get_json()
    simulated = [n for n in nodes if n["simulated"]]
    assert all(n["node_id"].startswith("sim-") for n in simulated)


def test_history_grows_with_each_reading(client):
    for _ in range(3):
        client.post("/api/data", json=GOOD, headers=HEADERS)
    assert len(client.get("/api/history/node-01").get_json()) == 3


def test_dashboard_page_loads(client):
    assert client.get("/").status_code == 200
