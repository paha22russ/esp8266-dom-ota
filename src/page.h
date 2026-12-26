const char PAGE[] PROGMEM=R"HTML(<!doctype html><html lang="ru"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>ESP · Контроллер</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:1080px;padding:22px;background:#0c141c;color:#ecf5f7;font:16px system-ui}header,nav,.row{display:flex;align-items:center;gap:8px;flex-wrap:wrap}header{justify-content:space-between}b{color:#71e6c1}nav{margin:22px 0}button,.btn,input,select{font:inherit;border:1px solid #334455;background:#101923;color:inherit;border-radius:10px;padding:11px;min-width:0}button,.btn{cursor:pointer}button:hover,.active,.go{background:#75e4c4;color:#09241e}input,select{width:100%;margin-top:5px}input[type=checkbox]{width:auto;accent-color:#75e4c4}article{border:1px solid #2a3948;border-radius:16px;padding:18px;background:#14212d;margin:9px 0;overflow-wrap:anywhere}label,p,small{color:#b0c1ce;font-size:14px}label{display:block;margin:6px 0}h2,h3{margin:5px 0 12px}.grid,.cards{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,210px),1fr));gap:10px}.cards{grid-template-columns:repeat(auto-fit,minmax(min(100%,300px),1fr))}strong{font-size:30px;display:block;margin:8px 0}footer{position:sticky;bottom:0;background:#0c141cf5;padding:12px 0}#note{color:#ffcb86}section[hidden],footer[hidden]{display:none}
</style><header><h2><b>●</b> ESP Universal Controller</h2><small id="link">Подключение…</small></header><nav></nav><div id="note"></div><main></main><footer hidden><button class="go" onclick="save()">Сохранить и перезапустить</button></footer>
<script>
const $=s=>document.querySelector(s),esc=x=>String(x??'').replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('"','&quot;')
let c,s,tab=0,dirty=false
async function api(url,data){
 let r=await fetch('/'+url,{headers:{'X-ESP':'1','Content-Type':'application/json'},method:data?'POST':'GET',body:data?JSON.stringify(data):undefined,cache:'no-store'})
 if(!r.ok)throw Error(await r.text()||r.status)
 return data?await r.text():r.json()
}
const titles=['Главная','Датчики','Реле','Wi-Fi','MQTT','Обновления','Система']
function show(i){tab=i;document.querySelectorAll('section').forEach((e,n)=>e.hidden=n!=i);document.querySelectorAll('nav button').forEach((e,n)=>e.className=i==n?'active':'');$('footer').hidden=i<1||i>4}
function input(k,title,t='text',opts){
 let x=k.split('.').reduce((a,b)=>a?.[b],c)
 return '<label>'+title+(opts?'<select data-k="'+k+'">'+opts.map(([v,l])=>'<option value="'+esc(v)+'" '+(v==x?'selected':'')+'>'+esc(l)+'</option>').join('')+'</select>':'<input autocomplete="off" data-k="'+k+'" type="'+t+'" '+(t=='checkbox'?(x?'checked':''):'value="'+esc(x)+'"')+'>')+'</label>'
}
document.oninput=e=>{let a=e.target,k=a.dataset.k;if(!k)return;let p=k.split('.'),key=p.pop(),o=p.reduce((b,i)=>b[i],c);o[key]=a.type=='checkbox'?a.checked:typeof o[key]=='number'?+a.value:a.value;dirty=true}
const card=(t,x)=>'<article><h3>'+esc(t)+'</h3><div class="grid">'+x+'</div></article>'
function render(){
 let ids=[['','Нет привязки'],...[...new Set([...s.found,...c.probes.map(p=>p.id),...c.relays.map(r=>r.id)].filter(Boolean))].map(id=>[id,id])]
 $('nav').innerHTML=titles.map((t,i)=>'<button onclick="show('+i+')">'+t+'</button>').join('')
 $('main').innerHTML=titles.map((t,i)=>'<section id="p'+i+'"></section>').join('')
 $('#p1').innerHTML='<button onclick="scan()">Найти DS18B20</button> <small>GPIO4 · D2 · найдено '+s.found.length+'</small>'+c.probes.map((p,i)=>{
 let k='probes.'+i+'.';return card('Датчик '+(i+1),input(k+'id','Адрес','',ids)+input(k+'name','Название')+input(k+'period','Опрос, с · 2–3600','number')+input(k+'offset','Поправка, °C','number')+input(k+'topic','Топик MQTT'))}).join('')
 $('#p2').innerHTML='<p>Гистерезис делится поровну выше и ниже уставки. При ошибке датчика реле выключится.</p>'+c.relays.map((r,i)=>{
 let k='relays.'+i+'.';return card('Канал '+(i+1),input(k+'name','Название')+input(k+'mode','Режим','',['Отключено','Ручной','Импульс','Нагрев','Охлаждение'].map((l,v)=>[v,l]))+input(k+'pin','Выход','',[[5,'D1 · GPIO5'],[14,'D5 · GPIO14'],[12,'D6 · GPIO12'],[13,'D7 · GPIO13']])+input(k+'id','Датчик','',ids)+input(k+'target','Уставка, °C','number')+input(k+'gap','Гистерезис, °C','number')+input(k+'pulse','Импульс, с','number')+input(k+'topic','Базовый топик MQTT')+input(k+'invert','Активный низкий уровень ','checkbox')+input(k+'onBoot','Включать при старте (ручной) ','checkbox'))}).join('')
 $('#p3').innerHTML='<p>Приоритет сверху вниз. Пустое поле сохраняет пароль только для прежнего SSID в той же строке. Для открытой сети отметьте сброс. Через минуту без связи появится ESP-Setup.</p>'+c.nets.map((w,i)=>{let k='nets.'+i+'.';return card('Сеть '+(i+1),input(k+'ssid','SSID')+input(k+'pass',w.saved?'Пароль сохранён':'Пароль','password')+input(k+'clear','Сбросить пароль ','checkbox'))}).join('')
 $('#p4').innerHTML=card('MQTT · TCP',input('host','Брокер (пусто — отключён)')+input('port','Порт','number')+input('user','Логин')+input('password','Пароль (повторите при смене брокера)','password')+input('clear','Сбросить пароль ','checkbox'))+'<p>Для реле добавьте к базовому топику /set для команд ON или OFF и /state для состояния. Не используйте retained для команд. Соединение без TLS, используйте доверенную сеть.</p>'
 show(tab);live()
}
function live(){
 if(document.activeElement?.type==='file')return
 $('#link').textContent=s.ssid+' · '+s.ip+' · v'+s.v
 $('#p0').innerHTML='<div class="cards">'+card('Wi-Fi',esc(s.ssid)+' · '+s.rssi+' дБм')+card('MQTT',s.mqtt?'На связи':'Нет подключения')+'</div><h2>Температура</h2><div class="cards">'+(c.probes.map((p,i)=>p.id?card(p.name||p.id,'<strong>'+(s.temp[i]??'—')+' °C</strong>'):'').join('')||'<p>Привяжите адреса во вкладке «Датчики».</p>')+'</div><h2>Реле</h2><div class="cards">'+c.relays.map((r,i)=>card(r.name||'Реле '+(i+1),!r.mode?'Отключено':(s.state[i]?'Включено':'Выключено')+(r.mode<=2?'<button onclick="act(\'switch?i='+i+'&on='+Number(!s.state[i])+'\')">'+(s.state[i]?'Выключить':'Включить')+'</button>':' · Авто'))).join('')+'</div>'
 $('#p5').innerHTML=card('Версия '+s.v,(s.trial?'Проверка Wi-Fi':esc(s.message))+' · GitHub '+(s.remote||'—'))+'<button onclick="act(\'check\')">Проверить</button> '+(s.backup?'<button onclick="if(confirm(\'Вернуть прежнюю версию?\'))act(\'rollback\')">Откат на v'+s.backup+'</button>':'')+(s.blocked?'<p>Заблокирована v'+s.blocked+'</p>':'')
 $('#p6').innerHTML=card('Система','Работает '+s.up+' с · свободно '+s.heap+' Б · '+esc(s.reset))+card('Журнал',s.log.map(esc).join('<br>'))+'<button onclick="backup()">Скачать настройки</button> <label>Восстановить JSON<input type="file" onchange="restore(this)"></label><p>Пароли в копию не входят.</p><button id="restart">Перезагрузить плату</button>'
}
document.addEventListener('click',async e=>{if(e.target.id=='restart'&&confirm('Перезагрузить плату?')){await api('restart',{});setTimeout(()=>location.reload(),8500)}})
function backup(){let a=document.createElement('a'),b=structuredCloneSafe();a.href=URL.createObjectURL(new Blob([JSON.stringify(b,null,2)]));a.download='esp.json';a.click();URL.revokeObjectURL(a.href)}
function structuredCloneSafe(){let b=JSON.parse(JSON.stringify(c));b.password='';b.nets.forEach(w=>w.pass='');return b}
async function restore(el){c=JSON.parse(await el.files[0].text());dirty=true;tab=3;render()}
async function poll(){s=await api('status');live();$('#note').textContent=''}
async function act(url){await api(url,{});await poll()}
async function scan(){await act('scan');render()}
async function save(){if(!confirm('Сохранить все разделы и перезапустить устройство?'))return;await api('save',c);dirty=false;$('#note').textContent='Перезапуск…';setTimeout(()=>location.reload(),8500)}
window.onunhandledrejection=e=>$('#note').textContent=e.reason.message
async function start(){c=await api('config');s=await api('status');render();setInterval(()=>{if(!dirty&&!document.hidden)poll().catch(()=>$('#note').textContent='Ожидаем связь…')},6000)}
start()
</script></html>)HTML";
