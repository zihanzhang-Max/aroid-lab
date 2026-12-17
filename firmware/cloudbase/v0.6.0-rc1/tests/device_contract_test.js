const assert=require('node:assert/strict'), Module=require('node:module'), fs=require('node:fs');
const api=process.argv[2],samples=fs.readFileSync(process.argv[3],'utf8').trim().split('\n').map(JSON.parse);
// Use original deviceApi source with in-memory SDK. No external requests or writes.
const docs=new Map();const mock={init(){},DYNAMIC_CURRENT_ENV:'mock',database(){return {command:{},collection(name){return {add:async({data})=>{const k=name+':'+data._id;if(docs.has(k))throw Error('duplicate');docs.set(k,data);},where(q){return {limit(){return this},async get(){return {data:[...docs.entries()].filter(([k,v])=>k.startsWith(name+':')&&Object.entries(q).every(([a,b])=>v[a]===b)).map(x=>x[1])}}}}}}}}};
const load=Module._load;Module._load=function(name,...rest){return name==='wx-server-sdk'?mock:load.call(this,name,...rest)};
const {main}=require(require('node:path').resolve(api));Module._load=load;
process.env.AL001_DEVICE_KEY='0'.repeat(64);process.env.CONTROL_ENABLED='false';
const original=Date.now;Date.now=()=>1797495910000;
(async()=>{try{
 const b={device_id:'AL-001',batch_id:'rc-test',samples,acks:[]};
 const event={httpMethod:'POST',headers:{'X-Device-Key':process.env.AL001_DEVICE_KEY},body:JSON.stringify(b)};
 const first=await main(event);assert.equal(first.statusCode,201);assert.equal(JSON.parse(first.body).ok,true);assert.deepEqual(JSON.parse(first.body).commands,[]);
 const dup=await main(event);assert.equal(dup.statusCode,200);assert.equal(JSON.parse(dup.body).duplicate,true);assert.equal(docs.size,1);
 const stored=[...docs.values()][0];assert.equal(stored.samples.length,2);assert.equal(stored.samples[0].raw.ho,55.2);assert.notEqual(stored.samples[0].ho,55.2);assert.equal(stored.samples[1].to,null);assert.equal(stored.samples[1].outputs.light,undefined);
 const mixed={...b,batch_id:'cross',samples:[samples[0],{...samples[1],sampled_at:samples[0].sampled_at-2000}]};const bad=await main({...event,body:JSON.stringify(mixed)});assert.equal(bad.statusCode,400);
 const conflict=await main({...event,body:JSON.stringify({...b,samples:[{...samples[0],hi:70},samples[1]]})});assert.equal(conflict.statusCode,409);
 console.log('PASS: JSON contract, corrected/raw preservation, nulls, batch boundary, idempotence, conflict, no remote commands');
 }finally{Date.now=original;}})().catch(e=>{console.error(e);process.exitCode=1});
