"""Aroid Lab CL-07.2 read-only API candidate, schema V1."""
from contextlib import closing
import json
import logging
import sqlite3
import time

from fastapi import FastAPI, HTTPException, Query

DB = "/var/lib/aroid-lab/aroid.db"
log = logging.getLogger("aroid-api")
app = FastAPI(title="Aroid Lab API", version="0.1.0")
FIELDS = """id,device_id,epoch,received_at,ti,hi,to_c AS "to",ho,
lux,vpd,dew,ppfd,dli,coverage,factor"""

def connect():
    conn = sqlite3.connect("file:" + DB + "?mode=ro", uri=True, timeout=5)
    conn.row_factory = sqlite3.Row
    conn.execute("PRAGMA query_only=ON")
    return conn

def query(sql, params=()):
    try:
        with closing(connect()) as conn:
            return [dict(row) for row in conn.execute(sql, params)]
    except sqlite3.Error:
        log.exception("Database query failed")
        raise HTTPException(status_code=503, detail="Database unavailable")

def require_device(device_id):
    if not query("SELECT device_id FROM devices WHERE device_id=?", (device_id,)):
        raise HTTPException(status_code=404, detail="Unknown device")

@app.get("/api/health")
def health():
    version = query("PRAGMA user_version")[0]["user_version"]
    if version != 1:
        raise HTTPException(status_code=503, detail="Unsupported schema version")
    query("SELECT device_id FROM devices LIMIT 1")
    query("SELECT id FROM telemetry LIMIT 1")
    query("SELECT device_id FROM device_status LIMIT 1")
    return {"ok": True, "schema_version": version, "server_epoch": int(time.time())}

@app.get("/api/devices")
def devices():
    return {"devices": query("SELECT device_id,name,created_at FROM devices ORDER BY device_id")}

@app.get("/api/devices/{device_id}/latest")
def latest(device_id: str):
    require_device(device_id)
    rows = query(f"SELECT {FIELDS} FROM telemetry WHERE device_id=? ORDER BY received_at DESC,id DESC LIMIT 1", (device_id,))
    return {"device_id": device_id, "telemetry": rows[0] if rows else None,
            "server_epoch": int(time.time())}

@app.get("/api/devices/{device_id}/history")
def history(device_id: str,
            hours: int = Query(24, ge=1, le=168),
            limit: int = Query(1000, ge=1, le=10000)):
    require_device(device_id)
    now = int(time.time())
    start = now - hours * 3600
    # Range is server reception time, not sensor time. Return most recent N, chronological.
    rows = query(f"""SELECT {FIELDS} FROM telemetry
        WHERE device_id=? AND received_at BETWEEN ? AND ?
        ORDER BY received_at DESC,id DESC LIMIT ?""", (device_id, start, now, limit + 1))
    truncated = len(rows) > limit
    return {"device_id": device_id, "time_basis": "received_at",
            "start": start, "end": now, "limit": limit, "truncated": truncated,
            "records": list(reversed(rows[:limit]))}

@app.get("/api/devices/{device_id}/status")
def status(device_id: str):
    require_device(device_id)
    rows = query("SELECT payload,received_at FROM device_status WHERE device_id=?", (device_id,))
    record = rows[0] if rows else None
    if record:
        try:
            record["payload"] = json.loads(record["payload"])
        except ValueError:
            raise HTTPException(status_code=503, detail="Invalid stored status")
    # An old or retained status does not prove current online state.
    return {"device_id": device_id, "last_report": record,
            "server_epoch": int(time.time())}
