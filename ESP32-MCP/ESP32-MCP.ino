#include <WiFi.h>
#include <WebSocketMCP.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <vector>
#include <algorithm>

#define FAN 2
#define LIGHT1 4
#define LIGHT2 18
#define LIGHT3 5    // S3: GPIO19 e o USB nativo; usei o GPIO5 na luz 3

// Botao BOOT da placa (GPIO 0). Segure por ~2 s logo apos ligar para reconfigurar.
#define CONFIG_BUTTON 0

// Nome da rede Wi-Fi temporaria criada pelo ESP32 no modo de configuracao.
#define AP_NAME "ESP32-MCP-Setup"

// Tempo maximo que o modo de configuracao fica aberto sem salvar (10 min).
#define PORTAL_TIMEOUT_MS (10UL * 60UL * 1000UL)

// ============================================================================
//  CONFIGURACAO LOCAL (salva na memoria flash do ESP32, nao no codigo)
//  Wi-Fi, senha e codigo do Xiaozhi sao digitados pela pagina do celular.
// ============================================================================
Preferences prefs;
WebServer server(80);
DNSServer dnsServer;

String wifiSsid = "";
String wifiPass = "";
String mcpEndpoint = "";
String scannedNetworks = "[]";

bool portalActive = false;
bool portalRestartPending = false;
unsigned long portalStart = 0;
unsigned long portalRestartAt = 0;
unsigned long wifiLostAt = 0;

// Declaradas antes para poderem ser usadas mais acima no arquivo
String jsonEscape(const String& s);
String buildEndpoint(String raw);

// Pagina de configuracao com visual de aplicativo (HTML/CSS/JS embutidos)
static const char PORTAL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#070d1a">
<title>ESP32 MCP</title>
<style>
:root{--bg:#070d1a;--line:rgba(255,255,255,.12);--txt:#f1f5f9;--mut:#94a3b8;--ok:#34d399;--accent:#22d3ee;--accent2:#34d399;--danger:#fb7185}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Inter,sans-serif;color:var(--txt);background:radial-gradient(1200px 600px at 15% -10%,#155e75 0%,transparent 55%),radial-gradient(900px 600px at 110% 10%,#065f46 0%,transparent 50%),var(--bg);min-height:100dvh;display:flex;align-items:flex-start;justify-content:center;padding:28px 18px 36px}
.app{width:100%;max-width:420px}
.hero{display:flex;align-items:center;gap:14px;margin:4px 2px 22px}
.logo{width:56px;height:56px;border-radius:18px;background:linear-gradient(135deg,var(--accent),var(--accent2));display:flex;align-items:center;justify-content:center;box-shadow:0 12px 30px rgba(34,211,238,.35);flex:none}
.logo svg{width:30px;height:30px}
.hero h1{margin:0;font-size:22px;letter-spacing:.2px}
.hero p{margin:3px 0 0;color:var(--mut);font-size:13.5px}
.card{background:linear-gradient(180deg,rgba(255,255,255,.09),rgba(255,255,255,.04));border:1px solid var(--line);border-radius:26px;padding:22px 20px 20px;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);box-shadow:0 24px 60px rgba(0,0,0,.45)}
.badge{display:inline-flex;align-items:center;gap:7px;font-size:12px;font-weight:600;letter-spacing:.4px;text-transform:uppercase;color:#a5f3fc;background:rgba(34,211,238,.12);border:1px solid rgba(34,211,238,.3);padding:6px 11px;border-radius:999px;margin-bottom:14px}
.badge i{width:7px;height:7px;border-radius:50%;background:var(--ok);box-shadow:0 0 10px var(--ok);animation:pulse 1.6s infinite}
@keyframes pulse{50%{opacity:.35}}
.card h2{margin:0 0 4px;font-size:19px}
.card .sub{margin:0 0 20px;color:var(--mut);font-size:13.5px;line-height:1.45}
.field{margin-bottom:16px}
.field label{display:block;font-size:13px;font-weight:600;color:#cbd5e1;margin-bottom:7px}
.control{display:flex;align-items:center;background:rgba(2,6,23,.55);border:1px solid var(--line);border-radius:15px;padding:0 4px 0 14px;transition:border-color .2s,box-shadow .2s}
.control:focus-within{border-color:rgba(34,211,238,.7);box-shadow:0 0 0 4px rgba(34,211,238,.14)}
.control>svg{width:18px;height:18px;color:var(--mut);flex:none}
.control input{flex:1;min-width:0;background:transparent;border:0;outline:0;color:var(--txt);font-size:16px;padding:14px 10px;font-family:inherit}
.control input::placeholder{color:#64748b}
.control input.mono{font-family:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;font-size:13px;letter-spacing:.2px}
.iconbtn{border:0;background:transparent;color:var(--mut);width:42px;height:42px;border-radius:11px;display:flex;align-items:center;justify-content:center;cursor:pointer;flex:none;padding:0}
.iconbtn:active{background:rgba(255,255,255,.08)}
.iconbtn svg{width:20px;height:20px}
.iconbtn .slash{display:block}
.iconbtn.live .slash{display:none}
.hint{margin:8px 2px 0;font-size:12px;color:var(--mut);line-height:1.45}
.hint b{color:#cbd5e1;font-weight:600}
.redes{display:flex;gap:8px;overflow-x:auto;padding:2px 0 4px;margin-top:10px;scrollbar-width:none}
.redes::-webkit-scrollbar{display:none}
.redes:empty{display:none}
.redes button{flex:none;border:1px solid var(--line);background:rgba(255,255,255,.05);color:#e2e8f0;font-family:inherit;font-size:13px;padding:8px 13px;border-radius:999px;cursor:pointer;display:inline-flex;align-items:center;gap:6px}
.redes button svg{width:14px;height:14px;opacity:.7}
.redes button:active{background:rgba(34,211,238,.2);border-color:rgba(34,211,238,.5)}
.msg{display:none;margin:0 0 14px;padding:11px 13px;border-radius:13px;font-size:13.5px;line-height:1.4;background:rgba(251,113,133,.13);border:1px solid rgba(251,113,133,.4);color:#fecdd3}
.msg.show{display:block}
.btn{width:100%;border:0;border-radius:16px;padding:16px;font-family:inherit;font-size:16px;font-weight:700;color:#04222b;background:linear-gradient(135deg,var(--accent),var(--accent2));display:flex;align-items:center;justify-content:center;gap:9px;cursor:pointer;box-shadow:0 14px 30px rgba(34,211,238,.28);transition:transform .12s,filter .2s;margin-top:6px}
.btn:active{transform:scale(.98)}
.btn:disabled{filter:grayscale(.5) brightness(.8);cursor:default}
.btn svg{width:19px;height:19px}
.spin{width:18px;height:18px;border:2.5px solid rgba(4,34,43,.3);border-top-color:#04222b;border-radius:50%;animation:spin .7s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
.foot{text-align:center;color:#64748b;font-size:12px;margin-top:18px;line-height:1.5}
.okview{display:none;text-align:center;padding:14px 4px 6px}
.okview.show{display:block;animation:fade .35s ease}
@keyframes fade{from{opacity:0;transform:translateY(8px)}to{opacity:1;transform:none}}
.okring{width:92px;height:92px;border-radius:50%;margin:6px auto 20px;background:radial-gradient(circle at 35% 30%,rgba(52,211,153,.45),rgba(52,211,153,.12));border:2px solid rgba(52,211,153,.6);display:flex;align-items:center;justify-content:center;box-shadow:0 0 0 12px rgba(52,211,153,.07);animation:pop .5s cubic-bezier(.2,1.4,.4,1)}
@keyframes pop{from{transform:scale(.5);opacity:0}}
.okring svg{width:44px;height:44px;color:var(--ok)}
.okview h2{margin:0 0 8px;font-size:22px}
.okview p{margin:0 auto 10px;color:var(--mut);font-size:14px;line-height:1.5;max-width:300px}
.okview p b{color:#e2e8f0;word-break:break-all}
.dots{display:inline-flex;gap:5px;margin-top:8px}
.dots i{width:6px;height:6px;border-radius:50%;background:var(--accent);animation:blink 1.2s infinite}
.dots i:nth-child(2){animation-delay:.2s}.dots i:nth-child(3){animation-delay:.4s}
@keyframes blink{0%,80%,100%{opacity:.25}40%{opacity:1}}
@media (prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style>
</head>
<body>
<div class="app">
  <header class="hero">
    <div class="logo"><svg viewBox="0 0 24 24" fill="none" stroke="#04222b" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="6" y="6" width="12" height="12" rx="2.5"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/><rect x="9.5" y="9.5" width="5" height="5" rx="1" fill="#04222b" stroke="none"/></svg></div>
    <div><h1>ESP32 MCP</h1><p>Configura&ccedil;&atilde;o do dispositivo</p></div>
  </header>

  <main class="card" id="formCard">
    <span class="badge"><i></i> Modo configura&ccedil;&atilde;o</span>
    <h2>Conectar o dispositivo</h2>
    <p class="sub">Informe o Wi-Fi e o c&oacute;digo do Xiaozhi. Tudo fica salvo no pr&oacute;prio ESP32, sem precisar mexer no c&oacute;digo.</p>
    <div class="msg" id="msg"></div>
    <form id="form" novalidate>
      <div class="field">
        <label for="ssid">Nome da rede Wi-Fi</label>
        <div class="control">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2 8.8a16 16 0 0 1 20 0M5 12.5a11 11 0 0 1 14 0M8.5 16a6 6 0 0 1 7 0"/><circle cx="12" cy="19.5" r="1" fill="currentColor"/></svg>
          <input id="ssid" name="ssid" type="text" placeholder="Ex.: MinhaCasa_2G" autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" maxlength="32" required>
        </div>
        <div class="redes" id="redes"></div>
        <p class="hint">Toque em uma rede encontrada ou digite o nome. O ESP32 s&oacute; conecta em redes de <b>2,4 GHz</b>.</p>
      </div>
      <div class="field">
        <label for="pass">Senha do Wi-Fi</label>
        <div class="control">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="4" y="10.5" width="16" height="10" rx="2.5"/><path d="M8 10.5V7a4 4 0 0 1 8 0v3.5"/></svg>
          <input id="pass" name="pass" type="password" placeholder="Senha da sua rede" autocomplete="off" maxlength="64">
          <button class="iconbtn" type="button" id="eyePass" aria-label="Mostrar senha"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2 12s3.8-7 10-7 10 7 10 7-3.8 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path class="slash" d="M4 4l16 16"/></svg></button>
        </div>
      </div>
      <div class="field">
        <label for="token">C&oacute;digo do Xiaozhi</label>
        <div class="control">
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="8" cy="15" r="4"/><path d="M10.9 12.1L20 3M15.5 7.5l3 3M18 5l2.5 2.5"/></svg>
          <input id="token" name="token" type="password" class="mono" placeholder="wss://api.xiaozhi.me/mcp/?token=..." autocomplete="off" autocapitalize="none" autocorrect="off" spellcheck="false" maxlength="480" required>
          <button class="iconbtn" type="button" id="eyeToken" aria-label="Mostrar c&oacute;digo"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M2 12s3.8-7 10-7 10 7 10 7-3.8 7-10 7S2 12 2 12z"/><circle cx="12" cy="12" r="3"/><path class="slash" d="M4 4l16 16"/></svg></button>
        </div>
        <p class="hint">Cole o endere&ccedil;o <b>wss://...</b> gerado no painel do Xiaozhi ou apenas o c&oacute;digo (token).</p>
      </div>
      <button class="btn" id="btn" type="submit">Salvar e conectar <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12h14M13 6l6 6-6 6"/></svg></button>
    </form>
  </main>

  <main class="card okview" id="okCard">
    <div class="okring"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"><path d="M5 12.5l4.5 4.5L19 7.5"/></svg></div>
    <h2>Configura&ccedil;&atilde;o salva!</h2>
    <p>O ESP32 est&aacute; reiniciando para se conectar &agrave; rede <b id="okRede"></b>.</p>
    <p>Se tudo der certo, ele aparece no Xiaozhi em alguns segundos. Pode fechar esta p&aacute;gina.</p>
    <div class="dots"><i></i><i></i><i></i></div>
  </main>
  <p class="foot">Conex&atilde;o local direta com o ESP32 &middot; seus dados n&atilde;o saem do dispositivo</p>
</div>
<script>
(function(){
  var form=document.getElementById('form'),msg=document.getElementById('msg'),btn=document.getElementById('btn');
  var btnHTML=btn.innerHTML;
  function err(t){msg.textContent=t;msg.classList.add('show');}
  function eye(inputId,btnId){
    var inp=document.getElementById(inputId),b=document.getElementById(btnId);
    b.addEventListener('click',function(){
      var vis=inp.type==='text';
      inp.type=vis?'password':'text';
      b.classList.toggle('live',!vis);
      b.setAttribute('aria-label',vis?'Mostrar':'Ocultar');
    });
  }
  eye('pass','eyePass');eye('token','eyeToken');
  fetch('/scan').then(function(r){return r.json();}).then(function(list){
    var box=document.getElementById('redes');
    if(!Array.isArray(list)||!list.length){return;}
    list.forEach(function(nome){
      var b=document.createElement('button');b.type='button';
      var ic=document.createElementNS('http://www.w3.org/2000/svg','svg');
      ic.setAttribute('viewBox','0 0 24 24');ic.setAttribute('fill','none');ic.setAttribute('stroke','currentColor');ic.setAttribute('stroke-width','2');ic.setAttribute('stroke-linecap','round');ic.setAttribute('stroke-linejoin','round');
      var p=document.createElementNS('http://www.w3.org/2000/svg','path');p.setAttribute('d','M2 8.8a16 16 0 0 1 20 0M5 12.5a11 11 0 0 1 14 0M8.5 16a6 6 0 0 1 7 0');ic.appendChild(p);
      var c=document.createElementNS('http://www.w3.org/2000/svg','circle');c.setAttribute('cx','12');c.setAttribute('cy','19.5');c.setAttribute('r','1');c.setAttribute('fill','currentColor');ic.appendChild(c);
      b.appendChild(ic);b.appendChild(document.createTextNode(nome));
      b.addEventListener('click',function(){document.getElementById('ssid').value=nome;document.getElementById('pass').focus();});
      box.appendChild(b);
    });
  }).catch(function(){});
  form.addEventListener('submit',function(e){
    e.preventDefault();
    msg.classList.remove('show');
    var ssid=document.getElementById('ssid').value.trim();
    var pass=document.getElementById('pass').value;
    var token=document.getElementById('token').value.trim();
    if(!ssid){err('Informe o nome da rede Wi-Fi.');return;}
    if(!token){err('Informe o c\u00f3digo do Xiaozhi.');return;}
    btn.disabled=true;btn.innerHTML='<span class="spin"></span> Salvando...';
    fetch('/save',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'ssid='+encodeURIComponent(ssid)+'&pass='+encodeURIComponent(pass)+'&token='+encodeURIComponent(token)})
    .then(function(r){return r.json();})
    .then(function(j){
      if(j&&j.ok){
        document.getElementById('okRede').textContent=ssid;
        document.getElementById('formCard').style.display='none';
        document.getElementById('okCard').classList.add('show');
      }else{
        throw new Error((j&&j.msg)||'N\u00e3o foi poss\u00edvel salvar. Tente novamente.');
      }
    }).catch(function(ex){
      btn.disabled=false;btn.innerHTML=btnHTML;
      var m=ex&&ex.message?ex.message:'';
      if(!m||m.indexOf('fetch')>=0||m.indexOf('Failed')>=0||m.indexOf('NetworkError')>=0){m='N\u00e3o foi poss\u00edvel falar com o ESP32. Confira se o celular continua conectado \u00e0 rede ESP32-MCP-Setup.';}
      err(m);
    });
  });
})();
</script>
</body>
</html>)HTML";

// ============================================================================
//  PAGINA DE CONTROLE (fica sempre no ar no IP da placa, quando conectada)
// ============================================================================
static const char CONTROL_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#070d1a">
<title>ESP32 MCP | Casa</title>
<style>
:root{--bg:#070d1a;--line:rgba(255,255,255,.12);--txt:#f1f5f9;--mut:#94a3b8;--ok:#34d399;--accent:#22d3ee;--danger:#fb7185}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Inter,sans-serif;color:var(--txt);background:radial-gradient(1200px 600px at 15% -10%,#155e75 0%,transparent 55%),radial-gradient(900px 600px at 110% 10%,#065f46 0%,transparent 50%),var(--bg);min-height:100dvh;padding:26px 16px 34px;overflow-x:hidden}
.app{width:100%;max-width:398px;margin:0 auto}
.hero{display:flex;align-items:center;gap:13px;margin:2px 2px 20px}
.logo{width:52px;height:52px;border-radius:17px;background:linear-gradient(135deg,var(--accent),var(--ok));display:flex;align-items:center;justify-content:center;box-shadow:0 12px 30px rgba(34,211,238,.35);flex:none}
.logo svg{width:28px;height:28px}
.hero h1{margin:0;font-size:21px}
.hero p{margin:3px 0 0;color:var(--mut);font-size:13px}
.badge{display:inline-flex;align-items:center;gap:7px;font-size:11.5px;font-weight:700;letter-spacing:.5px;text-transform:uppercase;color:#a5f3fc;background:rgba(34,211,238,.12);border:1px solid rgba(34,211,238,.3);padding:6px 11px;border-radius:999px;margin-bottom:14px}
.badge i{width:7px;height:7px;border-radius:50%;background:var(--ok);box-shadow:0 0 10px var(--ok)}
.badge.off{color:#fecdd3;background:rgba(251,113,133,.12);border-color:rgba(251,113,133,.4)}
.badge.off i{background:var(--danger);box-shadow:0 0 10px var(--danger)}
.card{background:linear-gradient(180deg,rgba(255,255,255,.09),rgba(255,255,255,.04));border:1px solid var(--line);border-radius:24px;padding:12px;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);box-shadow:0 22px 55px rgba(0,0,0,.45);margin-bottom:14px}
.row{display:flex;align-items:center;gap:13px;padding:13px 10px;border-radius:18px;cursor:pointer;user-select:none}
.row+.row{border-top:1px solid rgba(255,255,255,.07)}
.row:active{background:rgba(255,255,255,.04)}
.ico{width:46px;height:46px;border-radius:15px;display:flex;align-items:center;justify-content:center;background:rgba(148,163,184,.14);border:1px solid rgba(148,163,184,.22);flex:none;color:#cbd5e1;transition:.2s}
.ico svg{width:22px;height:22px}
.row.on .ico{background:rgba(34,211,238,.16);border-color:rgba(34,211,238,.45);color:#67e8f9;box-shadow:0 0 20px rgba(34,211,238,.18)}
.meta{flex:1;min-width:0}
.meta b{display:block;font-size:15.5px;font-weight:650}
.meta span{display:block;font-size:12px;color:var(--mut);margin-top:3px}
.sw{width:62px;height:34px;border-radius:999px;background:rgba(148,163,184,.25);border:1px solid rgba(148,163,184,.3);position:relative;flex:none;transition:.2s}
.sw::after{content:"";position:absolute;top:3px;left:3px;width:26px;height:26px;border-radius:50%;background:#e2e8f0;transition:.2s;box-shadow:0 2px 6px rgba(0,0,0,.4)}
.row.on .sw{background:linear-gradient(135deg,var(--accent),var(--ok));border-color:transparent}
.row.on .sw::after{left:31px;background:#fff}
.toolbar{display:flex;gap:10px;margin:4px 2px 0}
.toolbar button{flex:1;border:1px solid var(--line);background:rgba(255,255,255,.06);color:#e2e8f0;font-family:inherit;font-size:13.5px;font-weight:600;padding:13px 10px;border-radius:15px;cursor:pointer;display:flex;align-items:center;justify-content:center;gap:7px}
.toolbar button svg{width:16px;height:16px}
.toolbar button.pri{background:linear-gradient(135deg,rgba(34,211,238,.9),rgba(52,211,153,.9));color:#04222b;border-color:transparent}
.linkcard{display:flex;align-items:center;gap:13px;padding:13px 10px;text-decoration:none;color:inherit}
.linkcard .chev{color:var(--mut);flex:none}
.foot{text-align:center;color:#64748b;font-size:12px;margin-top:16px;line-height:1.5}
</style>
</head>
<body>
<div class="app">
  <header class="hero">
    <div class="logo"><svg viewBox="0 0 24 24" fill="none" stroke="#04222b" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="10" width="18" height="11" rx="3"/><path d="M7 10V7a5 5 0 0 1 10 0v3"/><circle cx="12" cy="15.5" r="1.6" fill="#04222b" stroke="none"/></svg></div>
    <div><h1>Casa</h1><p>ESP32 MCP &bull; <span id="devip">--</span></p></div>
  </header>

  <span class="badge" id="badge"><i></i> <span id="badgeTxt">Conectando...</span></span>

  <main class="card">
    <div class="row" id="r-fan" data-r="fan" onclick="toggle('fan')">
      <div class="ico"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="9"/><path d="M12 12c1.8-2.3 3.4-3.4 5-4.4M12 12c-1.2-2.6-2.6-4.1-4.2-5.3M12 12c2.4.6 4.8.3 7-.4"/></svg></div>
      <div class="meta"><b>Ventilador</b><span id="s-fan">Ligado &bull; pino 2</span></div>
      <div class="sw"></div>
    </div>
    <div class="row" id="r-l1" data-r="l1" onclick="toggle('l1')">
      <div class="ico"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M9 18h6M10 21h4"/><path d="M12 3a6 6 0 0 0-3.6 10.8c.6.5 1 1.2 1.1 1.9h5c.1-.7.5-1.4 1.1-1.9A6 6 0 0 0 12 3z"/></svg></div>
      <div class="meta"><b>Luz da sala</b><span id="s-l1">Desligado &bull; pino 4</span></div>
      <div class="sw"></div>
    </div>
    <div class="row" id="r-l2" data-r="l2" onclick="toggle('l2')">
      <div class="ico"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M4 12h16M4 12V9a2 2 0 0 1 2-2h12a2 2 0 0 1 2 2v3M4 12v3a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2v-3"/></svg></div>
      <div class="meta"><b>Luz do quarto</b><span id="s-l2">Desligado &bull; pino 18</span></div>
      <div class="sw"></div>
    </div>
    <div class="row" id="r-l3" data-r="l3" onclick="toggle('l3')">
      <div class="ico"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M6 20h12M8 16h8M12 3v3"/><path d="M7 8a5 5 0 0 0 10 0H7z"/></svg></div>
      <div class="meta"><b>Luz da cozinha</b><span id="s-l3">Desligado &bull; pino 5</span></div>
      <div class="sw"></div>
    </div>
  </main>

  <div class="toolbar">
    <button class="pri" onclick="all(1)"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M12 5v14M5 12h14"/></svg>Tudo ligar</button>
    <button onclick="all(0)"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M5 12h14"/></svg>Tudo desligar</button>
  </div>

  <div class="card" style="margin-top:14px">
    <a class="linkcard" href="/config">
      <div class="ico"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M19.4 15a1.7 1.7 0 0 0 .3 1.9l.1.1a2 2 0 1 1-2.8 2.8l-.1-.1a1.7 1.7 0 0 0-1.9-.3 1.7 1.7 0 0 0-1 1.5V21a2 2 0 1 1-4 0v-.1a1.7 1.7 0 0 0-1.1-1.5 1.7 1.7 0 0 0-1.9.3l-.1.1a2 2 0 1 1-2.8-2.8l.1-.1a1.7 1.7 0 0 0 .3-1.9 1.7 1.7 0 0 0-1.5-1H3a2 2 0 1 1 0-4h.1a1.7 1.7 0 0 0 1.5-1.1 1.7 1.7 0 0 0-.3-1.9l-.1-.1a2 2 0 1 1 2.8-2.8l.1.1a1.7 1.7 0 0 0 1.9.3H9a1.7 1.7 0 0 0 1-1.5V3a2 2 0 1 1 4 0v.1a1.7 1.7 0 0 0 1 1.5 1.7 1.7 0 0 0 1.9-.3l.1-.1a2 2 0 1 1 2.8 2.8l-.1.1a1.7 1.7 0 0 0-.3 1.9V9a1.7 1.7 0 0 0 1.5 1H21a2 2 0 1 1 0 4h-.1a1.7 1.7 0 0 0-1.5 1z"/></svg></div>
      <div class="meta"><b>Token do Xiaozhi e Wi-Fi</b><span>Trocar sem perder a configura&ccedil;&atilde;o</span></div>
      <svg class="chev" width="20" height="20" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M9 6l6 6-6 6"/></svg>
    </a>
  </div>

  <p class="foot">Mesma p&aacute;gina abre no celular, no PC ou pelo Xiaozhi.<br>Precisa estar na mesma rede Wi-Fi da casa.</p>
</div>
<script>
var PINS={fan:'pino 2',l1:'pino 4',l2:'pino 18',l3:'pino 5'};
var KEYS=['fan','l1','l2','l3'];
function render(s){
  for(var i=0;i<KEYS.length;i++){
    var k=KEYS[i],on=!!s[k];
    document.getElementById('r-'+k).classList.toggle('on',on);
    document.getElementById('s-'+k).textContent=(on?'Ligado':'Desligado')+' \u2022 '+PINS[k];
  }
  var b=document.getElementById('badge');
  b.classList.remove('off');
  document.getElementById('badgeTxt').textContent='Online no Wi-Fi';
}
function offline(){
  document.getElementById('badge').classList.add('off');
  document.getElementById('badgeTxt').textContent='Sem resposta da placa';
}
function nudge(){
  var st=document.getElementById('devip');
  if(st.textContent==='--') st.textContent=location.host;
}
function refresh(){
  fetch('/api/state',{cache:'no-store'}).then(function(r){return r.json();}).then(function(s){nudge();render(s);}).catch(offline);
}
function toggle(k){
  var on=document.getElementById('r-'+k).classList.contains('on');
  document.getElementById('r-'+k).classList.toggle('on',!on);
  fetch('/api/set?r='+k+'&v='+(on?0:1),{cache:'no-store'}).then(function(r){return r.json();}).then(render).catch(function(){offline();refresh();});
}
function all(v){
  fetch('/api/all?v='+v,{cache:'no-store'}).then(function(r){return r.json();}).then(render).catch(function(){offline();refresh();});
}
nudge();
refresh();
setInterval(refresh,2000);
</script>
</body>
</html>)HTML";

// ============================================================================
//  PAGINA DE AJUSTES (trocar token / Wi-Fi sem precisar do modo configuracao)
// ============================================================================
static const char SETTINGS_HTML[] PROGMEM = R"HTML(<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#070d1a">
<title>ESP32 MCP | Ajustes</title>
<style>
:root{--bg:#070d1a;--line:rgba(255,255,255,.12);--txt:#f1f5f9;--mut:#94a3b8;--ok:#34d399;--accent:#22d3ee;--danger:#fb7185}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;min-height:100%}
body{font-family:-apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Inter,sans-serif;color:var(--txt);background:radial-gradient(1200px 600px at 15% -10%,#155e75 0%,transparent 55%),radial-gradient(900px 600px at 110% 10%,#065f46 0%,transparent 50%),var(--bg);min-height:100dvh;padding:26px 16px 34px;overflow-x:hidden}
.app{width:100%;max-width:398px;margin:0 auto}
.hero{display:flex;align-items:center;gap:13px;margin:2px 2px 20px}
.logo{width:52px;height:52px;border-radius:17px;background:linear-gradient(135deg,var(--accent),var(--ok));display:flex;align-items:center;justify-content:center;box-shadow:0 12px 30px rgba(34,211,238,.35);flex:none}
.logo svg{width:28px;height:28px}
.hero h1{margin:0;font-size:21px}
.hero p{margin:3px 0 0;color:var(--mut);font-size:13px}
.card{background:linear-gradient(180deg,rgba(255,255,255,.09),rgba(255,255,255,.04));border:1px solid var(--line);border-radius:24px;padding:20px 18px;backdrop-filter:blur(14px);-webkit-backdrop-filter:blur(14px);box-shadow:0 22px 55px rgba(0,0,0,.45);margin-bottom:14px}
.card h2{margin:0 0 5px;font-size:18px}
.card .sub{margin:0 0 18px;color:var(--mut);font-size:13px;line-height:1.5}
.field{margin-bottom:15px}
.field label{display:block;font-size:12.5px;font-weight:650;color:#cbd5e1;margin-bottom:7px}
.control{display:flex;align-items:center;background:rgba(2,6,23,.55);border:1px solid var(--line);border-radius:15px;padding:0 4px 0 13px;transition:border-color .2s,box-shadow .2s}
.control:focus-within{border-color:rgba(34,211,238,.7);box-shadow:0 0 0 4px rgba(34,211,238,.14)}
.control>svg{width:18px;height:18px;color:var(--mut);flex:none}
.control input{flex:1;min-width:0;background:transparent;border:0;outline:0;color:var(--txt);font-size:15.5px;padding:14px 10px;font-family:inherit}
.control input.mono{font-family:ui-monospace,Menlo,Consolas,monospace;font-size:12.5px}
.control input::placeholder{color:#64748b;font-size:13px}
.eye{border:0;background:transparent;color:var(--mut);width:40px;height:40px;display:flex;align-items:center;justify-content:center;cursor:pointer;border-radius:11px}
.eye svg{width:19px;height:19px}
.hint{margin:7px 2px 0;font-size:11.5px;color:var(--mut);line-height:1.45}
.msg{display:none;margin:0 0 14px;padding:11px 13px;border-radius:13px;font-size:13px;line-height:1.4;background:rgba(251,113,133,.13);border:1px solid rgba(251,113,133,.4);color:#fecdd3}
.msg.show{display:block}
.msg.good{background:rgba(52,211,153,.12);border-color:rgba(52,211,153,.4);color:#a7f3d0}
.btn{width:100%;border:0;border-radius:16px;padding:16px;font-family:inherit;font-size:16px;font-weight:700;color:#04222b;background:linear-gradient(135deg,var(--accent),var(--ok));display:flex;align-items:center;justify-content:center;gap:9px;cursor:pointer;box-shadow:0 14px 30px rgba(34,211,238,.28);margin-top:4px}
.btn:disabled{filter:grayscale(.5) brightness(.8);cursor:default}
.btn svg{width:19px;height:19px}
.btn.ghost{background:rgba(255,255,255,.06);color:#e2e8f0;border:1px solid var(--line);box-shadow:none;margin-top:10px;font-size:13.5px;padding:14px 10px}
.foot{text-align:center;color:#64748b;font-size:12px;margin-top:14px;line-height:1.5}
a.back{display:inline-flex;align-items:center;gap:6px;color:#67e8f9;text-decoration:none;font-size:13.5px;font-weight:600;margin-bottom:14px}
a.back svg{width:16px;height:16px}
</style>
</head>
<body>
<div class="app">
  <header class="hero">
    <div class="logo"><svg viewBox="0 0 24 24" fill="none" stroke="#04222b" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="3"/><path d="M12 2v3M12 19v3M2 12h3M19 12h3M4.9 4.9l2.1 2.1M17 17l2.1 2.1M19.1 4.9L17 7M7 17l-2.1 2.1"/></svg></div>
    <div><h1>Ajustes</h1><p>Token do Xiaozhi e Wi-Fi</p></div>
  </header>

  <a class="back" href="/"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M15 6l-6 6 6 6"/></svg>Voltar para os bot&otilde;es</a>

  <main class="card" id="formCard">
    <h2>Dados guardados na placa</h2>
    <p class="sub">A placa continua com tudo salvo mesmo desligando da tomada. Altere s&oacute; o que precisar.</p>

    <div class="msg" id="msg"></div>

    <div class="field">
      <label>Rede Wi-Fi (2,4 GHz)</label>
      <div class="control"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M2 8.5a15 15 0 0 1 20 0M5 12a10 10 0 0 1 14 0M8.5 15.5a5 5 0 0 1 7 0"/><circle cx="12" cy="19" r="1.4" fill="currentColor" stroke="none"/></svg><input id="ssid" autocomplete="off" placeholder="Nome da rede Wi-Fi"></div>
    </div>

    <div class="field">
      <label>Senha do Wi-Fi</label>
      <div class="control"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><rect x="4" y="10" width="16" height="11" rx="3"/><path d="M8 10V7a4 4 0 0 1 8 0v3"/></svg><input id="pass" type="password" autocomplete="new-password" placeholder="Deixe em branco para manter a atual"><button class="eye" type="button" id="eye" aria-label="Mostrar senha"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M2 12s3.5-7 10-7 10 7 10 7-3.5 7-10 7-10-7-10-7z"/><circle cx="12" cy="12" r="3"/></svg></button></div>
      <p class="hint">S&oacute; preencha se quiser trocar a senha ou de rede.</p>
    </div>

    <div class="field">
      <label>Token / endere&ccedil;o do Xiaozhi</label>
      <div class="control"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M21 12a9 9 0 1 1-3.2-6.9"/><path d="M21 4v5h-5"/></svg><input id="token" class="mono" autocomplete="off" spellcheck="false" placeholder="Cole aqui o c&oacute;digo novo"></div>
      <p class="hint">Pode colar o link completo (wss://...) ou s&oacute; o c&oacute;digo. O resto da configura&ccedil;&atilde;o fica como est&aacute;.</p>
    </div>

    <button class="btn" id="save"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M20 6L9 17l-5-5"/></svg>Salvar e reiniciar</button>
    <button class="btn ghost" id="portalBtn"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.2" stroke-linecap="round"><path d="M4 4v6h6M20 20v-6h-6"/><path d="M20 9a8 8 0 0 0-14-3L4 10M4 15a8 8 0 0 0 14 3l2-4"/></svg>Abrir modo configura&ccedil;&atilde;o (rede ESP32-MCP-Setup)</button>
  </main>

  <main class="card" id="okCard" style="display:none;text-align:center">
    <h2>Salvando...</h2>
    <p class="sub" style="margin-bottom:8px">A placa vai reiniciar e voltar a funcionar em instantes. Pode fechar esta p&aacute;gina.</p>
    <p class="sub" style="margin:0">Se precisar, abra de novo o endere&ccedil;o <b id="okIp">do IP da placa</b>.</p>
  </main>

  <p class="foot">Esta p&aacute;gina fica sempre dispon&iacute;vel no IP da placa,<br>sem precisar da rede ESP32-MCP-Setup.</p>
</div>
<script>
(function(){
  var msg=document.getElementById('msg');
  function show(text,good){
    msg.textContent=text;
    msg.className='msg show'+(good?' good':'');
  }
  function hide(){msg.className='msg';}
  document.getElementById('okIp').textContent=location.host;

  fetch('/api/config',{cache:'no-store'}).then(function(r){return r.json();}).then(function(c){
    document.getElementById('ssid').value=c.ssid||'';
    document.getElementById('token').value=c.token||'';
    var p=document.getElementById('pass');
    p.placeholder=c.hasPass?'Deixe em branco para manter a atual':'Senha da rede Wi-Fi';
  }).catch(function(){});

  document.getElementById('eye').onclick=function(){
    var p=document.getElementById('pass');
    p.type=(p.type==='password')?'text':'password';
  };

  var btn=document.getElementById('save');
  var original='<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2.4" stroke-linecap="round"><path d="M20 6L9 17l-5-5"/></svg>Salvar e reiniciar';
  btn.onclick=function(){
    hide();
    var ssid=document.getElementById('ssid').value.trim();
    var token=document.getElementById('token').value.trim();
    var pass=document.getElementById('pass').value;
    if(!ssid){show('Informe o nome da rede Wi-Fi.');return;}
    if(!token){show('Cole o c\u00f3digo do Xiaozhi.');return;}
    btn.disabled=true;
    btn.textContent='Salvando...';
    fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:'ssid='+encodeURIComponent(ssid)+'&token='+encodeURIComponent(token)+'&pass='+encodeURIComponent(pass)})
    .then(function(r){return r.json();})
    .then(function(j){
      if(j&&j.ok){
        document.getElementById('formCard').style.display='none';
        document.getElementById('okCard').style.display='block';
      }else{
        throw new Error((j&&j.msg)||'N\u00e3o foi poss\u00edvel salvar.');
      }
    }).catch(function(ex){
      btn.disabled=false;btn.innerHTML=original;
      var m=ex&&ex.message?ex.message:'';
      if(!m||m.indexOf('fetch')>=0||m.indexOf('Failed')>=0||m.indexOf('NetworkError')>=0){m='N\u00e3o foi poss\u00edvel falar com o ESP32. Confira se o celular continua na mesma rede Wi-Fi.';}
      show(m);
    });
  };

  document.getElementById('portalBtn').onclick=function(){
    if(!confirm('Abrir o modo de configura\u00e7\u00e3o? A placa sai do ar por alguns minutos e cria a rede Wi-Fi ESP32-MCP-Setup.')) return;
    fetch('/api/portal',{method:'POST'}).then(function(r){return r.json();}).then(function(j){
      if(j&&j.ok){
        show('Modo configura\u00e7\u00e3o abrindo... No celular, procure a rede ESP32-MCP-Setup e abra http://192.168.4.1',true);
      }else{show('N\u00e3o foi poss\u00edvel abrir o modo configura\u00e7\u00e3o.');}
    }).catch(function(){show('N\u00e3o foi poss\u00edvel falar com o ESP32.');});
  };
})();
</script>
</body>
</html>)HTML";

// ============================================================================
//  RELES: leitura/escrita compartilhada entre a pagina, a API e o Xiaozhi
// ============================================================================
int relayPin(const String& r) {
    if (r == "fan") return FAN;
    if (r == "l1") return LIGHT1;
    if (r == "l2") return LIGHT2;
    if (r == "l3") return LIGHT3;
    return -1;
}

String relayStateJson() {
    String j = "{\"fan\":";
    j += digitalRead(FAN) ? "1" : "0";
    j += ",\"l1\":";
    j += digitalRead(LIGHT1) ? "1" : "0";
    j += ",\"l2\":";
    j += digitalRead(LIGHT2) ? "1" : "0";
    j += ",\"l3\":";
    j += digitalRead(LIGHT3) ? "1" : "0";
    j += "}";
    return j;
}

void handleControlPage() {
    server.send_P(200, "text/html; charset=utf-8", CONTROL_HTML);
}

void handleSettingsPage() {
    server.send_P(200, "text/html; charset=utf-8", SETTINGS_HTML);
}

void handleApiState() {
    server.send(200, "application/json", relayStateJson());
}

void handleApiSet() {
    String r = server.arg("r");
    int pin = relayPin(r);
    if (pin < 0) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Rel\\u00e9 desconhecido.\"}");
        return;
    }
    int v = server.arg("v").toInt() ? 1 : 0;
    digitalWrite(pin, v ? HIGH : LOW);
    Serial.print("[WEB] ");
    Serial.print(r);
    Serial.println(v ? " ligado" : " desligado");
    server.send(200, "application/json", relayStateJson());
}

void handleApiAll() {
    int v = server.arg("v").toInt() ? 1 : 0;
    digitalWrite(FAN, v ? HIGH : LOW);
    digitalWrite(LIGHT1, v ? HIGH : LOW);
    digitalWrite(LIGHT2, v ? HIGH : LOW);
    digitalWrite(LIGHT3, v ? HIGH : LOW);
    Serial.println(v ? "[WEB] tudo ligado" : "[WEB] tudo desligado");
    server.send(200, "application/json", relayStateJson());
}

void handleApiGetConfig() {
    String j = "{\"ssid\":\"" + jsonEscape(wifiSsid) + "\",\"token\":\"" + jsonEscape(mcpEndpoint) + "\",\"hasPass\":";
    j += (wifiPass.length() > 0) ? "true" : "false";
    j += "}";
    server.send(200, "application/json", j);
}

void handleApiSaveConfig() {
    String newToken = server.arg("token");
    newToken.trim();
    String endpoint = buildEndpoint(newToken);
    if (endpoint.length() == 0 || endpoint.length() > 480) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Informe o c\\u00f3digo do Xiaozhi (m\\u00e1x. 480 caracteres).\"}");
        return;
    }
    String s = server.arg("ssid");
    s.trim();
    if (s.length() == 0 || s.length() > 32) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Informe o nome da rede Wi-Fi (m\\u00e1x. 32 caracteres).\"}");
        return;
    }
    String p = server.arg("pass");
    if (p.length() > 64) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Senha do Wi-Fi muito longa.\"}");
        return;
    }
    if (p.length() == 0 && wifiPass.length() == 0) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Informe a senha da rede Wi-Fi.\"}");
        return;
    }

    prefs.putString("ssid", s);
    if (p.length() > 0) prefs.putString("pass", p);
    prefs.putString("endpoint", endpoint);
    Serial.println("[CONFIG] Dados atualizados pela pagina de ajustes. Reiniciando...");

    server.send(200, "application/json", "{\"ok\":true}");
    portalRestartPending = true;
    portalRestartAt = millis() + 1500;
}

void handleApiPortal() {
    prefs.putBool("forcePortal", true);
    Serial.println("[CONFIG] Reabertura do modo configuracao pedida pela pagina.");
    server.send(200, "application/json", "{\"ok\":true}");
    portalRestartPending = true;
    portalRestartAt = millis() + 1500;
}

void handleControlNotFound() {
    server.send(404, "text/plain; charset=utf-8", "Endereco nao encontrado.");
}

void startControlServer() {
    server.on("/", HTTP_GET, handleControlPage);
    server.on("/config", HTTP_GET, handleSettingsPage);
    server.on("/api/state", HTTP_GET, handleApiState);
    server.on("/api/set", HTTP_GET, handleApiSet);
    server.on("/api/all", HTTP_GET, handleApiAll);
    server.on("/api/config", HTTP_GET, handleApiGetConfig);
    server.on("/api/config", HTTP_POST, handleApiSaveConfig);
    server.on("/api/portal", HTTP_POST, handleApiPortal);
    server.onNotFound(handleControlNotFound);
    server.begin();
    Serial.print("[WEB] Pagina de controle no ar: http://");
    Serial.println(WiFi.localIP());
}

// ============================================================================
//  Ferramentas MCP (controle do ventilador e das 3 luzes)
// ============================================================================
WebSocketMCP mcpClient;

void registerMcpTools();  // declarada antes para o callback conseguir usa-la

// Callback function when connection succeeds/fails
void onConnectionStatus(bool connected) {
    if (connected) {
        Serial.println("[MCP] Conectado ao servidor");
        registerMcpTools();
    } else {
        Serial.println("[MCP] Desconectado do servidor MCP");
    }
}

// Function to register MCP tools
void registerMcpTools() {

    // Fan control tool
    mcpClient.registerTool(
        "fan_control",
        "Điều khiển quạt",
        R"({
            "type": "object",
            "properties": {
                "state": {
                    "type": "string",
                    "enum": ["on", "off"]
                }
            },
            "required": ["state"]
        })",
        [](const String& args) {
            DynamicJsonDocument doc(256);
            deserializeJson(doc, args);
            String state = doc["state"].as<String>();

            if (state == "on") digitalWrite(FAN, HIGH);
            else if (state == "off") digitalWrite(FAN, LOW);

            return WebSocketMCP::ToolResponse("{\"success\":true,\"state\":\"" + state + "\"}");
        }
    );
    Serial.println("[MCP] Tool registrada: ventilador");

    // Living room light control tool
    mcpClient.registerTool(
        "living_room_lights_control",
        "Điều khiển đèn phòng khách",
        R"({
            "type": "object",
            "properties": {
                "state": {
                    "type": "string",
                    "enum": ["on", "off"]
                }
            },
            "required": ["state"]
        })",
        [](const String& args) {
            DynamicJsonDocument doc(256);
            deserializeJson(doc, args);
            String state = doc["state"].as<String>();

            if (state == "on") digitalWrite(LIGHT1, HIGH);
            else if (state == "off") digitalWrite(LIGHT1, LOW);

            return WebSocketMCP::ToolResponse("{\"success\":true,\"state\":\"" + state + "\"}");
        }
    );
    Serial.println("[MCP] Tool registrada: luz da sala");

    // Tool điều khiển đèn phòng ngủ
    mcpClient.registerTool(
        "bedroom_lights_control",
        "Điều khiển đèn phòng ngủ",
        R"({
            "type": "object",
            "properties": {
                "state": {
                    "type": "string",
                    "enum": ["on", "off"]
                }
            },
            "required": ["state"]
        })",
        [](const String& args) {
            DynamicJsonDocument doc(256);
            deserializeJson(doc, args);
            String state = doc["state"].as<String>();

            if (state == "on") digitalWrite(LIGHT2, HIGH);
            else if (state == "off") digitalWrite(LIGHT2, LOW);

            return WebSocketMCP::ToolResponse("{\"success\":true,\"state\":\"" + state + "\"}");
        }
    );
    Serial.println("[MCP] Tool registrada: luz do quarto");

    // Kitchen light control tool
    mcpClient.registerTool(
        "kitchen_lights_control",
        "Điều khiển đèn phòng bếp",
        R"({
            "type": "object",
            "properties": {
                "state": {
                    "type": "string",
                    "enum": ["on", "off"]
                }
            },
            "required": ["state"]
        })",
        [](const String& args) {
            DynamicJsonDocument doc(256);
            deserializeJson(doc, args);
            String state = doc["state"].as<String>();

            if (state == "on") digitalWrite(LIGHT3, HIGH);
            else if (state == "off") digitalWrite(LIGHT3, LOW);

            return WebSocketMCP::ToolResponse("{\"success\":true,\"state\":\"" + state + "\"}");
        }
    );
    Serial.println("[MCP] Tool registrada: luz da cozinha");

    // All devices control tool
    mcpClient.registerTool(
        "all_devices_control",
        "Điều khiển tất cả các thiết bị",
        R"({
            "type": "object",
            "properties": {
                "state": {
                    "type": "string",
                    "enum": ["on", "off"]
                }
            },
            "required": ["state"]
        })",
        [](const String& args) {
            DynamicJsonDocument doc(256);
            deserializeJson(doc, args);
            String state = doc["state"].as<String>();

            if (state == "on") {
                digitalWrite(FAN, HIGH);
                digitalWrite(LIGHT1, HIGH);
                digitalWrite(LIGHT2, HIGH);
                digitalWrite(LIGHT3, HIGH);
            } else if (state == "off") {
                digitalWrite(FAN, LOW);
                digitalWrite(LIGHT1, LOW);
                digitalWrite(LIGHT2, LOW);
                digitalWrite(LIGHT3, LOW);
            }

            return WebSocketMCP::ToolResponse("{\"success\":true,\"state\":\"" + state + "\"}");
        }
    );
    Serial.println("[MCP] Tool registrada: todos os dispositivos");
}

// ============================================================================
//  PORTAL DE CONFIGURACAO LOCAL
// ============================================================================
String jsonEscape(const String& s) {
    String out = "";
    for (size_t i = 0; i < s.length(); i++) {
        char c = s[i];
        if (c == '"' || c == '\\') {
            out += '\\';
            out += c;
        } else if ((unsigned char)c >= 0x20) {
            out += c;
        }
    }
    return out;
}

// Aceita o link completo (wss://...) ou apenas o token/codigo do Xiaozhi
String buildEndpoint(String raw) {
    raw.replace("\"", "");
    raw.replace("'", "");
    raw.replace("\r", "");
    raw.replace("\n", "");
    raw.replace("\t", "");
    raw.replace(" ", "");
    if (raw.length() == 0) return "";
    if (raw.startsWith("wss://") || raw.startsWith("ws://")) return raw;
    if (raw.startsWith("https://")) {
        raw = "wss://" + raw.substring(8);
        return raw;
    }
    if (raw.startsWith("http://")) {
        raw = "ws://" + raw.substring(7);
        return raw;
    }
    if (raw.startsWith("?token=")) return "wss://api.xiaozhi.me/mcp/" + raw;
    if (raw.startsWith("token=")) return "wss://api.xiaozhi.me/mcp/?" + raw;
    return "wss://api.xiaozhi.me/mcp/?token=" + raw;
}

void handleRoot() {
    server.send_P(200, "text/html; charset=utf-8", PORTAL_HTML);
}

void handleScan() {
    server.send(200, "application/json", scannedNetworks);
}

void handleNotFound() {
    // Redireciona qualquer endereco para a pagina de configuracao (portal cativo)
    server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/", true);
    server.send(302, "text/plain", "");
}

void handleSave() {
    if (server.method() != HTTP_POST) {
        server.send(405, "application/json", "{\"ok\":false,\"msg\":\"M\\u00e9todo n\\u00e3o permitido.\"}");
        return;
    }

    String s = server.arg("ssid");
    s.trim();
    String p = server.arg("pass");
    String endpoint = buildEndpoint(server.arg("token"));

    if (s.length() == 0 || s.length() > 32) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Informe o nome da rede Wi-Fi (m\\u00e1x. 32 caracteres).\"}");
        return;
    }
    if (endpoint.length() == 0) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Informe o c\\u00f3digo do Xiaozhi.\"}");
        return;
    }
    if (endpoint.length() > 480) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"C\\u00f3digo do Xiaozhi muito longo.\"}");
        return;
    }
    if (p.length() > 64) {
        server.send(400, "application/json", "{\"ok\":false,\"msg\":\"Senha do Wi-Fi muito longa.\"}");
        return;
    }

    prefs.putString("ssid", s);
    prefs.putString("pass", p);
    prefs.putString("endpoint", endpoint);

    Serial.println("[CONFIG] Novos dados salvos. Reiniciando para conectar...");
    Serial.print("[CONFIG] Rede Wi-Fi: ");
    Serial.println(s);

    String reply = "{\"ok\":true,\"ssid\":\"" + jsonEscape(s) + "\"}";
    server.send(200, "application/json", reply);

    portalRestartPending = true;
    portalRestartAt = millis() + 1500;
}

void startConfigPortal(const String& reason) {
    Serial.println();
    Serial.print("[CONFIG] ");
    Serial.println(reason);

    portalActive = true;
    portalRestartPending = false;
    portalStart = millis();

    WiFi.disconnect(true, false);
    delay(200);

    // AP + STA para conseguir listar as redes Wi-Fi proximas
    WiFi.mode(WIFI_AP_STA);
    WiFi.softAP(AP_NAME);
    delay(150);
    IPAddress apIP = WiFi.softAPIP();

    // Escaneia as redes uma vez e guarda os nomes (sem repetir, mais forte primeiro)
    struct Rede { String ssid; int rssi; };
    std::vector<Rede> redes;
    int n = WiFi.scanNetworks();
    for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        if (s.length() == 0) continue;
        int r = WiFi.RSSI(i);
        bool found = false;
        for (size_t j = 0; j < redes.size(); j++) {
            if (redes[j].ssid == s) {
                if (r > redes[j].rssi) redes[j].rssi = r;
                found = true;
                break;
            }
        }
        if (!found) redes.push_back({s, r});
    }
    WiFi.scanDelete();
    std::sort(redes.begin(), redes.end(), [](const Rede& a, const Rede& b) { return a.rssi > b.rssi; });
    scannedNetworks = "[";
    for (size_t i = 0; i < redes.size(); i++) {
        if (i > 0) scannedNetworks += ",";
        scannedNetworks += "\"" + jsonEscape(redes[i].ssid) + "\"";
    }
    scannedNetworks += "]";

    dnsServer.start(53, "*", apIP);

    server.on("/", HTTP_GET, handleRoot);
    server.on("/scan", HTTP_GET, handleScan);
    server.on("/save", HTTP_POST, handleSave);
    server.onNotFound(handleNotFound);
    server.begin();

    Serial.println("[CONFIG] Modo de configuracao aberto!");
    Serial.print("[CONFIG] No celular, conecte no Wi-Fi: ");
    Serial.println(AP_NAME);
    Serial.print("[CONFIG] Depois abra no navegador: http://");
    Serial.println(apIP);
}

// ============================================================================
//  SETUP
// ============================================================================
void setup() {
    Serial.begin(115200);
    delay(300);

    pinMode(FAN, OUTPUT);
    pinMode(LIGHT1, OUTPUT);
    pinMode(LIGHT2, OUTPUT);
    pinMode(LIGHT3, OUTPUT);

    digitalWrite(FAN, LOW);
    digitalWrite(LIGHT1, LOW);
    digitalWrite(LIGHT2, LOW);
    digitalWrite(LIGHT3, LOW);

    pinMode(CONFIG_BUTTON, INPUT_PULLUP);

    Serial.println();
    Serial.println("=== ESP32 MCP ===");

    // Le a configuracao salva na flash do ESP32
    prefs.begin("esp32mcp", false);
    wifiSsid = prefs.getString("ssid", "");
    wifiPass = prefs.getString("pass", "");
    mcpEndpoint = prefs.getString("endpoint", "");

    bool forcePortal = false;

    // Reabertura do modo configuracao pedida pela pagina de ajustes (botao)
    if (prefs.getBool("forcePortal", false)) {
        prefs.putBool("forcePortal", false);
        startConfigPortal("Reabertura pedida pela pagina de ajustes.");
        return;
    }

    // Sem configuracao salva: abre o modo de configuracao direto
    if (wifiSsid.length() == 0 || mcpEndpoint.length() == 0) {
        Serial.println("[CONFIG] Sem configuracao salva.");
        startConfigPortal("Abrindo configuracao inicial.");
        return;
    }

    // Janela de 3 segundos: segure o botao BOOT por ~1,5 s para reconfigurar
    Serial.println("[CONFIG] Segure o botao BOOT por 1,5 s para reconfigurar...");
    unsigned long janela = millis();
    unsigned long pressStart = 0;
    while (millis() - janela < 3000) {
        if (digitalRead(CONFIG_BUTTON) == LOW) {
            if (pressStart == 0) pressStart = millis();
            if (millis() - pressStart >= 1500) {
                forcePortal = true;
                break;
            }
        } else {
            pressStart = 0;
        }
        delay(20);
    }

    if (forcePortal) {
        startConfigPortal("Reconfiguracao pedida pelo botao BOOT.");
        return;
    }

    // Conecta no Wi-Fi salvo
    Serial.print("[WiFi] Conectando na rede: ");
    Serial.println(wifiSsid);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(true);
    WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());

    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
        delay(250);
        Serial.print(".");
    }
    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {
        Serial.print("[WiFi] Conectado. IP: ");
        Serial.println(WiFi.localIP());
        Serial.println("[MCP] Iniciando conexao com o Xiaozhi...");
        mcpClient.begin(mcpEndpoint.c_str(), onConnectionStatus);
        startControlServer();
    } else {
        startConfigPortal("Nao consegui conectar no Wi-Fi salvo. Abrindo configuracao.");
    }
}

// ============================================================================
//  LOOP
// ============================================================================
void loop() {
    // Reinicio pedido pela pagina (salvar ajustes ou reabrir modo configuracao)
    if (portalRestartPending && (long)(millis() - portalRestartAt) >= 0) {
        delay(100);
        ESP.restart();
    }

    if (portalActive) {
        dnsServer.processNextRequest();
        server.handleClient();

        if (portalRestartPending && (long)(millis() - portalRestartAt) >= 0) {
            delay(100);
            ESP.restart();
        }

        if (millis() - portalStart > PORTAL_TIMEOUT_MS) {
            Serial.println("[CONFIG] Tempo esgotado. Reiniciando...");
            delay(200);
            ESP.restart();
        }
        return;
    }

    // Se o Wi-Fi cair por mais de 1 minuto, reabre a configuracao
    if (WiFi.status() != WL_CONNECTED) {
        if (wifiLostAt == 0) wifiLostAt = millis();
        if (millis() - wifiLostAt > 60000) {
            wifiLostAt = 0;
            startConfigPortal("Wi-Fi caiu por mais de 1 minuto. Abrindo configuracao.");
            return;
        }
    } else {
        wifiLostAt = 0;
    }

    server.handleClient();
    mcpClient.loop();
    delay(10);
}
