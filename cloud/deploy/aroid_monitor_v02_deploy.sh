#!/usr/bin/env bash
# Aroid Lab Monitor V0.2: read-only history aggregation, private site only.
set -euo pipefail
[ "$(id -u)" = 0 ] || { echo 'Run as root'; exit 1; }
PAGE=/var/www/aroid-lab/index.html
DB=/var/lib/aroid-lab/aroid.db
[ -f "$PAGE" ] && [ -f "$DB" ]
# Require existing private site and services. Never modify Nginx configuration.
for svc in nginx aroid-api aroid-collector mosquitto; do systemctl is-active --quiet "$svc"; done
curl -fsS --max-time 10 http://127.0.0.1:8000/api/health; echo
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cp "$PAGE" "$work/index.html"
cat > "$work/history.py" <<'PY_HISTORY'
import json, os, sqlite3, time
from pathlib import Path

DB = '/var/lib/aroid-lab/aroid.db'
OUT = Path('/var/www/aroid-lab/history')
PERIODS = {1:10, 24:300, 168:1800, 720:7200}
FIELDS = {'ti':'ti','hi':'hi','to':'to_c','ho':'ho','lux':'lux','vpd':'vpd','dew':'dew','ppfd':'ppfd'}

def aggregate(db, hours, step, end):
    start = end - hours*3600
    cols = ', '.join(f'AVG({c}) AS "{k}", MIN({c}) AS "{k}_min", MAX({c}) AS "{k}_max", COUNT({c}) AS "{k}_n"' for k,c in FIELDS.items())
    sql = f'''SELECT (received_at / ?) * ? AS received_at, COUNT(*) AS samples, {cols}
        FROM telemetry WHERE device_id=? AND received_at>=? AND received_at<?
        AND NOT (id=1 AND received_at=1796807619)
        AND NOT (id=2 AND received_at=1796836864)
        GROUP BY 1 ORDER BY 1'''
    records = [dict(r) for r in db.execute(sql, (step,step,'AL-001',start,end))]
    return dict(schema=1,device_id='AL-001',hours=hours,bucket_seconds=step,start=start,end=end,records=records)

def main():
    now = int(time.time())
    OUT.mkdir(parents=True, exist_ok=True)
    with sqlite3.connect('file:'+DB+'?mode=ro', uri=True, timeout=5) as db:
        db.row_factory = sqlite3.Row
        db.execute('PRAGMA query_only=ON')
        for hours, step in PERIODS.items():
            end = now // step * step
            path = OUT / f'{hours}.json'
            if path.exists():
                try:
                    old = json.loads(path.read_text())
                    if old.get('end') == end and old.get('schema') == 1:
                        continue
                except (OSError, ValueError):
                    pass
            result = aggregate(db,hours,step,end)
            tmp = path.with_suffix('.tmp')
            tmp.write_text(json.dumps(result,allow_nan=False,separators=(',',':')),encoding='utf-8')
            os.chmod(tmp,0o644)
            tmp.replace(path)
            print(f'{hours}h: {len(result["records"])} buckets',flush=True)

if __name__ == '__main__':
    main()
PY_HISTORY
cat > "$work/patch_page.py" <<'PY_PAGE'
import sys
from pathlib import Path
p = Path(sys.argv[1]); s = p.read_text(encoding='utf-8')
if 'Cloud V0.2 / MVP-01' not in s:
    def sub(a,b):
        global s
        if s.count(a)!=1: raise ValueError('Expected one source anchor: '+a)
        s=s.replace(a,b,1)
    sub('Cloud V0.1 / MVP-01','Cloud V0.2 / MVP-01')
    if "const isDemo=r=>r&&r.device_id==='AL-001'&&r.id===1&&r.epoch===1704067201&&r.received_at===1796807619;" in s:
        sub("const isDemo=r=>r&&r.device_id==='AL-001'&&r.id===1&&r.epoch===1704067201&&r.received_at===1796807619;", "const isDemo=r=>r&&r.device_id==='AL-001'&&((r.id===1&&r.epoch===1704067201&&r.received_at===1796807619)||(r.id===2&&r.epoch===1796836864&&r.received_at===1796836864));")
    sub('<option value="168">最近7天</option>', '<option value="168">最近7天</option><option value="720">最近30天</option>')
    sub('</option></select><canvas id="chart">','</option><option value="8">估算PPFD μmol/m²/s</option></select><canvas id="chart">')
    sub('let points=[],records=[],zone=28800,latestBusy=false,historyBusy=false;', 'let points=[],records=[],zone=28800,latestBusy=false,historyBusy=false,bucket=300,windowStart=0,windowEnd=0;')
    sub('let start=rows[0][0],end=rows[rows.length-1][0],span=Math.max(1,end-start);','let start=windowStart||rows[0][0],end=windowEnd||rows[rows.length-1][0],span=Math.max(1,end-start);')
    sub('p[0]-prev>60','p[0]-prev>bucket*1.01')
    sub("let fmt=e=>new Date((e+zone)*1000).toISOString().slice(11,16);", "let fmt=e=>{const t=new Date((e+zone)*1000).toISOString();return +$('hours').value>=168?t.slice(5,10)+' '+t.slice(11,16):t.slice(11,16);};")
    start=s.index('async function loadHistory(){'); end=s.index("$('hours').onchange=",start)
    s=s[:start]+'''async function loadHistory(){
 if(historyBusy)return;historyBusy=true;const selected=$('hours').value;
 try{const h=await get('/history/'+selected+'.json');
 if(selected!==$('hours').value)return;
 records=h.records;bucket=h.bucket_seconds;windowStart=h.start;windowEnd=h.end;
 points=records.map(r=>[r.received_at,r.ti,r.hi,r.to,r.ho,r.lux,r.vpd,r.dew,r.ppfd]);
 draw();
 const n=records.length, total=(h.end-h.start)/bucket;
 $('historyNote').textContent='已结束区间 · '+stamp(h.start)+' 至 '+stamp(h.end)+'（北京时间） · '+bucket+'秒平均 · 有记录 '+n+'/'+total+' 个区间；缺失区间不补零、不连线。';
 $('export').disabled=!n;
 }catch(e){records=[];points=[];draw();$('export').disabled=true;$('historyNote').textContent='历史数据读取失败';}
 finally{historyBusy=false;if(selected!==$('hours').value)loadHistory();}
}
'''+s[end:]
    start=s.index("$('export').onclick="); end=s.index('\nrefresh();loadHistory();',start)
    s=s[:start]+'''$('export').onclick=()=>{const metrics=['ti','hi','to','ho','lux','vpd','dew','ppfd'];const keys=['received_at','bucket_seconds','samples',...metrics.flatMap(k=>[k,k+'_min',k+'_max',k+'_n'])];const quote=v=>'"'+String(v??'').replace(/"/g,'""')+'"';const rows=[keys.join(','),...records.map(r=>keys.map(k=>quote(k==='bucket_seconds'?bucket:r[k])).join(','))];const u=URL.createObjectURL(new Blob(['\\ufeff'+rows.join('\\r\\n')],{type:'text/csv;charset=utf-8'}));const a=document.createElement('a');a.href=u;a.download='aroid-AL-001-aggregate.csv';a.click();setTimeout(()=>URL.revokeObjectURL(u),1000);};'''+s[end:]
    s=s.replace('setInterval(refresh,10000)','setInterval(refresh,2000)')
    p.write_text(s,encoding='utf-8')
PY_PAGE

python3 -m py_compile "$work/history.py" "$work/patch_page.py"
python3 "$work/patch_page.py" "$work/index.html"
# Check database schema without writing any production data.
python3 - <<'PY_SCHEMA'
import sqlite3
with sqlite3.connect('file:/var/lib/aroid-lab/aroid.db?mode=ro',uri=True) as db:
    db.execute('PRAGMA query_only=ON')
    assert db.execute('PRAGMA user_version').fetchone()[0]==1, 'Unexpected database version'
    db.execute('SELECT id,device_id,received_at,ti,hi,to_c,ho,lux,vpd,dew,ppfd FROM telemetry LIMIT 1').fetchone()
print('Database read-only schema check OK')
PY_SCHEMA
install -d -m 755 /opt/aroid-history /var/www/aroid-lab/history
install -m 644 "$work/history.py" /opt/aroid-history/history.py
cat > /etc/systemd/system/aroid-history.service <<'UNIT'
[Unit]
Description=Aroid Lab read-only history aggregation
After=aroid-collector.service
[Service]
Type=oneshot
ExecStart=/usr/bin/python3 /opt/aroid-history/history.py
NoNewPrivileges=true
ProtectSystem=strict
ProtectHome=true
PrivateTmp=true
ReadWritePaths=/var/www/aroid-lab/history
TimeoutStartSec=180
UNIT
cat > /etc/systemd/system/aroid-history.timer <<'UNIT'
[Unit]
Description=Update Aroid Lab history files every minute
[Timer]
OnCalendar=*-*-* *:*:00
AccuracySec=5s
Persistent=true
[Install]
WantedBy=timers.target
UNIT
systemctl daemon-reload
systemctl start aroid-history.service
python3 - <<'PY_VERIFY'
import json
from pathlib import Path
for h,step in [(1,10),(24,300),(168,1800),(720,7200)]:
    d=json.loads(Path(f'/var/www/aroid-lab/history/{h}.json').read_text())
    assert d['bucket_seconds']==step and d['end']-d['start']==h*3600
    assert len(d['records'])<=h*3600//step
    print(f'{h}h: {len(d["records"])} valid record buckets / {h*3600//step} expected time buckets')
PY_VERIFY
# Confirm static path works, or is protected by existing authentication.
for h in 1 24 168 720; do
    code=$(curl -sS --max-time 10 -o /dev/null -w '%{http_code}' "http://127.0.0.1:8080/history/$h.json")
    case "$code" in 200|401) ;; *) echo "History HTTP $code"; exit 1;; esac
done
systemctl enable --now aroid-history.timer
# Switch page only after history files and timer are ready; keep old page outside web root.
install -d -m 700 /var/backups/aroid-lab
cp -a "$PAGE" "/var/backups/aroid-lab/index-$(date +%Y%m%d-%H%M%S).html"
install -m 644 "$work/index.html" "$PAGE.new"
mv -f "$PAGE.new" "$PAGE"
systemctl is-active aroid-history.timer
curl -fsS --max-time 10 http://127.0.0.1:8000/api/devices/AL-001/latest; echo
printf '\nAROID MONITOR V0.2 DEPLOYED\n'
