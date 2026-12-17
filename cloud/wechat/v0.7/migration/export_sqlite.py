#!/usr/bin/env python3
"""Read-only export from original SQLite using online backup; no secrets or network needed."""
import argparse, sqlite3, json, math, hashlib, collections, pathlib, datetime, base64
P=argparse.ArgumentParser();P.add_argument('--db',default='/var/lib/aroid-lab/aroid.db');P.add_argument('--out',required=True);a=P.parse_args()
out=pathlib.Path(a.out);out.mkdir(parents=True,exist_ok=False)
src=sqlite3.connect(pathlib.Path(a.db).resolve().as_uri()+'?mode=ro',uri=True);dst=sqlite3.connect(out/'original.sqlite');src.backup(dst);src.close();dst.row_factory=sqlite3.Row
KEYS=['ti','hi','to','ho','lux','vpd','dew','ppfd','factor'];ALL=KEYS+['dli','coverage'];STEP=300000;DAY=86400000;TZ=28800000
safe=lambda v: {'base64':base64.b64encode(v).decode()} if isinstance(v,bytes) else None if isinstance(v,float) and not math.isfinite(v) else v
num=lambda v: v if isinstance(v,(int,float)) and math.isfinite(v) else None
def dump(f,d): f.write(json.dumps(d,ensure_ascii=False,allow_nan=False,separators=(',',':'))+'\n')
def bucket(t):return t//STEP*STEP
def day(t):return (t+TZ)//DAY*DAY-TZ
def stats(samples):
 s={};v={};times={}
 for k in KEYS:
  xs=[x[k] for x in samples if num(x.get(k)) is not None]
  if xs:s[k]={'sum':sum(xs),'n':len(xs),'min':min(xs),'max':max(xs)};v[k]=sum(xs)/len(xs)
 for k in ['dli','coverage']:
  xs=[x for x in samples if num(x.get(k)) is not None]
  last=max(xs,key=lambda x:x['sampled_at']) if xs else None
  times[k+'_at']=last['sampled_at'] if last else None
  if last:v[k]=last[k]
 return {'stats':s,'values':v,**times,'sample_count':len(samples)}
def daystats(rows):
 s={};v={};times={}
 for k in KEYS:
  xs=[x['stats'][k] for x in rows if k in x['stats']]
  if xs:
   s[k]={'sum':sum(x['sum'] for x in xs),'n':sum(x['n'] for x in xs),'min':min(x['min'] for x in xs),'max':max(x['max'] for x in xs)};v[k]=s[k]['sum']/s[k]['n']
 for k in ['dli','coverage']:
  xs=[x for x in rows if x[k+'_at'] is not None];last=max(xs,key=lambda x:x[k+'_at']) if xs else None;times[k+'_at']=last[k+'_at'] if last else None
  if last:v[k]=last['values'][k]
 return {'stats':s,'values':v,**times,'sample_count':sum(x['sample_count'] for x in rows)}
groups=collections.defaultdict(list);counts=collections.Counter();tables=[r[0] for r in dst.execute("select name from sqlite_master where type='table'")];cols=[r[1] for r in dst.execute('pragma table_info(telemetry)')]
if 'epoch' not in cols:raise SystemExit('No epoch column; original.sqlite preserved. Inspect schema before mapping.')
with (out/'unmapped.jsonl').open('w',encoding='utf8') as f:
 for rr in dst.execute('select * from telemetry'):
  row={k:safe(v) for k,v in dict(rr).items()};counts['source_rows']+=1
  dev=next((row.get(k) for k in ['device_id','device','device_name'] if row.get(k)),None)
  ep=num(row.get('epoch'))
  if dev!='AL-001' or ep is None:dump(f,{'reason':'device or epoch unmapped','row':row});counts['unmapped']+=1;continue
  t=int(ep if ep>10**12 else ep*1000)
  if not 1577836800000<=t<=int(datetime.datetime.now(datetime.timezone.utc).timestamp()*1000)+10000:dump(f,{'reason':'invalid epoch','row':row});counts['unmapped']+=1;continue
  s={k:num(row.get(k)) for k in ALL};s['to']=num(row.get('to_c',row.get('to')));s.update(sampled_at=t,firmware=row.get('firmware'),calibration=row.get('calibration'),raw=None,legacy_row=row);groups[bucket(t)].append(s);counts['mapped']+=1
now=int(datetime.datetime.now(datetime.timezone.utc).timestamp()*1000);daily=collections.defaultdict(list)
with (out/'telemetry_raw.jsonl').open('w',encoding='utf8') as raw,(out/'telemetry_5m.jsonl').open('w',encoding='utf8') as five:
 for t,ss in sorted(groups.items()):
  ss.sort(key=lambda x:x['sampled_at']);unique={x['sampled_at']:x for x in ss};counts['same_timestamp_extra']+=len(ss)-len(unique)
  for i in range(0,len(ss),20):
   block=ss[i:i+20];id='legacy_'+hashlib.sha256((str(t)+':'+str(i)).encode()).hexdigest()[:40];dump(raw,{'_id':id,'device_id':'AL-001','bucket_ms':t,'latest_ms':block[-1]['sampled_at'],'received_at':None,'source':'legacy','samples':block});counts['raw_docs']+=1
  if t+STEP<=now:
   doc={'_id':'AL-001_'+str(t),'device_id':'AL-001','bucket_ms':t,**stats(list(unique.values()))};dump(five,doc);daily[day(t)].append(doc);counts['5m_docs']+=1
with (out/'telemetry_day.jsonl').open('w',encoding='utf8') as f:
 for t,rows in sorted(daily.items()):
  if t+DAY<=now:dump(f,{'_id':'AL-001_'+str(t),'device_id':'AL-001','bucket_ms':t,**daystats(rows)});counts['day_docs']+=1
assert counts['mapped']+counts['unmapped']==counts['source_rows'];dst.close()
manifest={'counts':dict(counts),'tables':tables,'telemetry_columns':cols,'note':'All original tables in original.sqlite; no raw/corrected guesses. DLI and coverage are end-of-bucket cumulative snapshots, not contributions. Inspect unmapped before cutover.','sha256':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in out.iterdir() if p.is_file()}}
(out/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2),encoding='utf8');print(json.dumps(manifest,ensure_ascii=False,indent=2))
