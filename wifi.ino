#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>

const char* SSID_AP  = "Elevador_Prosami_2026";
const char* SENHA_AP = "12345678";

ESP8266WebServer server(80);

int estadoFSM         = 0;
int andarAtual        = -1;
int direcao           = 0;
int fila[4]           = {0, 0, 0, 0};
int volume            = 4;
int motivo            = 0;
unsigned long viagens = 0;
int musica            = 1;

unsigned long ultimoPacoteArduino = 0;
String bufferSerial = "";

const char PAGINA_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="pt-BR">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>PROSAMI 2026 • Supervisão SCADA</title>
<style>
  :root {
    --bg: #080c14;
    --bg-grad: #121b2e;
    --card: #111827;
    --border: #1f2937;
    --panel: #0a0f1c;
    --text: #f3f4f6;
    --muted: #9ca3af;
    --accent: #38bdf8;
    --green: #22c55e;
    --amber: #f59e0b;
    --red: #ef4444;
    --purple: #8b5cf6;
  }
  body.light {
    --bg: #e2e8f0;
    --bg-grad: #f8fafc;
    --card: #ffffff;
    --border: #cbd5e1;
    --panel: #f1f5f9;
    --text: #0f172a;
    --muted: #475569;
  }
  * { box-sizing: border-box; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
  body {
    margin: 0; background: radial-gradient(circle at top, var(--bg-grad) 0%, var(--bg) 70%);
    color: var(--text); min-height: 100vh; padding: 14px; transition: background 0.25s, color 0.25s;
  }
  .container { max-width: 1280px; margin: 0 auto; }

  /* TOPBAR */
  .topbar {
    display: flex; flex-wrap: wrap; justify-content: space-between; align-items: center;
    gap: 10px; background: var(--card); border: 1px solid var(--border);
    border-radius: 16px; padding: 12px 18px; margin-bottom: 14px;
    box-shadow: 0 8px 24px rgba(0,0,0,0.22);
  }
  .brand h1 { margin: 0; font-size: 1.18rem; color: var(--accent); letter-spacing: 0.4px; }
  .brand span { font-size: 0.78rem; color: var(--muted); }
  .tools { display: flex; flex-wrap: wrap; gap: 7px; align-items: center; }
  .pill {
    display: inline-flex; align-items: center; gap: 6px;
    background: var(--panel); border: 1px solid var(--border);
    padding: 5px 11px; border-radius: 999px; font-size: 0.75rem; font-weight: 600;
  }
  .dot { width: 8px; height: 8px; border-radius: 50%; background: var(--red); }
  .dot.online { background: var(--green); box-shadow: 0 0 8px var(--green); }
  .tool-btn {
    padding: 6px 11px; border-radius: 999px; font-size: 0.75rem; font-weight: 700;
    background: var(--panel); color: var(--text); border: 1px solid var(--border); cursor: pointer;
  }
  .tool-btn.on { background: var(--accent); color: #080c14; border-color: var(--accent); }

  /* GRID RESPONSIVO */
  .grid { display: grid; grid-template-columns: 1fr; gap: 14px; }
  @media (min-width: 700px) { .grid { grid-template-columns: 1fr 1fr; } }
  @media (min-width: 1100px) { .grid { grid-template-columns: 1.05fr 1.15fr 1.05fr; } }

  .card {
    background: var(--card); border: 1px solid var(--border); border-radius: 16px;
    padding: 16px; box-shadow: 0 10px 25px rgba(0,0,0,0.22);
    display: flex; flex-direction: column; gap: 12px;
  }
  .card-title {
    font-size: 0.8rem; text-transform: uppercase; letter-spacing: 0.8px;
    color: var(--muted); font-weight: 700; display: flex; justify-content: space-between; align-items: center;
  }

  /* VISOR */
  .visor {
    background: var(--panel); border: 2px solid var(--border); border-radius: 14px;
    padding: 14px; text-align: center; transition: 0.25s;
  }
  .visor.fogo { background: #450a0a; border-color: var(--red); animation: pulseRed 1s infinite; color: #fff; }
  .visor.manut { background: #451a03; border-color: var(--amber); color: #fff; }
  @keyframes pulseRed { 0%,100% { box-shadow: 0 0 0 rgba(239,68,68,0); } 50% { box-shadow: 0 0 18px rgba(239,68,68,0.65); } }
  .andar-big { font-size: 2.4rem; font-weight: 800; color: var(--green); line-height: 1.05; }
  .visor.fogo .andar-big { color: #fca5a5; }
  .visor.manut .andar-big { color: #fcd34d; }
  .status-txt { font-size: 0.92rem; font-weight: 600; margin-top: 5px; }
  .motivo-txt {
    display: none; margin-top: 7px; padding: 5px 9px; border-radius: 8px;
    background: rgba(0,0,0,0.35); font-size: 0.76rem; color: #fca5a5; font-weight: 600;
  }

  /* POÇO DO ELEVADOR */
  .shaft {
    background: var(--panel); border: 1px solid var(--border); border-radius: 12px;
    padding: 9px; display: flex; flex-direction: column; gap: 7px;
  }
  .floor-row {
    display: grid; grid-template-columns: 72px 1fr 24px; align-items: center; gap: 8px;
    background: var(--card); border: 1px solid var(--border); border-radius: 9px; padding: 7px 9px;
  }
  .floor-row.active { border-color: var(--green); background: rgba(34,197,94,0.1); }
  .floor-label { font-size: 0.82rem; font-weight: 700; }
  .cabin-slot {
    height: 26px; border-radius: 6px; background: var(--panel); border: 1px dashed var(--border);
    display: flex; align-items: center; justify-content: center; font-size: 0.73rem; color: var(--muted);
  }
  .cabin-here {
    width: 100%; height: 100%; border-radius: 5px;
    background: linear-gradient(90deg, #0284c7, #22c55e);
    color: #fff; font-weight: 800; display: flex; align-items: center; justify-content: center;
    box-shadow: 0 0 10px rgba(34,197,94,0.4);
  }
  .cabin-here.door-open { background: linear-gradient(90deg, #16a34a, #4ade80); }
  .call-led { width: 11px; height: 11px; border-radius: 50%; background: var(--border); margin: 0 auto; }
  .call-led.on { background: var(--accent); box-shadow: 0 0 9px var(--accent); }

  /* DIAGRAMA FSM */
  .fsm-grid { display: grid; grid-template-columns: repeat(3, 1fr); gap: 5px; }
  .fsm-node {
    padding: 6px 4px; border-radius: 7px; font-size: 0.68rem; font-weight: 700; text-align: center;
    background: var(--panel); border: 1px solid var(--border); color: var(--muted);
  }
  .fsm-node.active { background: var(--accent); color: #080c14; border-color: var(--accent); }
  .fsm-node.err { background: var(--red); color: #fff; border-color: var(--red); }

  /* KPIS */
  .kpis { display: grid; grid-template-columns: repeat(3, 1fr); gap: 7px; }
  .kpi { background: var(--panel); border: 1px solid var(--border); border-radius: 10px; padding: 8px 6px; text-align: center; }
  .kpi small { display: block; font-size: 0.66rem; color: var(--muted); }
  .kpi strong { font-size: 0.98rem; }

  /* BOTÕES DE ANDARES */
  .floor-btns { display: grid; grid-template-columns: 1fr 1fr; gap: 9px; }
  button.ctrl {
    border: none; border-radius: 11px; padding: 14px 10px; font-size: 0.94rem;
    font-weight: 700; color: #fff; background: #1e293b; cursor: pointer;
    transition: transform 0.1s, background 0.2s;
  }
  button.ctrl:hover { background: #334155; }
  button.ctrl:active { transform: scale(0.97); }
  button.ctrl.chamado { background: #0284c7; box-shadow: 0 0 13px rgba(2,132,199,0.65); }

  .demo-row { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
  .btn-tour { padding: 11px 8px; font-size: 0.8rem; background: linear-gradient(135deg, #0369a1, #2563eb); }
  .btn-auto { padding: 11px 8px; font-size: 0.8rem; background: #334155; }
  .btn-auto.on { background: #16a34a; box-shadow: 0 0 12px rgba(22,163,74,0.5); }

  /* ESTATÍSTICAS POR ANDAR */
  .stats-box {
    background: var(--panel); border: 1px solid var(--border); border-radius: 10px;
    padding: 10px; display: flex; flex-direction: column; gap: 6px;
  }
  .stat-line { display: grid; grid-template-columns: 54px 1fr 28px; align-items: center; gap: 8px; font-size: 0.75rem; }
  .bar-bg { height: 8px; background: var(--card); border-radius: 99px; overflow: hidden; border: 1px solid var(--border); }
  .bar-fill { height: 100%; width: 0%; background: var(--accent); transition: width 0.35s; }

  /* ÁUDIO */
  .vol-bars { display: grid; grid-template-columns: repeat(6, 1fr); gap: 5px; }
  .vbar {
    padding: 9px 3px; font-size: 0.78rem; background: var(--panel); color: var(--text);
    border: 1px solid var(--border); border-radius: 8px; font-weight: 700; cursor: pointer;
  }
  .vbar.active { background: var(--accent); color: #080c14; border-color: var(--accent); }
  .vbar.mudo-on { background: var(--purple); color: #fff; border-color: var(--purple); }

  .music-list { display: flex; flex-direction: column; gap: 6px; }
  .m-btn {
    display: flex; justify-content: space-between; align-items: center;
    padding: 10px 12px; font-size: 0.82rem; background: var(--panel); color: var(--text);
    border: 1px solid var(--border); border-radius: 9px; font-weight: 600; cursor: pointer;
  }
  .m-btn.active { border-color: var(--green); background: rgba(34,197,94,0.14); color: var(--green); }

  /* SEGURANÇA E LOG */
  .btn-manut { width: 100%; padding: 11px; font-size: 0.84rem; background: #b45309; }
  .unlock-row { display: flex; gap: 7px; }
  input {
    flex: 1; padding: 10px 11px; border-radius: 10px; border: 1px solid var(--border);
    background: var(--panel); color: var(--text); font-size: 0.88rem; outline: none;
  }
  .btn-unlock { padding: 10px 14px; background: #16a34a; font-size: 0.85rem; }

  .log-box {
    background: var(--panel); border: 1px solid var(--border); border-radius: 10px;
    padding: 9px; height: 135px; overflow-y: auto; font-family: ui-monospace, Menlo, monospace;
    font-size: 0.72rem; color: var(--muted); display: flex; flex-direction: column; gap: 4px;
  }
  .log-item b { color: var(--accent); }
  .hidden { display: none !important; }

  .toast {
    position: fixed; bottom: 16px; right: 16px; background: #1e293b; color: #fff;
    border-left: 4px solid var(--accent); padding: 11px 15px; border-radius: 10px;
    font-size: 0.82rem; font-weight: 600; box-shadow: 0 10px 25px rgba(0,0,0,0.45);
    opacity: 0; transform: translateY(15px); pointer-events: none; transition: 0.25s; z-index: 99;
  }
  .toast.show { opacity: 1; transform: translateY(0); }
</style>
</head>
<body>
<div class="container">

  <!-- TOPO -->
  <div class="topbar">
    <div class="brand">
      <h1>PROSAMI 2026 • SUPERVISÃO SCADA</h1>
      <span>Colégio São Miguel • Automação & Telemetria em Tempo Real</span>
    </div>
    <div class="tools">
      <div class="pill"><span id="connDot" class="dot"></span><span id="connTxt">Conectando...</span></div>
      <div class="pill">Ping: <span id="pingTxt">-- ms</span></div>
      <div class="pill">Uptime: <span id="uptimeTxt">00:00</span></div>
      <button id="btnVoz" class="tool-btn" onclick="toggleVoz()">🗣️ Voz: OFF</button>
      <button id="btnKiosk" class="tool-btn" onclick="toggleKiosk()">🔓 Modo Admin</button>
      <button class="tool-btn" onclick="toggleTema()">🌓 Tema</button>
    </div>
  </div>

  <div class="grid">

    <!-- COLUNA 1: POSIÇÃO, POÇO & FSM -->
    <div class="card">
      <div class="card-title">
        <span>Cabine & Poço</span>
        <span id="dirBadge">● PARADO</span>
      </div>

      <div id="visor" class="visor">
        <div id="andarTxt" class="andar-big">--</div>
        <div id="statusTxt" class="status-txt">Aguardando Arduino...</div>
        <div id="motivoTxt" class="motivo-txt"></div>
      </div>

      <div class="shaft">
        <div id="row3" class="floor-row"><span class="floor-label">3º Andar</span><div id="slot3" class="cabin-slot">--</div><div id="led3" class="call-led"></div></div>
        <div id="row2" class="floor-row"><span class="floor-label">2º Andar</span><div id="slot2" class="cabin-slot">--</div><div id="led2" class="call-led"></div></div>
        <div id="row1" class="floor-row"><span class="floor-label">1º Andar</span><div id="slot1" class="cabin-slot">--</div><div id="led1" class="call-led"></div></div>
        <div id="row0" class="floor-row"><span class="floor-label">Térreo</span><div id="slot0" class="cabin-slot">--</div><div id="led0" class="call-led"></div></div>
      </div>

      <div class="card-title"><span>Máquina de Estados (FSM)</span><span>Tempo Real</span></div>
      <div class="fsm-grid">
        <div id="fsm0" class="fsm-node">0. INIT</div>
        <div id="fsm1" class="fsm-node">1. PARADO</div>
        <div id="fsm2" class="fsm-node">2. MOVIMENTO</div>
        <div id="fsm3" class="fsm-node">3. ALINHANDO</div>
        <div id="fsm4" class="fsm-node">4. PORTA</div>
        <div id="fsm5" class="fsm-node">5/6. BLOQUEIO</div>
      </div>

      <div class="kpis">
        <div class="kpi"><small>VIAGENS</small><strong id="viagensTxt">0</strong></div>
        <div class="kpi"><small>DISTÂNCIA EST.</small><strong id="distTxt">0.0 m</strong></div>
        <div class="kpi"><small>TRILHA / VOL</small><strong id="tvTxt">#1 • 4/5</strong></div>
      </div>
    </div>

    <!-- COLUNA 2: CHAMADAS, AUTOMAÇÃO & ESTATÍSTICAS -->
    <div class="card">
      <div class="card-title">
        <span>Painel de Chamadas</span>
        <span>Algoritmo SCAN</span>
      </div>

      <div class="floor-btns">
        <button id="b3" class="ctrl" onclick="chamarAndar(3)">3º Andar</button>
        <button id="b2" class="ctrl" onclick="chamarAndar(2)">2º Andar</button>
        <button id="b1" class="ctrl" onclick="chamarAndar(1)">1º Andar</button>
        <button id="b0" class="ctrl" onclick="chamarAndar(0)">Térreo</button>
      </div>

      <div class="demo-row">
        <button class="ctrl btn-tour" onclick="iniciarTour()">🚀 Tour 4 Andares</button>
        <button id="btnAuto" class="ctrl btn-auto" onclick="toggleAutoDemo()">🤖 Auto-Demo: OFF</button>
      </div>

      <div class="card-title">
        <span>Fluxo por Andar (Sessão)</span>
        <span style="cursor:pointer; color:var(--accent);" onclick="zerarStats()">Zerar</span>
      </div>
      <div class="stats-box">
        <div class="stat-line"><span>3º Andar</span><div class="bar-bg"><div id="bar3" class="bar-fill"></div></div><strong id="cnt3">0</strong></div>
        <div class="stat-line"><span>2º Andar</span><div class="bar-bg"><div id="bar2" class="bar-fill"></div></div><strong id="cnt2">0</strong></div>
        <div class="stat-line"><span>1º Andar</span><div class="bar-bg"><div id="bar1" class="bar-fill"></div></div><strong id="cnt1">0</strong></div>
        <div class="stat-line"><span>Térreo</span><div class="bar-bg"><div id="bar0" class="bar-fill"></div></div><strong id="cnt0">0</strong></div>
      </div>

      <div id="secZone" style="display:flex; flex-direction:column; gap:10px;">
        <div class="card-title"><span>Segurança & EEPROM</span><span>Proteção</span></div>
        <button class="ctrl btn-manut" onclick="travarManut()">🛠️ Travar para Manutenção</button>
        <div class="unlock-row">
          <input type="password" id="senha" placeholder="Senha de desbloqueio..." onkeydown="if(event.key==='Enter')desbloquear()">
          <button class="ctrl btn-unlock" onclick="desbloquear()">Liberar</button>
        </div>
      </div>
    </div>

    <!-- COLUNA 3: ESTÚDIO DE ÁUDIO & LOG EXPORTÁVEL -->
    <div class="card">
      <div class="card-title">
        <span>Volume do Buzzer</span>
        <span id="volLabel">Nível 4 / 5</span>
      </div>

      <div class="vol-bars">
        <button id="vb0" class="vbar" onclick="enviarCmd('vol 0', 'Buzzer silenciado (Mudo)')">Mudo</button>
        <button id="vb1" class="vbar" onclick="enviarCmd('vol 1', 'Volume: 1/5')">1</button>
        <button id="vb2" class="vbar" onclick="enviarCmd('vol 2', 'Volume: 2/5')">2</button>
        <button id="vb3" class="vbar" onclick="enviarCmd('vol 3', 'Volume: 3/5')">3</button>
        <button id="vb4" class="vbar" onclick="enviarCmd('vol 4', 'Volume: 4/5')">4</button>
        <button id="vb5" class="vbar" onclick="enviarCmd('vol 5', 'Volume: 5/5 (Máx)')">5</button>
      </div>

      <div class="card-title">
        <span>Repertório Musical</span>
        <span>3 Clássicos</span>
      </div>

      <div class="music-list">
        <button id="m1" class="m-btn" onclick="enviarCmd('musica 1', 'Trilha 1: Minueto em Sol')">
          <span>1. Minueto em Sol (Bach)</span><span id="m1tag"></span>
        </button>
        <button id="m2" class="m-btn" onclick="enviarCmd('musica 2', 'Trilha 2: Für Elise')">
          <span>2. Für Elise (Beethoven)</span><span id="m2tag"></span>
        </button>
        <button id="m3" class="m-btn" onclick="enviarCmd('musica 3', 'Trilha 3: Ode à Alegria')">
          <span>3. Ode à Alegria (Beethoven)</span><span id="m3tag"></span>
        </button>
      </div>

      <div class="card-title">
        <span>Histórico de Eventos</span>
        <span>
          <a style="color:var(--accent); cursor:pointer; margin-right:8px;" onclick="exportarCSV()">📥 CSV</a>
          <a id="btnLimparLog" style="color:var(--muted); cursor:pointer;" onclick="limparLog()">Limpar</a>
        </span>
      </div>
      <div id="logBox" class="log-box"></div>
    </div>

  </div>
</div>

<div id="toast" class="toast"></div>

<script>
let ultimoEstado = -1;
let ultimoAndar  = -99;
let conectado    = false;
let vozAtiva     = false;
let modoKiosk    = false;
let autoDemo     = false;
let autoTimer    = 0;
let visitasAndar = [0, 0, 0, 0];
let historicoCsv = [['Horario', 'Evento']];

function horaAgora() {
  return new Date().toTimeString().slice(0, 8);
}

function falar(texto) {
  if (!vozAtiva || !('speechSynthesis' in window)) return;
  window.speechSynthesis.cancel();
  const u = new SpeechSynthesisUtterance(texto);
  u.lang = 'pt-BR';
  u.rate = 1.08;
  window.speechSynthesis.speak(u);
}

function addLog(msg) {
  const h = horaAgora();
  historicoCsv.push([h, msg]);
  const box = document.getElementById('logBox');
  const item = document.createElement('div');
  item.className = 'log-item';
  item.innerHTML = `<b>[${h}]</b> ${msg}`;
  box.prepend(item);
  if (box.children.length > 50) box.removeChild(box.lastChild);
}

function limparLog() {
  document.getElementById('logBox').innerHTML = '';
  historicoCsv = [['Horario', 'Evento']];
  addLog('Histórico reiniciado.');
}

function exportarCSV() {
  const csv = historicoCsv.map(l => l.map(c => `"${c}"`).join(',')).join('\n');
  const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
  const a = document.createElement('a');
  a.href = URL.createObjectURL(blob);
  a.download = `prosami2026_elevador_${horaAgora().replace(/:/g,'-')}.csv`;
  a.click();
  showToast('Relatório CSV baixado!');
}

let toastTimer;
function showToast(msg) {
  const t = document.getElementById('toast');
  t.innerText = msg;
  t.classList.add('show');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => t.classList.remove('show'), 2200);
}

function toggleTema() {
  document.body.classList.toggle('light');
}

function toggleVoz() {
  vozAtiva = !vozAtiva;
  const b = document.getElementById('btnVoz');
  b.classList.toggle('on', vozAtiva);
  b.innerText = vozAtiva ? '🗣️ Voz: ON' : '🗣️ Voz: OFF';
  if (vozAtiva) falar('Sintetizador de voz da cabine ativado.');
}

function toggleKiosk() {
  modoKiosk = !modoKiosk;
  const b = document.getElementById('btnKiosk');
  b.classList.toggle('on', modoKiosk);
  b.innerText = modoKiosk ? '🔒 Modo Visitante' : '🔓 Modo Admin';
  document.getElementById('secZone').classList.toggle('hidden', modoKiosk);
  document.getElementById('btnLimparLog').classList.toggle('hidden', modoKiosk);
  showToast(modoKiosk ? 'Modo Visitante ativado (controles críticos ocultos)' : 'Modo Administrador ativado');
}

function toggleAutoDemo() {
  autoDemo = !autoDemo;
  const b = document.getElementById('btnAuto');
  b.classList.toggle('on', autoDemo);
  b.innerText = autoDemo ? '🤖 Auto-Demo: ON' : '🤖 Auto-Demo: OFF';
  addLog(autoDemo ? 'Piloto Automático (Auto-Demo) ativado.' : 'Piloto Automático desativado.');
}

function zerarStats() {
  visitasAndar = [0, 0, 0, 0];
  atualizarBarrasStats();
  showToast('Contadores de andar zerados.');
}

function atualizarBarrasStats() {
  const max = Math.max(1, ...visitasAndar);
  for (let i = 0; i < 4; i++) {
    document.getElementById('cnt' + i).innerText = visitasAndar[i];
    document.getElementById('bar' + i).style.width = Math.round((visitasAndar[i] / max) * 100) + '%';
  }
}

function enviarCmd(c, feedback) {
  if (feedback) { showToast(feedback); addLog(feedback); }
  fetch('/cmd?c=' + encodeURIComponent(c)).catch(() => showToast('Sem resposta do ESP-01'));
}

function chamarAndar(a) {
  const nomes = ['Térreo', '1º Andar', '2º Andar', '3º Andar'];
  enviarCmd(String(a), `Chamada: ${nomes[a]}`);
}

function iniciarTour() {
  showToast('Tour Completo iniciado!');
  addLog('Tour Completo: chamando Térreo, 1º, 2º e 3º andar.');
  falar('Iniciando tour completo por todos os andares.');
  [0, 1, 2, 3].forEach((a, i) => setTimeout(() => fetch('/cmd?c=' + a), i * 140));
}

function travarManut() {
  if (confirm('Travar o elevador em Modo de Manutenção agora?')) {
    enviarCmd('manut', 'Sistema travado manualmente para MANUTENÇÃO.');
  }
}

function desbloquear() {
  const el = document.getElementById('senha');
  const s = el.value.trim();
  if (!s) return;
  enviarCmd(s, 'Senha enviada.');
  el.value = '';
}

document.addEventListener('keydown', (e) => {
  if (document.activeElement.tagName === 'INPUT') return;
  if (['0', '1', '2', '3'].includes(e.key)) chamarAndar(Number(e.key));
  else if (e.key === '+' || e.key === '=') enviarCmd('vol+', 'Volume +');
  else if (e.key === '-') enviarCmd('vol-', 'Volume -');
  else if (e.key.toLowerCase() === 'm') enviarCmd('mudo', 'Mudo alternado');
});

function formatarUptime(seg) {
  return String(Math.floor(seg / 60)).padStart(2, '0') + ':' + String(seg % 60).padStart(2, '0');
}

addLog('Supervisão SCADA iniciada.');

setInterval(() => {
  const t0 = performance.now();
  fetch('/status')
    .then(r => r.json())
    .then(d => {
      document.getElementById('pingTxt').innerText = Math.round(performance.now() - t0) + ' ms';
      document.getElementById('uptimeTxt').innerText = formatarUptime(d.uptime || 0);

      const dot = document.getElementById('connDot');
      const connTxt = document.getElementById('connTxt');
      if (d.linkOk) {
        dot.classList.add('online');
        connTxt.innerText = 'Arduino Online';
        if (!conectado) { conectado = true; addLog('Link serial com Arduino UNO ativo.'); }
      } else {
        dot.classList.remove('online');
        connTxt.innerText = 'Sem sinal Arduino';
      }

      const visor = document.getElementById('visor');
      const andarEl = document.getElementById('andarTxt');
      const statusEl = document.getElementById('statusTxt');
      const motivoEl = document.getElementById('motivoTxt');
      const dirBadge = document.getElementById('dirBadge');

      visor.className = 'visor';
      motivoEl.style.display = 'none';
      if (d.estado === 5) visor.classList.add('fogo');
      if (d.estado === 6) visor.classList.add('manut');

      if (d.motivo > 0) {
        const motivos = ['', 'Causa: Sensor de Incêndio (Pino 2)', 'Causa: Timeout mecânico (>10s)', 'Causa: Travado via painel remoto'];
        motivoEl.innerText = motivos[d.motivo] || '';
        motivoEl.style.display = 'block';
      }

      const nomesAndar = ['TÉRREO', '1º ANDAR', '2º ANDAR', '3º ANDAR'];
      const falaAndar  = ['Térreo', 'Primeiro andar', 'Segundo andar', 'Terceiro andar'];
      andarEl.innerText = (d.andar >= 0 && d.andar <= 3) ? nomesAndar[d.andar] : '...';

      const nomesEstado = [
        'Inicializando (indo ao Térreo)',
        'Elevador Parado',
        d.direcao === 1 ? '▲ Subindo' : '▼ Descendo',
        'Alinhando na porta...',
        'Porta Aberta',
        '🔥 INCÊNDIO! SISTEMA TRAVADO',
        '⚠️ MANUTENÇÃO! SISTEMA TRAVADO'
      ];
      statusEl.innerText = nomesEstado[d.estado] || 'Operando';

      if (d.estado === 2) {
        dirBadge.innerText = d.direcao === 1 ? '▲ SUBINDO' : '▼ DESCENDO';
        dirBadge.style.color = '#38bdf8';
      } else if (d.estado === 4) {
        dirBadge.innerText = '🚪 PORTA ABERTA';
        dirBadge.style.color = '#22c55e';
      } else if (d.estado >= 5) {
        dirBadge.innerText = '⛔ BLOQUEADO';
        dirBadge.style.color = '#ef4444';
      } else {
        dirBadge.innerText = '● PRONTO';
        dirBadge.style.color = 'var(--muted)';
      }

      // FSM Nodes
      for (let s = 0; s <= 5; s++) {
        const node = document.getElementById('fsm' + s);
        node.className = 'fsm-node';
        if (s < 5 && d.estado === s) node.classList.add('active');
        if (s === 5 && (d.estado === 5 || d.estado === 6)) node.classList.add('err');
      }

      // Eventos & Voz
      if (ultimoAndar !== -99 && d.andar !== ultimoAndar && d.andar >= 0) {
        addLog(`Cabine no ${nomesAndar[d.andar]}.`);
      }
      if (ultimoEstado !== -1 && d.estado !== ultimoEstado) {
        if (d.estado === 2) falar(d.direcao === 1 ? 'Subindo.' : 'Descendo.');
        if (d.estado === 4 && d.andar >= 0) {
          visitasAndar[d.andar]++;
          atualizarBarrasStats();
          falar(`${falaAndar[d.andar]}. Porta aberta.`);
        }
        if (d.estado === 5) { addLog('EMERGÊNCIA: Incêndio detectado!'); falar('Atenção. Alerta de incêndio. Evacuando para o térreo.'); }
        if (d.estado === 6) { addLog('Sistema em Manutenção.'); falar('Elevador bloqueado para manutenção.'); }
      }
      ultimoAndar = d.andar;
      ultimoEstado = d.estado;

      // Piloto Automático (Auto-Demo)
      if (autoDemo && d.estado === 1 && Date.now() - autoTimer > 3500) {
        autoTimer = Date.now();
        let alvo = Math.floor(Math.random() * 4);
        if (alvo === d.andar) alvo = (d.andar + 1) % 4;
        chamarAndar(alvo);
      }

      // Poço Visual
      for (let i = 0; i < 4; i++) {
        const row = document.getElementById('row' + i);
        const slot = document.getElementById('slot' + i);
        const led = document.getElementById('led' + i);
        const btn = document.getElementById('b' + i);

        led.classList.toggle('on', d.fila[i] === 1);
        btn.classList.toggle('chamado', d.fila[i] === 1);

        if (d.andar === i) {
          row.classList.add('active');
          const pTxt = (d.estado === 4) ? '🚪 PORTA ABERTA' : (d.estado === 2 ? (d.direcao === 1 ? '▲ SUBINDO' : '▼ DESCENDO') : '■ CABINE');
          slot.innerHTML = `<div class="cabin-here ${d.estado === 4 ? 'door-open' : ''}">${pTxt}</div>`;
        } else {
          row.classList.remove('active');
          slot.innerHTML = d.fila[i] === 1 ? 'Na fila...' : '--';
        }
      }

      // KPIs & Áudio
      document.getElementById('viagensTxt').innerText = d.viagens;
      document.getElementById('distTxt').innerText = (d.viagens * 0.35).toFixed(1) + ' m';
      document.getElementById('tvTxt').innerText = `#${d.musica} • ${d.volume}/5`;
      document.getElementById('volLabel').innerText = d.volume === 0 ? 'Mudo (0/5)' : `Nível ${d.volume} / 5`;

      for (let v = 0; v <= 5; v++) {
        const vb = document.getElementById('vb' + v);
        vb.className = 'vbar';
        if (d.volume === v) vb.classList.add(v === 0 ? 'mudo-on' : 'active');
      }
      for (let m = 1; m <= 3; m++) {
        const mb = document.getElementById('m' + m);
        const tag = document.getElementById('m' + m + 'tag');
        mb.classList.toggle('active', d.musica === m);
        tag.innerText = (d.musica === m) ? 'ATIVA' : '';
      }
    })
    .catch(() => {
      document.getElementById('connDot').classList.remove('online');
      document.getElementById('connTxt').innerText = 'Wi-Fi desconectado';
    });
}, 450);
</script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send_P(200, "text/html", PAGINA_HTML);
}

void handleStatus() {
  bool linkOk = (ultimoPacoteArduino > 0) && (millis() - ultimoPacoteArduino < 4000);
  unsigned long uptimeSeg = millis() / 1000;

  String json = "{";
  json += "\"linkOk\":" + String(linkOk ? "true" : "false") + ",";
  json += "\"uptime\":" + String(uptimeSeg) + ",";
  json += "\"estado\":" + String(estadoFSM) + ",";
  json += "\"andar\":" + String(andarAtual) + ",";
  json += "\"direcao\":" + String(direcao) + ",";
  json += "\"fila\":[" + String(fila[0]) + "," + String(fila[1]) + "," + String(fila[2]) + "," + String(fila[3]) + "],";
  json += "\"volume\":" + String(volume) + ",";
  json += "\"motivo\":" + String(motivo) + ",";
  json += "\"viagens\":" + String(viagens) + ",";
  json += "\"musica\":" + String(musica);
  json += "}";
  server.send(200, "application/json", json);
}

void handleCmd() {
  if (server.hasArg("c")) {
    String cmd = server.arg("c");
    cmd.trim();
    if (cmd.length() > 0) {
      Serial.println(cmd);
    }
  }
  server.send(200, "text/plain", "OK");
}

void lerTelemetriaArduino() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n') {
      bufferSerial.trim();
      if (bufferSerial.startsWith("STAT:")) {
        String dados = bufferSerial.substring(5);
        int p1 = dados.indexOf(',');
        int p2 = dados.indexOf(',', p1 + 1);
        int p3 = dados.indexOf(',', p2 + 1);
        int p4 = dados.indexOf(',', p3 + 1);
        int p5 = dados.indexOf(',', p4 + 1);
        int p6 = dados.indexOf(',', p5 + 1);
        int p7 = dados.indexOf(',', p6 + 1);

        if (p1 > 0 && p7 > p6) {
          estadoFSM  = dados.substring(0, p1).toInt();
          andarAtual = dados.substring(p1 + 1, p2).toInt();
          direcao    = dados.substring(p2 + 1, p3).toInt();
          String f   = dados.substring(p3 + 1, p4);
          if (f.length() >= 4) {
            for (int i = 0; i < 4; i++) fila[i] = (f.charAt(i) == '1') ? 1 : 0;
          }
          volume  = dados.substring(p4 + 1, p5).toInt();
          motivo  = dados.substring(p5 + 1, p6).toInt();
          viagens = dados.substring(p6 + 1, p7).toInt();
          musica  = dados.substring(p7 + 1).toInt();
          ultimoPacoteArduino = millis();
        }
      }
      bufferSerial = "";
    } else {
      bufferSerial += c;
    }
  }
}

void setup() {
  Serial.begin(9600);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(SSID_AP, SENHA_AP);

  server.on("/", handleRoot);
  server.on("/status", handleStatus);
  server.on("/cmd", handleCmd);
  server.begin();
}

void loop() {
  lerTelemetriaArduino();
  server.handleClient();
}