/* The Bluetooth link: FitPro frames on the 7E40 service, and the OpenBadge commands. See docs/PROTOCOL.md. */
const $=id=>document.getElementById(id)
const bytes=(...v)=>Uint8Array.from(v), be=n=>bytes(n>>>24,n>>>16,n>>>8,n), le=n=>be(n).reverse(), sleep=ms=>new Promise(r=>setTimeout(r,ms))
function join(...parts){let a=new Uint8Array(parts.reduce((n,p)=>n+p.length,0)),i=0;for(let p of parts){a.set(p,i);i+=p.length}return a}
const tag=s=>new TextEncoder().encode(s), words=(...v)=>join(...v.map(le)), rd=(p,i,n)=>{let v=0;while(n--)v=v*256+p[i++];return v}
function crc32(p){let c=~0;for(const x of p){c^=x;for(let b=0;b<8;b++)c=c>>>1^(0xEDB88320&-(c&1))}return ~c>>>0}

let dev,tx,pending,ready=false,info=null,items=[],opts=[],free=0
const uuid=n=>'7e40000'+n+'-b5a3-f393-e0a9-e50e24dcca9d',sum=a=>a.reduce((n,b)=>n+b,0), RCSP=0xAE00
let rxBuf=new Uint8Array(),dataWriteSize=160,notify=160,turn=Promise.resolve()
function receive(e){
 rxBuf=join(rxBuf,new Uint8Array(e.target.value.buffer,e.target.value.byteOffset,e.target.value.byteLength))
 for(;;){
  let i=0;while(i<rxBuf.length&&rxBuf[i]!==205&&rxBuf[i]!==220)i++
  if(i)rxBuf=rxBuf.slice(i)
  if(rxBuf.length<3)return
  const n=rd(rxBuf,1,2)+3;if(n>1024){rxBuf=rxBuf.slice(1);continue}
  if(rxBuf.length<n)return
  const f=rxBuf.slice(0,n);rxBuf=rxBuf.slice(n)
  if(pending&&f[0]===205&&n>=9&&f[3]===pending.mod&&f[5]===pending.cmd)pending.resolve(f.slice(8))
 }
}
// A 480-byte FitPro frame fits three 160-byte writes on a 185-byte ATT MTU.
// Keep the firmware ACK per frame, even when skipping per-write ATT responses.
async function writeFrame(frame,bulk){
 const fast=bulk && tx.properties.writeWithoutResponse
 for(let offset=0;offset<frame.length;){
  const part=frame.subarray(offset,offset+(bulk?dataWriteSize:20))
  try{
   if(fast||!tx.properties.write)await tx.writeValueWithoutResponse(part)
   else await tx.writeValueWithResponse(part)
  }catch(e){
   // Retry only a rejected size, never replay bytes after an ambiguous link failure.
   if(part.length<=20||!badLength(e))throw e
   dataWriteSize=20
   continue
  }
  offset+=part.length
 }
}
const badLength=e=>e.name==='InvalidModificationError'||/invalid.*length|too long|exceeds.*size|maximum.*length/i.test(e.message)
/* One request at a time: thumbnails load in the background between clicks. */
function call(mod,cmd,p=new Uint8Array(),ms=9000){
 const go=async()=>{
  if(!tx)throw Error('Disconnected')
  const frame=join(bytes(205,0,0,mod,1,cmd,0,0),p),v=new DataView(frame.buffer)
  v.setUint16(1,p.length+5);v.setUint16(6,p.length)
  let timer;rxBuf=new Uint8Array()
  const answer=new Promise((resolve,reject)=>{pending={mod:mod===31?32:mod,cmd:mod===31?1:cmd,resolve,reject}})
  answer.catch(()=>{})
  try{
   await writeFrame(frame,mod===31&&cmd===1)
   timer=setTimeout(()=>pending?.reject(Object.assign(Error('Badge did not reply. Reconnect and check the gallery.'),{timeout:true})),ms)
   return await answer
  }finally{clearTimeout(timer);pending=null}
 }
 const r=turn.then(go);turn=r.catch(()=>{});return r
}
const request=async(mod,cmd,p)=>{const r=await call(mod,cmd,p);return rd(r,r.length-4,4)}
// FitPro packed local time. The badge answers with a 0xDC frame that receive() ignores.
async function setClock(){
 const d=new Date(),v=((d.getFullYear()-2000)<<26|(d.getMonth()+1)<<22|d.getDate()<<17|d.getHours()<<12|d.getMinutes()<<6|d.getSeconds())>>>0
 await writeFrame(join(bytes(205,0,9,18,1,1,0,4),be(v)))
}

/* ---------- OpenBadge commands (module 0x4F) ---------- */
const OB={info:1,list:2,del:3,order:4,read:5,get:6,set:7,update:8,bye:9}
async function ob(cmd,p,ms){
 const r=await call(0x4F,cmd,p,ms)
 if(r[0])throw Object.assign(Error(['','The badge refused that request.','The badge is busy. Try again in a moment.','The gallery changed on the badge. The list is refreshed, so try again.','The badge could not save the change.'][r[0]]||'Badge error '+r[0]),{status:r[0]})
 return r.slice(1)
}
const seq=()=>be(info.seq)
async function readInfo(ms){
 const p=await ob(OB.info,undefined,ms)
 info={api:p[0],charging:p[1],battery:p[2],ok:p[3],count:p[4],max:p[5],mv:rd(p,6,2),uptime:rd(p,8,4),capacity:rd(p,12,4),free:rd(p,16,4),largest:rd(p,20,4),seq:rd(p,24,4),
  id:[...p.slice(28,34)].map(b=>b.toString(16).padStart(2,'0')).join('').toUpperCase(),version:new TextDecoder().decode(p.slice(34))}
 free=info.largest
}
async function readList(){
 const p=await ob(OB.list);items=[];info.seq=rd(p,1,4)
 for(let i=0,o=5;i<p[0];i++,o+=11)items.push({len:rd(p,o,4),alloc:rd(p,o+4,2)*4096,kind:p[o+6],key:'t:'+rd(p,o,4)+'-'+rd(p,o+7,4)})
}
