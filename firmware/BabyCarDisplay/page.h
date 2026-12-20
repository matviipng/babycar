// Страница обновления http://192.168.4.1/update: один или оба файла сразу, «сейчас» или «отложить».
#pragma once

const char UPDATE_PAGE[] PROGMEM = R"rawliteral(<!DOCTYPE html><html lang="ru"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>BabyCar: прошивка</title><script src="/i18n.js"></script>
<style>body{margin:0;min-height:100vh;font:16px/1.45 system-ui,sans-serif;color:#eef1f8;background:#0b0d16;padding:18px;box-sizing:border-box}
.card{max-width:520px;margin:0 auto 14px;background:#151a2b;border:1px solid #262f4d;border-radius:22px;padding:20px;box-sizing:border-box}
h2{margin:0 0 10px;font-size:24px}p{color:#98a1c0;margin:8px 0}b{color:#eef1f8}
button{width:100%;border:0;border-radius:16px;min-height:56px;padding:12px;font:inherit;font-weight:800;font-size:17px;color:#fff;background:#2b3454;margin-top:10px;cursor:pointer}
#now{background:#17a26a}button:disabled{background:#20263c!important;color:#6d769a}
.row{display:flex;justify-content:space-between;gap:12px;padding:10px 0;border-bottom:1px solid #262f4d}.row:last-child{border:0}.row span{color:#98a1c0}
.bar{height:12px;background:#262f4d;border-radius:10px;overflow:hidden;margin:16px 0 8px}.fill{height:100%;width:0;background:#2ee59d;transition:width .2s}
.note{border-radius:14px;padding:12px 14px;background:#2d2611;color:#ffd27a;margin:12px 0 2px}.msg{color:#eef1f8;min-height:1.5em;margin:4px 0}
.ok{color:#2ee59d}.bad{color:#ff6b84}a{color:#8fa0ff;text-decoration:none;font-weight:600}</style></head><body>
<div class="card">
<h2>Обновление</h2>
<div class="row"><span>Машинка</span><b id="cv">%CVER%</b></div>
<div class="row"><span>Дисплей</span><b id="dv">%DVER%</b></div>
<button id="pick">Выбрать файлы</button>
<input id="f" type="file" accept=".bin,application/octet-stream" multiple style="display:none" aria-label="Файлы прошивок">
<p id="hint">Можно сразу оба: babycar и display. Что для чего — разберусь сам.</p>
<div id="L"></div>
<div class="note" id="N" style="display:none"></div>
<button id="now" style="display:none">Обновить сейчас</button>
<button id="late" style="display:none">Отложить</button>
%SDBTN%
<div class="bar"><div class="fill" id="b"></div></div><p class="msg" id="m"></p>
</div>
<div class="card" style="text-align:center"><a href="/">← к настройкам</a><p>BabyCar · <a href="https://github.com/matviipng/babycar">matviipng</a></p></div>
<script>
const $=id=>document.getElementById(id),W=ms=>new Promise(r=>setTimeout(r,ms));
let S={on:0,e:1,chg:0,sd:0,cver:'',dver:''},F={},busy=false;
const num=v=>{const m=/^v?\d+\.\d+\.(\d+)$/.exec(v||'');return m?+m[1]:-1;};
const say=(t,c)=>{$('m').textContent=t;$('m').className='msg '+(c||'');},bar=p=>{$('b').style.width=p+'%';};
const info=q=>{const a=new AbortController(),t=setTimeout(()=>a.abort(),2500);return fetch('/upinfo'+(q||''),{signal:a.signal,cache:'no-store'}).then(r=>r.json()).finally(()=>clearTimeout(t));};
const NM={car:'Машинка',disp:'Дисплей'},cur=k=>k=='car'?S.cver:S.dver;
const fresh=k=>F[k]&&(num(cur(k))<0||num(F[k].ver)>num(cur(k)));                   // новее того, что стоит
function draw(){
 $('cv').textContent=S.cver||'неизвестно';$('dv').textContent=S.dver;
 const K=['car','disp'].filter(k=>F[k]),G=K.filter(fresh),car=G.includes('car');
 $('L').innerHTML=K.map(k=>{const n=num(F[k].ver),c=num(cur(k));return `<div class="row"><span>${NM[k]}</span><b class="${fresh(k)?'ok':'bad'}">${F[k].ver} · ${fresh(k)?'новее':n==c?'уже стоит':'старее, не поставлю'}</b></div>`;}).join('');
 let t='',now=G.length>0,late=G.length>0;
 if(G.length){
  if(S.on&&!S.e){t='Машинка едет. Сначала нажми СТОП.';now=false;}
  else if(car&&S.chg){t='Машинка на зарядке. Сними зарядку или отложи обновление.';now=false;}
  else if(car&&!S.on)t='Машинка заглушена. «Обновить сейчас» разбудит её, поставит всё и снова усыпит. «Отложить» — сохраню на карту, и дисплей спросит, когда заведёшь.';
  if(!S.sd){late=false;if(car&&!S.on)t='Машинка заглушена. «Обновить сейчас» разбудит её, поставит всё и снова усыпит. Отложить нельзя: в дисплее нет карты памяти.';}}
 $('N').textContent=t;$('N').style.display=t?'':'none';
 $('now').style.display=$('late').style.display=G.length?'':'none';$('now').disabled=busy||!now;$('late').disabled=busy||!late;$('pick').disabled=busy;}
async function take(list){say('');bar(0);
 for(const f of list){const s=new TextDecoder('latin1').decode(await f.arrayBuffer()),m=/BCFW[|](car|disp)[|](v[\d.]+)[|]/.exec(s);
  if(!m){say(f.name+': это не прошивка BabyCar','bad');continue;}
  if(!F[m[1]]||num(m[2])>=num(F[m[1]].ver))F[m[1]]={file:f,ver:m[2]};}
 draw();}
function send(url,f,t){return new Promise(r=>{say(t);bar(0);const d=new FormData();d.append('fw',f);const x=new XMLHttpRequest();x.open('POST',url);
 x.upload.onprogress=e=>{if(e.lengthComputable)bar(e.loaded/e.total*100);};x.onload=()=>r({ok:x.status==200,t:x.responseText});x.onerror=()=>r({ok:false,t:'Связь прервалась',lost:1});x.send(d);});}
async function until(f,ms){const t=Date.now();while(Date.now()-t<ms){try{S={...S,...await info()};draw();if(f())return true;}catch(e){}await W(800);}return false;}
async function runNow(){const slept=!S.on,disp=fresh('disp'),done=[];let car=fresh('car'),woke=false;
 if(car&&slept){say('Бужу машинку…');const r=await fetch('/dwake?upd=1');if(!r.ok)throw await r.text();woke=true;
  if(!await until(()=>S.on&&S.cver,15000))throw 'Машинка не отвечает';
  car=fresh('car');if(!car)done.push('на машинке уже '+S.cver);}                  // спала — версию узнали только сейчас
 if(car){
  const v=F.car.ver,r=await send('/upcar',F.car.file,'Ставлю прошивку машинки… не закрывай страницу');if(!r.ok)throw r.t;
  say('Машинка перезапускается…');if(!await until(()=>S.on&&S.cver==v,45000))throw 'Машинка не вернулась с новой версией. Дисплей не трогал, попробуй ещё раз.';
  done.push('Машинка '+v);}
 if(disp){
  const v=F.disp.ver,r=await send('/updisp',F.disp.file,'Ставлю прошивку дисплея… не закрывай страницу');if(!r.ok&&!r.lost)throw r.t;
  say('Дисплей перезапускается. Если телефон отключился — подключись к Wi-Fi машинки снова.');
  if(!await until(()=>S.dver==v,90000))throw 'Не дождался дисплея. Подключись к Wi-Fi машинки и обнови страницу: там видно версию.';
  done.push('Дисплей '+v);}
 if(woke){await W(1500);fetch('/doff').catch(()=>{});}
 bar(100);say('Готово! '+done.join(', '),'ok');}
async function runLate(){const done=[];for(const k of['car','disp'])if(fresh(k)){const r=await send('/upsd',F[k].file,'Сохраняю на карту… не закрывай страницу');if(!r.ok)throw r.t;done.push(F[k].ver);}
 bar(100);say('Отложено: '+done.join(', ')+'. Заведёшь машинку — дисплей спросит.','ok');}
const go=fn=>async()=>{if(busy)return;busy=true;draw();try{await fn();F={};}catch(e){say(typeof e=='string'?e:'Связь прервалась','bad');}busy=false;draw();};
$('pick').onclick=()=>$('f').click();$('f').onchange=()=>{take([...$('f').files]);$('f').value='';};
$('now').onclick=go(runNow);$('late').onclick=go(runLate);
if($('gsd'))$('gsd').onclick=()=>{const b=$('gsd');b.disabled=true;say('Ставлю с карты… ~30 с, не закрывай страницу');
 fetch('/dsdupd').then(r=>r.text()).then(t=>{say(t);b.style.display='none';}).catch(()=>{say('Связь прервалась — посмотри на дисплей','bad');b.disabled=false;});};
info('?sd=1').then(j=>{S=j;draw();}).catch(()=>{});setInterval(()=>{if(!busy&&!document.hidden)info().then(j=>{if(!busy){S={...S,...j};draw();}}).catch(()=>{});},2000);
</script></body></html>
)rawliteral";
