"""Aroid Lab CL-07.1 collector candidate, schema V1 (Python 3.12 / Paho 1.6)."""
import argparse
import json
import logging
import math
import os
from pathlib import Path
import sqlite3
import time

DB = "/var/lib/aroid-lab/aroid.db"
FIELDS = ("ti", "hi", "to", "ho", "lux", "vpd", "dew", "ppfd", "dli", "coverage", "factor")
COLUMNS = ("ti", "hi", "to_c", "ho", "lux", "vpd", "dew", "ppfd", "dli", "coverage", "factor")
TOPICS = [("aroid/+/telemetry", 1), ("aroid/+/status", 1)]
SCHEMA = """
CREATE TABLE devices (device_id TEXT PRIMARY KEY, name TEXT NOT NULL, created_at INTEGER NOT NULL);
CREATE TABLE telemetry (id INTEGER PRIMARY KEY, device_id TEXT NOT NULL REFERENCES devices(device_id),
    epoch INTEGER, received_at INTEGER NOT NULL, ti REAL, hi REAL, to_c REAL, ho REAL, lux REAL,
    vpd REAL, dew REAL, ppfd REAL, dli REAL, coverage INTEGER, factor REAL);
CREATE INDEX idx_telemetry_device_time ON telemetry(device_id, received_at);
CREATE TABLE device_status (device_id TEXT PRIMARY KEY REFERENCES devices(device_id),
    payload TEXT NOT NULL, received_at INTEGER NOT NULL);
PRAGMA user_version=1;
"""
log = logging.getLogger("aroid-collector")

def invalid_constant(value):
    raise ValueError("nonfinite JSON constant")

def number(obj, name):
    value = obj.get(name)
    if value is None:
        return None
    if type(value) not in (int, float) or not math.isfinite(value):
        raise ValueError("invalid numeric field: " + name)
    if name in ("hi", "ho") and not 0 <= value <= 100:
        raise ValueError("humidity out of range")
    if name in ("lux", "vpd", "ppfd", "dli") and value < 0:
        raise ValueError("negative field: " + name)
    if name == "factor" and value <= 0:
        raise ValueError("invalid conversion factor")
    if name == "coverage" and (type(value) is not int or not 0 <= value <= 86400):
        raise ValueError("invalid coverage")
    return value

def ingest(conn, topic, payload, retained=False):
    parts = topic.split("/")
    if len(parts) != 3 or parts[0] != "aroid" or parts[2] not in ("telemetry", "status"):
        raise ValueError("unexpected topic")
    device, kind = parts[1:]
    if not conn.execute("SELECT 1 FROM devices WHERE device_id=?", (device,)).fetchone():
        raise ValueError("unregistered device")
    if len(payload) > 8192:
        raise ValueError("payload too large")
    obj = json.loads(payload.decode("utf-8"), parse_constant=invalid_constant)
    if not isinstance(obj, dict):
        raise ValueError("expected JSON object")
    if obj.get("test") is True:
        return "ignored test"
    if "device_id" in obj and obj["device_id"] != device:
        raise ValueError("device_id mismatch")
    now = int(time.time())
    if kind == "telemetry":
        if retained:
            return "ignored retained telemetry"
        if not any(k in obj for k in FIELDS):
            raise ValueError("no telemetry fields")
        epoch = obj.get("epoch")
        if epoch == 0:
            epoch = None
        if epoch is not None and (type(epoch) is not int or not 1704067200 <= epoch < 4102444800):
            raise ValueError("invalid device epoch")
        values = [number(obj, k) for k in FIELDS]
        cols = ", ".join(("device_id", "epoch", "received_at") + COLUMNS)
        placeholders = ", ".join(["?"] * (3 + len(values)))
        with conn:
            conn.execute(f"INSERT INTO telemetry ({cols}) VALUES ({placeholders})",
                         (device, epoch, now, *values))
    else:
        # Retained status may be old; received_at is receipt time, not device liveness.
        with conn:
            conn.execute("""INSERT INTO device_status(device_id,payload,received_at) VALUES (?,?,?)
                ON CONFLICT(device_id) DO UPDATE SET payload=excluded.payload,received_at=excluded.received_at""",
                (device, json.dumps(obj, ensure_ascii=False, allow_nan=False), now))
    return "stored " + kind

def self_test():
    c = sqlite3.connect(":memory:")
    c.execute("PRAGMA foreign_keys=ON")
    c.executescript(SCHEMA)
    c.execute("INSERT INTO devices VALUES ('AL-001','test',0)")
    c.commit()
    t = "aroid/AL-001/telemetry"
    s = "aroid/AL-001/status"
    assert ingest(c, t, b'{"epoch":0,"ti":24.5,"hi":80,"to":null,"lux":500,"coverage":10}') == "stored telemetry"
    assert c.execute("SELECT epoch,ti,hi,to_c,lux,coverage FROM telemetry").fetchone() == (None,24.5,80,None,500,10)
    assert ingest(c, t, b'{"test":true,"ti":99}') == "ignored test"
    assert ingest(c, t, b'{"ti":25}', retained=True) == "ignored retained telemetry"
    assert ingest(c, s, b'{"online":true}') == "stored status"
    assert ingest(c, s, b'{"online":false}') == "stored status"
    assert json.loads(c.execute("SELECT payload FROM device_status").fetchone()[0])["online"] is False
    for topic, raw in [(t,b'{"hi":101}'), (t,b'{"ti":NaN}'), (t,b'[]'),
                       (t,b'{"ti":true}'), ("aroid/UNKNOWN/telemetry",b'{"ti":24}'),
                       (t,b'{"device_id":"AL-002","ti":24}')]:
        try:
            ingest(c, topic, raw)
        except ValueError:
            pass
        else:
            raise AssertionError("invalid message accepted")
    assert c.execute("SELECT count(*) FROM telemetry").fetchone()[0] == 1
    c.close()
    print("SELF-TEST OK (in-memory database; no production data changed)")

def main():
    import paho.mqtt.client as mqtt
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    cred_dir = os.environ.get("CREDENTIALS_DIRECTORY")
    if not cred_dir:
        raise RuntimeError("systemd credential directory is required")
    password = (Path(cred_dir) / "mqtt-password").read_text(encoding="utf-8")
    if not password:
        raise RuntimeError("empty MQTT password")
    conn = sqlite3.connect("file:" + DB + "?mode=rw", uri=True, timeout=10)
    conn.execute("PRAGMA foreign_keys=ON")
    if conn.execute("PRAGMA user_version").fetchone()[0] != 1:
        raise RuntimeError("database schema version is not 1")
    if conn.execute("PRAGMA journal_mode").fetchone()[0].lower() != "wal":
        raise RuntimeError("database WAL mode required")
    client = mqtt.Client(client_id="aroid-cloud-collector-v1", clean_session=False, protocol=mqtt.MQTTv311)
    client.username_pw_set("aroid-backend", password)
    del password
    def on_connect(client, userdata, flags, rc):
        if rc != 0:
            raise RuntimeError("MQTT connection rejected: " + str(rc))
        result, _ = client.subscribe(TOPICS)
        if result != mqtt.MQTT_ERR_SUCCESS:
            raise RuntimeError("MQTT subscribe failed: " + str(result))
        log.info("MQTT connected; subscription requested")
    def on_subscribe(client, userdata, mid, granted_qos):
        if len(granted_qos) != len(TOPICS) or any(q not in (0, 1, 2) for q in granted_qos):
            raise RuntimeError("MQTT subscription rejected")
        log.info("MQTT subscriptions active: %s", granted_qos)
    def on_message(client, userdata, msg):
        try:
            result = ingest(conn, msg.topic, msg.payload, msg.retain)
        except (ValueError, OverflowError, RecursionError) as exc:
            log.warning("Rejected message: %s", type(exc).__name__)
            return
        # A database error is fatal: do not report it as a successful write.
        log.info("%s: %s", result, msg.topic)
    client.on_connect = on_connect
    client.on_subscribe = on_subscribe
    client.on_message = on_message
    client.reconnect_delay_set(min_delay=1, max_delay=60)
    try:
        client.connect("127.0.0.1", 1883, 60)
        client.loop_forever()
    finally:
        conn.close()

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--self-test", action="store_true")
    args = p.parse_args()
    if args.self_test:
        self_test()
    else:
        main()
