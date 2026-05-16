#include <WiFi.h>
#include <WebServer.h>

#define TRIG_PIN 5
#define ECHO_PIN 3
#define LED_PIN 8  // встроенный синий светодиод ESP32-C3 Super Mini

const char* AP_SSID = "HC-SR04";
const char* AP_PASS = "12345678";

const float DETECT_THRESHOLD = 100.0;
const float CHANGE_THRESHOLD = 5.0;
float lastDistance = -1;

bool sensorConnected = false;
int noResponseCount = 0;

struct Reading {
  float distance;
  bool detected;
  bool changed;
  bool sensorOk;
  String time;
};

Reading readings[100];
int readingCount = 0;
int readingIndex = 0;

WebServer server(80);

void blinkLED(int times, int ms) {
  for (int i = 0; i < times; i++) {
    digitalWrite(LED_PIN, LOW);  // LOW = включён на ESP32-C3
    delay(ms);
    digitalWrite(LED_PIN, HIGH);
    delay(ms);
  }
}

float measureDistance() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000);
  if (duration == 0) return -1;
  return duration / 58.0;
}

void addReading(float distance, bool detected, bool changed, bool sensorOk) {
  unsigned long ms = millis();
  unsigned long s = ms / 1000;
  String t = String((s / 3600) % 24) + ":" +
             (((s / 60) % 60) < 10 ? "0" : "") + String((s / 60) % 60) + ":" +
             ((s % 60) < 10 ? "0" : "") + String(s % 60);
  readings[readingIndex] = {distance, detected, changed, sensorOk, t};
  readingIndex = (readingIndex + 1) % 100;
  if (readingCount < 100) readingCount++;
}

const char HTML_PAGE[] PROGMEM = R"rawhtml(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>HC-SR04</title>
<style>
  :root {
    --bg:#0b0c0f;--panel:#111318;--border:#1f2229;--border2:#2a2d38;
    --text:#c9d1e0;--muted:#5a6070;--accent:#00c8ff;--accent2:#ff5c7a;
    --accent3:#a3e635;--err:#ff4d4d;
  }
  *{box-sizing:border-box;margin:0;padding:0}
  body{background:var(--bg);color:var(--text);font-family:'Courier New',monospace;font-size:13px;min-height:100vh}

  .topbar{display:flex;align-items:center;justify-content:space-between;padding:10px 16px;border-bottom:1px solid var(--border);background:var(--panel);flex-wrap:wrap;gap:8px}
  .topbar-left{display:flex;align-items:center;gap:12px}
  .logo{font-size:11px;font-weight:bold;letter-spacing:3px;color:var(--accent);text-transform:uppercase}
  .divider{width:1px;height:16px;background:var(--border2)}
  .breadcrumb{color:var(--muted);font-size:11px;letter-spacing:1px}
  .status-dot{width:7px;height:7px;border-radius:50%;background:var(--accent3);animation:pulse 2s infinite}
  .status-dot.err{background:var(--err);animation:pulse-err 0.5s infinite}
  .status-text{font-size:11px;color:var(--accent3);letter-spacing:1px}
  .status-text.err{color:var(--err)}
  @keyframes pulse{0%,100%{opacity:1}50%{opacity:0.4}}
  @keyframes pulse-err{0%,100%{opacity:1}50%{opacity:0.3}}

  .sensor-error{display:none;background:rgba(255,77,77,0.1);border:1px solid var(--err);border-radius:4px;padding:10px 16px;margin:12px 16px;font-size:12px;color:var(--err);letter-spacing:1px}
  .sensor-error.show{display:block}

  .layout{display:grid;grid-template-columns:200px 1fr;gap:1px;background:var(--border);min-height:calc(100vh - 41px)}
  @media(max-width:600px){
    .layout{grid-template-columns:1fr;grid-template-rows:auto 1fr}
    .sidebar{flex-direction:row;flex-wrap:wrap;gap:8px;padding:12px}
    .sidebar-label{width:100%;margin-top:4px}
    .metric-card{flex:1;min-width:120px}
    .badge{width:100%}
    .stat-section{width:100%}
  }

  .sidebar{background:var(--panel);padding:16px;display:flex;flex-direction:column;gap:6px}
  .sidebar-label{font-size:10px;letter-spacing:2px;color:var(--muted);text-transform:uppercase;margin-bottom:2px;margin-top:8px}
  .sidebar-label:first-child{margin-top:0}
  .metric-card{background:var(--bg);border:1px solid var(--border2);border-radius:4px;padding:10px}
  .metric-label{font-size:10px;color:var(--muted);letter-spacing:1px;margin-bottom:4px}
  .metric-value{font-size:26px;font-weight:bold;color:var(--accent);line-height:1;transition:all 0.3s}
  .metric-unit{font-size:12px;color:var(--muted);margin-left:3px}
  .badge{display:inline-flex;align-items:center;gap:6px;padding:5px 10px;border-radius:3px;font-size:11px;letter-spacing:1px;font-weight:bold;border:1px solid transparent;min-height:28px}
  .badge-move{background:rgba(255,92,122,0.1);border-color:var(--accent2);color:var(--accent2);animation:flash 0.4s ease}
  .badge-idle{background:rgba(90,96,112,0.1);border-color:var(--border2);color:var(--muted)}
  .badge-err{background:rgba(255,77,77,0.1);border-color:var(--err);color:var(--err)}
  @keyframes flash{0%{opacity:0}100%{opacity:1}}
  .stat-row{display:flex;justify-content:space-between;align-items:center;padding:4px 0;border-bottom:1px solid var(--border)}
  .stat-row:last-child{border-bottom:none}
  .stat-key{color:var(--muted);font-size:11px}
  .stat-val{color:var(--text);font-size:11px}

  .main{background:var(--bg)}
  .charts-area{padding:12px 16px;display:flex;flex-direction:column;gap:12px}
  .panel{background:var(--panel);border:1px solid var(--border);border-radius:4px;overflow:hidden}
  .panel-header{display:flex;align-items:center;justify-content:space-between;padding:8px 12px;border-bottom:1px solid var(--border);background:rgba(255,255,255,0.02)}
  .panel-title{font-size:11px;color:var(--muted);letter-spacing:2px;text-transform:uppercase}
  .panel-tag{font-size:10px;padding:2px 7px;border-radius:2px;background:rgba(0,200,255,0.08);color:var(--accent);border:1px solid rgba(0,200,255,0.2)}
  canvas{display:block;width:100%!important}
  .table-panel{background:var(--panel);border:1px solid var(--border);border-radius:4px;overflow:hidden}
  table{width:100%;border-collapse:collapse;table-layout:fixed}
  thead tr{background:rgba(255,255,255,0.03);border-bottom:1px solid var(--border2)}
  th{padding:8px 12px;text-align:left;font-size:10px;letter-spacing:2px;color:var(--muted);text-transform:uppercase;font-weight:normal}
  td{padding:6px 12px;font-size:12px;color:var(--text);border-bottom:1px solid var(--border);overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
  tr:last-child td{border-bottom:none}
  tr:hover td{background:rgba(255,255,255,0.02)}
  .td-time{color:var(--muted);font-size:11px}
  .td-dist{color:var(--accent)}
  .td-move-yes{color:var(--accent2)}
  .td-move-no{color:var(--border2)}
  .td-err{color:var(--err)}
</style>
</head>
<body>
<div class="topbar">
  <div class="topbar-left">
    <div class="logo">HC-SR04</div>
    <div class="divider"></div>
    <div class="breadcrumb">SENSOR / DASHBOARD</div>
  </div>
  <div class="topbar-left">
    <div class="status-dot" id="sdot"></div>
    <div class="status-text" id="stxt">LIVE</div>
  </div>
</div>

<div class="sensor-error" id="sensor-err">
  &#9888; ДАТЧИК НЕ ОТВЕЧАЕТ — ПРОВЕРЬТЕ ПОДКЛЮЧЕНИЕ
</div>

<div class="layout">
  <div class="sidebar">
    <div class="sidebar-label">Расстояние</div>
    <div class="metric-card">
      <div class="metric-label">ТЕКУЩЕЕ</div>
      <div class="metric-value" id="dist-val">—<span class="metric-unit">см</span></div>
    </div>
    <div class="metric-card">
      <div class="metric-label">МИН / МАКС</div>
      <div style="display:flex;gap:8px;align-items:baseline">
        <span style="font-size:16px;color:#a3e635" id="dist-min">—</span>
        <span style="color:var(--muted);font-size:10px">/</span>
        <span style="font-size:16px;color:var(--accent2)" id="dist-max">—</span>
        <span style="color:var(--muted);font-size:10px">см</span>
      </div>
    </div>
    <div class="sidebar-label">Состояние</div>
    <div class="badge badge-idle" id="move-badge">— ПОКОЙ</div>
    <div class="sidebar-label">Статистика</div>
    <div class="metric-card stat-section">
      <div class="stat-row"><span class="stat-key">ИЗМЕРЕНИЙ</span><span class="stat-val" id="st-count">0</span></div>
      <div class="stat-row"><span class="stat-key">ДВИЖЕНИЙ</span><span class="stat-val" id="st-moves">0</span></div>
      <div class="stat-row"><span class="stat-key">ПЕРИОД</span><span class="stat-val">500 мс</span></div>
      <div class="stat-row"><span class="stat-key">ПОРОГ</span><span class="stat-val">5 см</span></div>
    </div>
  </div>

  <div class="main">
    <div class="charts-area">
      <div class="panel">
        <div class="panel-header"><span class="panel-title">Расстояние</span><span class="panel-tag">см</span></div>
        <canvas id="chartDist" height="90"></canvas>
      </div>
      <div class="panel">
        <div class="panel-header"><span class="panel-title">Движение</span><span class="panel-tag">0 / 1</span></div>
        <canvas id="chartMove" height="50"></canvas>
      </div>
      <div class="table-panel">
        <div class="panel-header"><span class="panel-title">История</span><span class="panel-tag">последние 20</span></div>
        <table>
          <thead><tr><th style="width:30%">Время</th><th style="width:35%">Расст., см</th><th style="width:35%">Движение</th></tr></thead>
          <tbody id="tbody"></tbody>
        </table>
      </div>
    </div>
  </div>
</div>

<script>
function drawChart(canvas,values,times,minY,maxY,color,bgColor,stepped){
  const ctx=canvas.getContext('2d');
  const W=canvas.offsetWidth||300;const H=canvas.height;
  canvas.width=W;ctx.clearRect(0,0,W,H);
  const pad={left:44,right:12,top:8,bottom:22};
  const cw=W-pad.left-pad.right;const ch=H-pad.top-pad.bottom;
  const range=maxY-minY||1;const steps=stepped?1:4;
  for(let i=0;i<=steps;i++){
    const y=pad.top+(ch/steps)*i;
    ctx.strokeStyle='#1f2229';ctx.lineWidth=1;ctx.setLineDash([3,5]);
    ctx.beginPath();ctx.moveTo(pad.left,y);ctx.lineTo(W-pad.right,y);ctx.stroke();
    ctx.setLineDash([]);
    const val=maxY-(range/steps)*i;
    ctx.fillStyle='#5a6070';ctx.font='10px Courier New';ctx.textAlign='right';
    ctx.fillText(stepped?(i===0?'движ':'покой'):val.toFixed(0),pad.left-4,y+4);
  }
  if(values.length<2)return;
  const xStep=cw/(values.length-1);const yScale=ch/range;
  const every=Math.ceil(values.length/6);
  ctx.fillStyle='#5a6070';ctx.font='9px Courier New';ctx.textAlign='center';
  for(let i=0;i<times.length;i+=every)ctx.fillText(times[i],pad.left+i*xStep,H-4);
  ctx.beginPath();
  ctx.moveTo(pad.left,pad.top+ch-(values[0]-minY)*yScale);
  for(let i=1;i<values.length;i++){
    const x=pad.left+i*xStep;const y=pad.top+ch-(values[i]-minY)*yScale;
    if(stepped){ctx.lineTo(x,pad.top+ch-(values[i-1]-minY)*yScale);}
    ctx.lineTo(x,y);
  }
  ctx.lineTo(pad.left+(values.length-1)*xStep,pad.top+ch);
  ctx.lineTo(pad.left,pad.top+ch);ctx.closePath();
  const grad=ctx.createLinearGradient(0,pad.top,0,pad.top+ch);
  grad.addColorStop(0,bgColor);grad.addColorStop(1,'rgba(0,0,0,0)');
  ctx.fillStyle=grad;ctx.fill();
  ctx.beginPath();ctx.strokeStyle=color;ctx.lineWidth=1.5;
  ctx.moveTo(pad.left,pad.top+ch-(values[0]-minY)*yScale);
  for(let i=1;i<values.length;i++){
    const x=pad.left+i*xStep;const y=pad.top+ch-(values[i]-minY)*yScale;
    if(stepped){ctx.lineTo(x,pad.top+ch-(values[i-1]-minY)*yScale);}
    ctx.lineTo(x,y);
  }
  ctx.stroke();
  const lx=pad.left+(values.length-1)*xStep;
  const ly=pad.top+ch-(values[values.length-1]-minY)*yScale;
  ctx.beginPath();ctx.arc(lx,ly,3,0,Math.PI*2);ctx.fillStyle=color;ctx.fill();
}

let lastTime='';
async function update(){
  try{
    const res=await fetch('/api/readings');const data=await res.json();
    if(!data.length)return;
    const last=data[data.length-1];
    if(last.time===lastTime)return;
    lastTime=last.time;

    const errBanner=document.getElementById('sensor-err');
    const sdot=document.getElementById('sdot');
    const stxt=document.getElementById('stxt');
    const badge=document.getElementById('move-badge');

    if(!last.sensorOk){
      errBanner.classList.add('show');
      sdot.classList.add('err');stxt.classList.add('err');stxt.textContent='НЕТ ДАТЧИКА';
      document.getElementById('dist-val').innerHTML='—<span style="font-size:12px;color:var(--muted);margin-left:3px">см</span>';
      badge.className='badge badge-err';badge.textContent='! ОШИБКА';
      return;
    }else{
      errBanner.classList.remove('show');
      sdot.classList.remove('err');stxt.classList.remove('err');stxt.textContent='LIVE';
    }

    document.getElementById('dist-val').innerHTML=last.distance+'<span style="font-size:12px;color:var(--muted);margin-left:3px">см</span>';
    const okReadings=data.filter(r=>r.sensorOk);
    if(okReadings.length){
      const dists=okReadings.map(r=>r.distance);
      document.getElementById('dist-min').textContent=Math.min(...dists).toFixed(1);
      document.getElementById('dist-max').textContent=Math.max(...dists).toFixed(1);
    }
    document.getElementById('st-count').textContent=data.length;
    document.getElementById('st-moves').textContent=data.filter(r=>r.changed).length;

    if(last.changed){
      badge.className='badge badge-move';badge.textContent='\u26A1 ДВИЖЕНИЕ';
      setTimeout(()=>{badge.className='badge badge-idle';badge.textContent='\u2014 ПОКОЙ';},2000);
    }

    const slice=data.filter(r=>r.sensorOk).slice(-60);
    if(slice.length>=2){
      const dv=slice.map(r=>r.distance);
      const mv=slice.map(r=>r.changed?1:0);
      const tv=slice.map(r=>r.time);
      drawChart(document.getElementById('chartDist'),dv,tv,0,Math.max(...dv,20),'#00c8ff','rgba(0,200,255,0.12)',false);
      drawChart(document.getElementById('chartMove'),mv,tv,0,1,'#ff5c7a','rgba(255,92,122,0.12)',true);
    }

    document.getElementById('tbody').innerHTML=[...data].reverse().slice(0,20).map(r=>
      '<tr><td class="td-time">'+r.time+'</td>'+
      (r.sensorOk
        ?'<td class="td-dist">'+r.distance+'</td><td class="'+(r.changed?'td-move-yes':'td-move-no')+'">'+(r.changed?'\u25CF ДВИЖЕНИЕ':'\u00B7')+'</td>'
        :'<td class="td-err" colspan="2">нет сигнала</td>'
      )+'</tr>'
    ).join('');
  }catch(e){}
}
setInterval(update,500);update();
</script>
</body>
</html>
)rawhtml";

void handleRoot(){server.send_P(200,"text/html",HTML_PAGE);}

void handleReadings(){
  String json="[";
  int start=readingCount<100?0:readingIndex;
  for(int i=0;i<readingCount;i++){
    int idx=(start+i)%100;
    if(i>0)json+=",";
    json+="{\"distance\":"+String(readings[idx].distance,1)+
          ",\"detected\":"+(readings[idx].detected?"true":"false")+
          ",\"changed\":"+(readings[idx].changed?"true":"false")+
          ",\"sensorOk\":"+(readings[idx].sensorOk?"true":"false")+
          ",\"time\":\""+readings[idx].time+"\"}";
  }
  json+="]";
  server.send(200,"application/json",json);
}

void setup(){
  Serial.begin(115200);
  delay(1000);
  pinMode(TRIG_PIN,OUTPUT);
  pinMode(ECHO_PIN,INPUT);
  pinMode(LED_PIN,OUTPUT);
  digitalWrite(LED_PIN,HIGH); // выключен по умолчанию

  WiFi.softAP(AP_SSID,AP_PASS);
  Serial.println("AP: "+String(AP_SSID));
  Serial.println("IP: "+WiFi.softAPIP().toString());

  server.on("/",handleRoot);
  server.on("/api/readings",handleReadings);
  server.begin();
}

void loop(){
  server.handleClient();

  float distance=measureDistance();

  if(distance==-1){
    noResponseCount++;
    sensorConnected=(noResponseCount<3);
    Serial.println("Датчик не отвечает");
    addReading(-1,false,false,false);
    lastDistance=-1;
    delay(500);
    return;
  }

  noResponseCount=0;
  sensorConnected=true;

  bool detected=distance<DETECT_THRESHOLD;
  bool changed=(lastDistance!=-1)&&(abs(distance-lastDistance)>CHANGE_THRESHOLD);

  if(changed){
    blinkLED(3,100); // 3 мигания при обнаружении движения
  }

  Serial.printf("Расстояние: %.1f см | %s%s\n",
    distance,
    detected?"ОБЪЕКТ ОБНАРУЖЕН":"объект далеко",
    changed?" | ДВИЖЕНИЕ":"");

  addReading(distance,detected,changed,true);
  lastDistance=distance;
  delay(500);
}