// Перевод страницы на лету: в коде всё по-русски, здесь каждый текст заменяется по словарю (tools/i18n/strings.txt).
// Словарь отдаёт /lang.json: {"l":"es","e":{хеш русской строки: перевод},"p":[[шаблон с {}, перевод]]}; для русского — {"l":"ru"}.
(()=>{
const CYR=/[А-Яа-яЁё]/,SEP='·';
let E=null,P=[],U=null,code='ru';
const src=new WeakMap(),out=new WeakMap();                 // узел -> русский текст и то, что мы в него записали
const hash=s=>{let h=2166136261;for(let i=0;i<s.length;i++)h=Math.imul(h^s.charCodeAt(i),16777619)>>>0;return h.toString(36);};
const UNITS={uk:{'км/ч':'км/год','мин':'хв','ч':'год'},en:{'км/ч':'km/h','мВ':'mV','мин':'min','км':'km','В':'V','с':'s','ч':'h'}};UNITS.es=UNITS.en;
const esc=s=>s.replace(/[.*+?^${}()|[\]\\]/g,'\\$&');
function load(d){code=d.l||'ru';E=d.e||null;U=UNITS[code];P=(d.p||[]).map(([k,t])=>[new RegExp('^'+k.split('{}').map(esc).join('([\\s\\S]*?)')+'$'),t,k.replace(/\{\}/g,'').length<5?1:0]);document.documentElement.lang=code;}
function tr(s){if(!E||!CYR.test(s))return s;const m=s.match(/^(\s*)([\s\S]*?)(\s*)$/);return m[1]+one(m[2])+m[3];}
function pats(s,short){for(const[re,t,k]of P)if(k==short){const m=s.match(re);if(m){let i=1;return t.replace(/\{\}/g,()=>tr(m[i++]));}}return null;}
function one(s){
 const x=E[hash(s)];if(x!==undefined)return x;
 if(s.includes(SEP))return s.split(SEP).map(tr).join(SEP);
 const a=pats(s,0);if(a!==null)return a;
 const part=(p,j)=>p.length>1&&p.some(x=>tr(x)!==x)?p.map(tr).join(j):null;
 return part(s.replace(/([.!?]) (?=[А-ЯЁ«])/g,'$1\u0001').split('\u0001'),' ')??pats(s,1)??part(s.split(', '),', ')??
  s.replace(/(\d) (км\/ч|мВ|мин|км|В|с|ч)(?![А-Яа-яё])/g,(m,d,u)=>d+' '+(U[u]||u));}
function text(n){const v=n.data,p=n.parentNode;if(p&&(p.nodeName=='SCRIPT'||p.nodeName=='STYLE'))return;
 const base=out.has(n)&&out.get(n)===v?src.get(n):v,t=tr(base);src.set(n,base);out.set(n,t);if(t!==v)n.data=t;}
function attrs(el){for(const a of['placeholder','aria-label','title']){const v=el.getAttribute&&el.getAttribute(a);if(v==null)continue;
 const k='_i_'+a;if(el[k]===undefined||el[k+'o']!==v)el[k]=v;const t=tr(el[k]);el[k+'o']=t;if(t!==v)el.setAttribute(a,t);}}
function walk(r){if(r.nodeType==3)return text(r);if(r.nodeType!=1&&r.nodeType!=9)return;
 if(r.nodeType==1)attrs(r);const w=document.createTreeWalker(r,NodeFilter.SHOW_TEXT|NodeFilter.SHOW_ELEMENT);while(w.nextNode()){const n=w.currentNode;n.nodeType==3?text(n):attrs(n);}}
const ask=window.confirm.bind(window);window.confirm=q=>ask(tr(q));
const start=()=>{walk(document);document.title=tr(document.title);
 new MutationObserver(l=>{if(E)for(const m of l){if(m.type=='characterData')text(m.target);else m.addedNodes.forEach(walk);}}).observe(document,{subtree:true,childList:true,characterData:true});};
const q=new URLSearchParams(location.search),demo=location.protocol=='file:'||q.has('demo');
let saved='';try{saved=localStorage.getItem('lang')||'';}catch(e){}
const url=l=>demo?(l&&l!='ru'?'lang-'+l+'.json':''):'/lang.json'+(l?'?l='+l:'');
const get=l=>{const u=url(l);return u?window._f(u).then(r=>r.json()):Promise.resolve({l:'ru'});};
window._f=window.fetch.bind(window);                       // до подмены в демо-режиме
window.tr=tr;window.langNow=()=>code;
window.setLang=l=>get(l).then(d=>{load(d);try{localStorage.setItem('lang',l);}catch(e){}walk(document);return code;});
// словарь приходит за доли секунды: пока его нет — страницу не показываем, чтобы не мигала русским. Не пришёл — по-русски.
const H=document.documentElement.style;H.visibility='hidden';
const ready=new Promise(r=>document.readyState=='loading'?addEventListener('DOMContentLoaded',r):r());
Promise.race([get(demo?q.get('lang')||'ru':saved).then(load),new Promise(r=>setTimeout(r,2500))]).catch(()=>{}).then(()=>ready).then(()=>{start();H.visibility='';});
})();
