/* ---------- Firmware update (JieLi RCSP on service AE00) ----------
 * Two passes. The running firmware first receives a small loader and restarts
 * into it; the loader then receives the firmware. The loader has a different
 * address, so the browser needs a second click to pick it. */
const hex=s=>Uint8Array.from(s.match(/../g),h=>parseInt(h,16))
const SB=hex('012de293be4515ae780387a4b838cf3f08670994eb26a86bbd18341bbbbf72f74035489c512f3b55e3c09fd8d3f38db1ffa73edc8677d7a611fbf4ba92916483f133efda2cb5b22b88d199cb8c841d14819771ca5fa38b573c82c4525c1ce8a004b4854af61354b6df0c1a8edee039fc209b244ea9989eabf260d06ceafac7d900d41f6e43bcec5389fe7a5d49c932c2f99af86d16db599644e9cde646428f0ac1ccb965b0d2c6ac1e4162292e0e7450025ac3257b8a2a5bf0060d476f709d7e10ce1227d54c4fd679306836757de4ed806a9037a25e76aac57f3dafa5e51961fd4d7cb70beead4b22f5e7732321c805e166ddb3586963560fa1319517073a28'),IB=new Uint8Array(256),K1=hex('06775f87918dd423005df1d8cf0c142b0191ed460f5d290aafc67947bac805bac38c0e299c5d586474d0e9716ba6b7be99e6f332b0e9f02cf45e03fcec30748e762fdf51d5467b481e81ff2d68f9da89f0cb4934e01169e21d4a7bb620fcf35230908053ae9415af514e2251b7ec41109ed0c70f4b3793233268a0969a728bdd7d0aa3c79193e2a0d01979efd6bfff07aa1c9527e1821d7d5f2774dbde4dbb51785635ca0daebbd63b63f5dac334a7d7abaa3928708eb2a7a6ad856782d7508c1474483696bb1bbd86e420b67d4e71544b57e94a28f7bb0d53053638db19a6607d9fa7857a3244ba28e6dfb065d850c21b5cd661260ec02157ea1bf2bc3f4f72524c0e10413444e42dc594a4a12934c0'),K2=hex('ef923e46442a69a0e9422e997cb381aeda88e3dcf4021559d7a87facf73421567b3cbb50c1bdd29d8300155ac6879c38164b2c5babbcbaa576b752d7f35747c5a1f9282973953e54e9fcd665a1978c773f1508285330c939f0003d80148a63b2828627e79f97c74d075c70f824673cdb4e0d649663cd88d1a2daddfa764ae17166efe0883e3a4f23640294ce95729c9cd2fe9b8c1eee3919ae006bd17432603d878661b3688fa050021ba587ea5907512d03880377b585de642aeaa0abd22356dfef1f6ecf59cdab720feaff55ecc0171e0dab141c852b6dad5480f7cf8cc5c033adf52ce7ad3f859a38d557f9c953748bce13c502e616b5ea9a588f4357e567e63529ef00e7e179aaae79e162d6db2d'),MX=hex('02020101100802010402040201010404010101010804020102010402010102020101040402010402040210080202010101010202020102010402080401010101040402010402040210080101010102020202020102010402080401010101010101010402040210080201020204040101010102010402080402010101020201010201100801010202010104040402040202010804010101010101020204020201040204020404010102020101100802010201040202020101010101010804020104020202010104040101040202011008040201010101020201010201020108041008010102020101040402010402040208040101010101010202020102010402'),MASK=0x9999,KEY=hex('112233332211')
SB.forEach((v,i)=>IB[v]=i)
function cipher(input){
 const mix=(s,k,xorBit)=>s.map((v,i)=>(MASK>>i&1)===xorBit?v^k[i]:v+k[i])
 const block=(s,ek,mode)=>{
  const first=s.slice(),round=n=>{s=mix(s,ek.subarray(n,n+16),1);s=s.map((v,i)=>(0x9999>>i&1)?SB[v]:IB[v]);s=mix(s,ek.subarray(n+16,n+32),0)}
  round(0)
  for(let r=1;r<9;r++){
   const t=new Uint8Array(16);for(let i=0;i<16;i++)for(let j=0;j<16;j++)t[j]+=s[i]*MX[i*16+j];s=t
   if(r===8)return mix(s,ek.subarray(256,272),1)
   if(mode&&r===2)s=mix(s,first,1)
   round(r*32)
  }}
 const a=block(input.slice(),K1,0).map((v,i)=>KEY[i%6]+(v^input[i]))
 return block(a,K2,1)
}
const same=(a,b)=>a.length===b.length&&a.every((v,i)=>v===b[i]), PASS=bytes(2,112,97,115,115)
let stage='',bundle=null,otaWrite=160
const fwSay=s=>$('fwMsg').textContent=s
const E2={1:'The badge battery is too low. Charge it first.',2:'The badge does not accept this file.',3:'The badge already has this version.',6:'An update is already running. Restart the badge.',7:'Another device is connected to the badge.'}
const E6={1:'verification failed',2:'update failed',3:'wrong key',4:'bad file',5:'loader mismatch',6:'length error',7:'flash error',8:'timed out'}
async function link(d){
 const items=[],waiters=[];let buf=null,sn=0,gone=false
 const push=x=>{const w=waiters.shift();w?w.ok(x):items.push(x)}
 const next=ms=>items.length?Promise.resolve(items.shift()):gone?Promise.reject(Error('The badge disconnected.')):new Promise((ok,no)=>{const w={ok:x=>{clearTimeout(t);ok(x)},no:e=>{clearTimeout(t);no(e)}},t=setTimeout(()=>{waiters.splice(waiters.indexOf(w),1);no(Object.assign(Error('The badge stopped replying.'),{timeout:true}))},ms);waiters.push(w)})
 d.ongattserverdisconnected=()=>{gone=true;waiters.splice(0).forEach(w=>w.no(Error('The badge disconnected.')))}
 const s=await (await d.gatt.connect()).getPrimaryService(RCSP),out=await s.getCharacteristic(0xAE01),inp=await s.getCharacteristic(0xAE02)
 inp.oncharacteristicvaluechanged=e=>{
  const v=e.target.value,p=new Uint8Array(v.buffer.slice(v.byteOffset,v.byteOffset+v.byteLength))
  if(!buf)return push(p)
  buf=join(buf,p)
  for(;;){
   let i=0;while(i<buf.length&&!(buf[i]===0xFE&&(i+1>=buf.length||buf[i+1]===0xDC)&&(i+2>=buf.length||buf[i+2]===0xBA)))i++
   buf=buf.slice(i);if(buf.length<8)return
   const n=rd(buf,5,2)+8;if(n>4096||buf.length>=n&&buf[n-1]!==0xEF){buf=buf.slice(1);continue}
   if(buf.length<n)return
   const cmd=!!(buf[3]&0x80),b=buf.slice(7,n-1);push({cmd,op:buf[4],sn:b[cmd?0:1]||0,status:cmd?0:b[0],p:b.slice(cmd?1:2)});buf=buf.slice(n)
  }}
 await inp.startNotifications()
 const write=async p=>{for(let i=0;i<p.length;){const part=p.slice(i,i+otaWrite);try{await out.writeValueWithoutResponse(part)}catch(e){if(otaWrite<=20||!badLength(e))throw e;otaWrite=20;continue}i+=part.length}}
 const frame=(flag,op,...b)=>{const p=join(...b);return write(join(bytes(0xFE,0xDC,0xBA,flag,op,p.length>>8,p.length),p,bytes(0xEF)))}
 const answer=(f,p=bytes())=>frame(0,f.op,bytes(0,f.sn),p)
 const cmd=async(op,p=bytes(),ms=8000)=>{const id=sn++&255;await frame(0xC0,op,bytes(id),p);for(const end=Date.now()+ms;;){const f=await next(Math.max(1,end-Date.now()));if(!f.cmd&&f.op===op){if(f.status)throw Error('The badge refused step '+op.toString(16)+' ('+f.status+').');return f.p}}}
 // Login: each side proves it knows the cipher.
 const mine=crypto.getRandomValues(new Uint8Array(16));await write(join(bytes(0),mine))
 let r=await next(6000);if(r[0]!==1||!same(r.slice(1),cipher(mine)))throw Error('Badge login failed.')
 await write(PASS);r=await next(6000);if(r[0]!==0||r.length!==17)throw Error('Badge login failed.')
 await write(join(bytes(1),cipher(r.slice(1))));if(!same(await next(6000),PASS))throw Error('Badge login failed.')
 buf=bytes()
 // Attribute 9 says whether this is the loader (1) or the normal firmware (0).
 const t=await cmd(3,bytes(255,255,255,255,0));let loader
 for(let i=0;i+2<=t.length&&t[i];i+=1+t[i])if(t[i+1]===9)loader=t[i+2]
 if(loader!==0&&loader!==1)throw Error('Could not tell which mode the badge is in. Nothing was changed.')
 const serve=async(file,progress)=>{
  await frame(0xC0,0xE3,bytes(sn++&255));let high=0
  for(;;){
   let f;try{f=await next(15000)}catch(e){if(!e.timeout)throw e;return (await cmd(0xE6))[0]}
   if(f.cmd&&f.op===0xE5){const off=rd(f.p,0,4),n=rd(f.p,4,2)
    if(!off&&!n){await answer(f);return (await cmd(0xE6))[0]}
    await answer(f,file.slice(off,off+n));high=Math.max(high,off+n);progress(Math.min(1,high/file.length))}
   else if(f.cmd&&f.op===0xE8)await answer(f)
   else if(!f.cmd&&f.op===0xE6)return f.p[0]
  }}
 return {cmd,loader,serve,gone:()=>gone||!d.gatt.connected}
}
async function firstPass(l,file){
 const at=await l.cmd(0xE1),off=rd(at,0,4),len=rd(at,4,2)
 if(off+len>file.length)throw Error('Wrong update file. Nothing was changed.')
 const can=(await l.cmd(0xE2,off||len?file.slice(off,off+len):bytes(0)))[0]
 if(can)throw Error(E2[can]||'The badge refused the update ('+can+').')
 const r=await l.serve(file,p=>$('fwBar').value=p*.1)
 if(r!==0x80)throw Error('Update stopped: '+(E6[r]||'code '+r)+'. The badge still has its old firmware.')
 // The badge restarts by itself. Dropping the link here would leave it half-way.
 try{await l.cmd(0x0B,bytes(0,1),6000)}catch{}
 for(let i=0;i<40&&!l.gone();i++)await sleep(500)
}
async function secondPass(l,file){
 const r=await l.serve(file,p=>$('fwBar').value=.1+p*.9)
 if(r)throw Error('Update stopped: '+(E6[r]||'code '+r)+'. Click “Continue update” to try again.')
 try{await l.cmd(0xE7,bytes(0),3000)}catch{}
}
async function image(){
 const r=await fetch(bundle.file,{cache:'no-store'});if(!r.ok)throw Error('Could not load the firmware file.')
 const f=await r.arrayBuffer(),h=new Uint8Array(await crypto.subtle.digest('SHA-256',f))
 if(!same(h,hex(bundle.sha256)))throw Error('The firmware file is damaged. Nothing was changed.')
 return new Uint8Array(f)
}
/* v1.0.22 after v1.0.21. Anything without three numbers is from before v1.0.20. */
function isNewer(a,b){const n=v=>(/^v?(\d+)\.(\d+)\.(\d+)$/.exec(v)||[0,0,0,0]).slice(1).reduce((t,x)=>t*1000+ +x,0);return n(a)>n(b)}
function firmware(){
 $('firmware').hidden=!bundle||!(ready||stage);$('newer').hidden=true;if(!bundle)return
 const now=info?.version
 $('newer').hidden=!ready&&!stage||!stage&&!!now&&!isNewer(bundle.version,now);
 $('newTitle').textContent=stage?'Your badge is waiting to finish an update':'OpenBadge '+bundle.version+' is ready'
 $('newText').textContent=stage?'It works again once the update is done.':bundle.notes?'New: '+bundle.notes:'The update takes a few minutes and keeps your pictures.'
 $('newBtn').textContent=stage?'Continue':'Update'
 $('fw').textContent=stage?'Continue update':now===bundle.version?'Install '+bundle.version+' again':'Update to '+bundle.version
  $('fwText').textContent=stage?'Click “Continue update” and pick EC-BADGE. Keep this tab open and the badge close.'
  :(now?'The badge runs '+now+'. ':'The badge runs older firmware without gallery control. ')+'Version '+bundle.version+' is available here. The update takes a few minutes and keeps your pictures. Keep this tab open, and do not let the badge run flat.'
}
async function install(d,file){
 for(let tries=0;;tries++){let l
  try{fwSay('Connecting…');l=await link(d)}catch(e){if(tries>3||e.name==='SecurityError')throw e;await sleep(2500);continue}
  try{
   $('fwBar').hidden=false
   if(l.loader){fwSay('Installing… Do not close this tab.');await secondPass(l,file);stage='';$('fwBar').value=1;fwSay('Updated. The badge is restarting. Connect again in a few seconds.')}
   else{fwSay('Preparing the badge…');await firstPass(l,file);stage='waiting';fwSay('Step 1 of 2 done. Click “Continue update” and pick EC-BADGE again.')}
  }catch(e){otaWrite=20;throw e}finally{firmware();if(l.gone&&!l.gone()&&!stage)d.gatt.disconnect()}
  return
 }
}
$('fw').onclick=()=>run(async()=>{
 if(stage){const d=await choose(['EC-BADGE']);await install(d,await image());return}
 if(info?.charging)throw Error('Unplug the charger first.')
 if(info&&info.battery<30)throw Error('Charge the badge to at least 30% first. It is at '+info.battery+'%.')
 if(!confirm('Update the badge to '+bundle.version+'?\n\nIf it is interrupted, the badge waits in update mode until you continue.'))return
 const file=await image(),d=dev
 if(!info){stage='waiting';d.gatt.disconnect();offline();fwSay('On the badge, open Update. Then click “Continue update”.');return}
 stage='waiting'
 try{await ob(OB.update,bytes(0x55),3000)}catch(e){if(e.status){stage='';throw e}}
 for(let i=0;i<10&&d.gatt.connected;i++)await sleep(300)
 d.gatt.disconnect();offline();fwSay('The badge is switching to update mode…');await sleep(2500)
 await install(d,file)
},e=>{fwSay(e);firmware()})
fetch('firmware.json',{cache:'no-store'}).then(r=>r.ok?r.json():null).then(j=>{if(j?.version&&/^[0-9a-f]{64}$/.test(j.sha256)&&/^[\w.-]+$/.test(j.file)){bundle=j;firmware()}}).catch(()=>{})
