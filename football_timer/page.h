#pragma once
// Phone web page, served by the ESP32 at http://192.168.4.1
// Everything is inline: the phone has no internet while on the timer's Wi-Fi.

const char PAGE[] PROGMEM = R"rawliteral(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">
<meta name="theme-color" content="#4E2F75">
<meta name="apple-mobile-web-app-capable" content="yes">
<meta name="mobile-web-app-capable" content="yes">
<meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">
<meta name="apple-mobile-web-app-title" content="Timer">
<link rel="apple-touch-icon" href="/icon-180.png">
<link rel="icon" type="image/png" href="/icon-192.png">
<link rel="manifest" href="/manifest.json">
<title>Football Timer</title>
<script>
  // screen theme: "light" (default, for outdoors), "dark" or "auto" (follow the phone)
  var theme = 'light';
  try { theme = localStorage.getItem('theme') || 'light'; } catch (e) {}
  document.documentElement.dataset.theme = theme;
</script>
<style>
:root{
  /* club colors, the same as ik-dien-trainingen */
  --brand:#4E2F75; --brand-dark:#3A1F5C; --brand-accent:#6B3FA0; --brand-soft:#e4dcef; --brand-text:#4E2F75;
  /* outdoor light theme (the default): extra contrast so it stays readable in sunlight */
  --bg:#EFEBF4; --card:#ffffff; --text:#0d0a14; --muted:#4a4458; --line:#cbc2d8;
  /* states: purple = ready for the next player, green = clock running.
     All dark enough for white text in the sun. */
  --idle:#5b5468; --wait:#b45309; --ready:#4E2F75; --run:#15803d; --bad:#c81e1e; --go:#15803d;
  --toast-act:#d2bdf2;
}
/* dark: chosen on the phone (Options -> Screen), or "Auto" with the phone in dark mode */
:root[data-theme="dark"]{ --bg:#120d1a; --card:#1d1628; --text:#f3f0f7; --muted:#a79fb5; --line:#32283f;
  --brand-soft:#2c2140; --brand-text:#c4a8ec; --ready:#6B3FA0; --idle:#4a4357; --wait:#d97706; --bad:#dc2626; --toast-act:#4E2F75; color-scheme:dark; }
@media (prefers-color-scheme: dark){
  :root[data-theme="auto"]{ --bg:#120d1a; --card:#1d1628; --text:#f3f0f7; --muted:#a79fb5; --line:#32283f;
    --brand-soft:#2c2140; --brand-text:#c4a8ec; --ready:#6B3FA0; --idle:#4a4357; --wait:#d97706; --bad:#dc2626; --toast-act:#4E2F75; color-scheme:dark; }
}
*{box-sizing:border-box;-webkit-tap-highlight-color:transparent}
html,body{margin:0;background:var(--bg);color:var(--text);
  font:16px/1.4 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,sans-serif}
main{max-width:520px;margin:0 auto;padding:14px 16px calc(96px + env(safe-area-inset-bottom))}
.tab:not(.on){display:none}
.tab>:first-child{margin-top:0}
/* bottom tab bar */
.tabs{position:fixed;left:0;right:0;bottom:0;z-index:5;background:var(--card);border-top:1px solid var(--line);
  padding:6px 8px calc(6px + env(safe-area-inset-bottom));display:flex;justify-content:center}
.tabs .in{display:flex;width:100%;max-width:520px}
.tabs button{flex:1;display:flex;flex-direction:column;align-items:center;gap:2px;border:0;background:none;
  padding:6px 4px;font-size:12px;font-weight:600;color:var(--muted);border-radius:10px;position:relative}
.tabs button svg{width:26px;height:26px}
.tabs button.on{color:var(--brand-text)}
.tabs button.on svg{stroke-width:2.4}
.tabs .badge{position:absolute;top:2px;left:calc(50% + 8px);min-width:18px;height:18px;padding:0 5px;border-radius:9px;
  background:var(--brand);color:#fff;font-size:11px;line-height:18px;font-variant-numeric:tabular-nums}
.tabs .live{position:absolute;top:5px;left:calc(50% + 10px);width:9px;height:9px;border-radius:50%;background:var(--run);
  box-shadow:0 0 0 2px var(--card)}
.glance{display:flex;justify-content:space-between;gap:10px;margin-top:10px;font-size:15px;font-variant-numeric:tabular-nums}
.glance>span{min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.glance b{font-weight:700}
.glance .best b{color:var(--brand-text)}
.rows{margin:0}
.rows div{display:flex;justify-content:space-between;gap:12px;padding:9px 0;border-top:1px solid var(--line);font-size:15px}
.rows div:first-child{border-top:0}
.rows dt{color:var(--muted)}
.rows dd{margin:0;text-align:right;font-weight:600;font-variant-numeric:tabular-nums}
.rows dd small{display:block;font-size:13px;font-weight:500;color:var(--muted)}
/* lost connection: a band under the header, and the controls pause */
.offline{background:var(--bad);color:#fff;padding:10px 16px;font-size:15px;line-height:1.35}
.offline .in{max-width:520px;margin:0 auto;display:flex;gap:10px;align-items:flex-start}
.offline b{display:block}
.offline .spin{flex:none;width:16px;height:16px;margin-top:2px;border:2px solid rgba(255,255,255,.4);border-top-color:#fff;
  border-radius:50%;animation:spin 1s linear infinite}
@keyframes spin{to{transform:rotate(360deg)}}
@media (prefers-reduced-motion: reduce){.offline .spin{animation:none}}
body.lost main button,body.lost main input{pointer-events:none;opacity:.45}
body.lost .hero{filter:grayscale(1);opacity:.6}
body.lost #themeSeg button,body.lost #testPhone{pointer-events:auto;opacity:1}   /* these work without the box */
/* message with an Undo button, just above the tab bar */
.toast{position:fixed;left:12px;right:12px;bottom:calc(76px + env(safe-area-inset-bottom));z-index:8;
  max-width:496px;margin:0 auto;display:flex;align-items:center;gap:12px;padding:12px 8px 12px 16px;
  background:var(--text);color:var(--card);border-radius:12px;box-shadow:0 8px 24px rgba(0,0,0,.25);
  font-size:15px;transition:opacity .2s,transform .2s}
.toast.hidden{display:flex!important;opacity:0;transform:translateY(12px);pointer-events:none}
.toast span{flex:1;min-width:0}
.toast button{flex:none;background:none;border:0;color:var(--toast-act);padding:8px 12px;font-size:15px;font-weight:800}
@media (prefers-reduced-motion: reduce){.toast{transition:none}}
.empty{text-align:center;padding:28px 16px;color:var(--muted)}
.empty b{display:block;color:var(--text);font-size:17px;margin-bottom:4px}
.top{background:linear-gradient(135deg,var(--brand),var(--brand-dark));color:#fff;
  padding:max(10px,env(safe-area-inset-top)) 16px 10px;box-shadow:0 4px 12px rgba(0,0,0,.12)}
.top .in{max-width:520px;margin:0 auto;display:flex;align-items:center;justify-content:space-between;gap:8px}
h1{font-size:18px;margin:0;white-space:nowrap;display:flex;align-items:center;gap:10px}
h1 img{height:36px;width:auto;flex:none}
.pills{display:flex;gap:6px}
.pill{display:flex;align-items:center;gap:6px;font-size:13px;color:#fff;white-space:nowrap;
  background:rgba(255,255,255,.14);border-radius:99px;padding:4px 10px}
.pill .dot.on{background:#4ade80}
/* battery pill: a small battery drawn in CSS, filled to the charge */
.batt{position:relative;width:20px;height:10px;border:1.5px solid currentColor;border-radius:3px;flex:none}
.batt::after{content:"";position:absolute;right:-4px;top:2px;width:2px;height:3px;background:currentColor;border-radius:0 1px 1px 0}
.batt i{position:absolute;left:1px;top:1px;bottom:1px;border-radius:1px;background:#4ade80}
.pill.low{background:var(--bad)}
.pills{gap:4px}
.pill.conn{padding:4px 7px}
h1{min-width:0}
h1 span{overflow:hidden;text-overflow:ellipsis}
.sr{position:absolute;width:1px;height:1px;overflow:hidden;clip:rect(0 0 0 0);white-space:nowrap}
.pill.low .batt i{background:#fff}
.dot{width:9px;height:9px;border-radius:50%;background:var(--muted)}
.dot.on{background:var(--go)} .dot.off{background:var(--bad)} .dot.hit{background:var(--wait)}

.hero{border-radius:16px;padding:18px 16px 20px;color:#fff;text-align:center;
  background:var(--idle);transition:background .2s}
.hero.wait{background:var(--wait)} .hero.ready{background:var(--ready)}
.hero.run{background:var(--run)} .hero.bad{background:var(--bad)}
.label{font-size:20px;font-weight:700;letter-spacing:.04em;text-transform:uppercase}
.sub{font-size:14px;opacity:.9;min-height:20px}
.big{font-size:min(34vw,170px);font-weight:800;line-height:1;margin:6px 0 10px;
  font-variant-numeric:tabular-nums}
.big.gate{font-size:min(22vw,120px);margin:16px 0 14px}
.bar{height:10px;border-radius:99px;background:rgba(255,255,255,.3);overflow:hidden}
.bar>div{height:100%;background:#fff;width:100%}

.wide{display:block;width:100%;margin-top:14px}
#standbyBtn{font-size:18px}
#goalBtn{font-size:30px;padding:26px 12px;background:var(--go);color:#fff;border-color:var(--go)}
#standbyBtn.wake{background:var(--brand);color:#fff;border-color:var(--brand)}
button{font:inherit;border:0;border-radius:12px;padding:16px 12px;font-weight:700;cursor:pointer;
  background:var(--card);color:var(--text);border:1px solid var(--line)}
button:active{transform:scale(.98)}
button:disabled{opacity:.4}
.hidden{display:none!important}

.card{background:var(--card);border:1px solid var(--line);border-radius:12px;box-shadow:0 2px 4px rgba(0,0,0,.05);padding:14px 16px;margin-top:14px}
.card h2{font-size:13px;text-transform:uppercase;letter-spacing:.06em;color:var(--muted);margin:0 0 10px}
.stepper{display:flex;align-items:center;justify-content:space-between;gap:10px}
.stepper button{width:56px;height:56px;padding:0;font-size:28px;border-radius:50%}
.stepper .val{font-size:40px;font-weight:800;font-variant-numeric:tabular-nums}
.stepper .val small{font-size:16px;color:var(--muted);font-weight:600}
.toggle{display:flex;align-items:center;justify-content:space-between;padding:10px 0;border-top:1px solid var(--line)}
.card h2+.toggle,.card h2+.toggle.hidden+.toggle{border-top:0}
.toggle input{width:22px;height:22px;accent-color:var(--brand-accent)}
.note{font-size:13px;color:var(--muted);margin-top:6px}
.toggle .seg{margin:0;padding:3px;border-radius:10px;flex:none}
.toggle .seg button{padding:7px 12px;font-size:14px;border-radius:8px}

.seg{display:flex;gap:4px;background:var(--card);border:1px solid var(--line);border-radius:14px;padding:4px;margin-bottom:12px}
.seg button{flex:1;border:0;border-radius:10px;padding:11px 6px;font-size:15px;background:transparent}
.seg button.on{background:var(--brand);color:#fff}
.runner{display:flex;gap:8px}
.runner input{flex:1;min-width:0;font:inherit;font-size:18px;padding:12px 14px;border-radius:12px;
  border:1px solid var(--line);background:var(--bg);color:var(--text)}
.runner button{padding:0 16px}
.chips{display:flex;flex-wrap:wrap;gap:6px;margin-top:10px}
.chips button{padding:7px 12px;border-radius:99px;font-size:14px;font-weight:600}
.chips button{background:var(--brand-soft);color:var(--brand-text);border-color:transparent}
.chips button.on{background:var(--brand);color:#fff;border-color:var(--brand)}
.results{list-style:none;margin:0;padding:0}
.results li{display:flex;justify-content:space-between;padding:8px 0;border-top:1px solid var(--line);
  font-variant-numeric:tabular-nums}
.results li:first-child{border-top:0}
.results li.best{font-weight:800;color:var(--brand-text)}
.results .n{color:var(--muted)}
.results .who{font-weight:600}
.results .rank{display:inline-block;width:26px;color:var(--muted)}
.results li.gold{color:var(--brand-text);font-weight:800}
.results li{align-items:center}
.results .right{display:flex;align-items:center;gap:10px}
.results .act{padding:5px 10px;border-radius:8px;font-size:13px;font-weight:600;min-width:64px}
.results li.inv .who,.results li.inv .tm{text-decoration:line-through;opacity:.5}
.results .tag{font-size:12px;color:var(--bad);font-weight:700;margin-left:6px}

.links{display:flex;gap:10px;margin-top:10px}
.links button{flex:1;padding:12px;font-weight:600;font-size:14px}

#unlock{position:fixed;inset:0;background:linear-gradient(160deg,var(--brand),var(--brand-dark));color:#fff;display:flex;flex-direction:column;
  align-items:center;justify-content:center;gap:28px;padding:24px;text-align:center;z-index:9}
#unlock .splash{display:flex;flex-direction:column;align-items:center;gap:10px}
#unlock .splash img{height:150px;width:auto}
#unlock h2{font-size:28px;margin:8px 0 0;letter-spacing:-.01em}
#unlock .u-info{display:flex;align-items:center;gap:8px;color:rgba(255,255,255,.8);font-size:15px;margin:0}
#unlock .dot.on{background:#4ade80}
#unlock button{background:#fff;color:var(--brand);border:0;font-size:20px;font-weight:700;
  padding:18px 0;width:min(320px,100%);border-radius:14px}
#unlock button:active{transform:scale(.98)}
#unlock .u-hint{max-width:300px;color:rgba(255,255,255,.7);font-size:13px;margin:0}
</style>
</head>
<body>
<div id="unlock">
  <div class="splash">
    <img src="/logo.png" alt="IK DIEN 1924">
    <h2 id="unlockName">Football Timer</h2>
    <p class="u-info"><span class="dot" id="unlockDot"></span><span id="unlockInfo">Connecting to the box…</span></p>
  </div>
  <button id="unlockBtn">Start training</button>
  <p class="u-hint">Turn your volume up for the start and finish sounds. On iPhone, switch the ringer on.</p>
</div>

<header class="top"><div class="in">
    <h1><img src="/logo.png" alt=""><span id="title">Football Timer</span></h1>
    <div class="pills">
      <div class="pill"><span class="dot" id="sensorDot"></span><span id="sensorTxt">Sensor</span></div>
      <div class="pill hidden" id="batPill" title="Battery"><span class="batt"><i id="batFill"></i></span><span id="batTxt"></span></div>
      <div class="pill conn"><span class="dot" id="connDot"></span><span class="sr" id="connTxt">…</span></div>
    </div>
</div></header>
<div class="offline hidden" id="offline" role="alert"><div class="in"><span class="spin"></span>
  <span><b>No connection to the box</b><span id="offlineTxt">Check that this phone is on the box’s Wi-Fi and the box is on. Trying again…</span></span>
</div></div>

<main>
  <div class="tab" id="tab-timer">
    <div class="seg" id="modeSeg">
      <button data-mode="shot">Shot clock</button>
      <button data-mode="gate">Gate</button>
      <button data-mode="start">Two boxes</button>
    </div>
    <section class="card hidden" id="roleCard" style="margin:0 0 12px">
      <h2>This box is the</h2>
      <div class="seg" id="roleSeg" style="margin:0">
        <button data-role="start">Start</button>
        <button data-role="finish">Finish</button>
      </div>
      <div class="note" id="linkNote"></div>
    </section>
    <section class="hero" id="hero">
      <div class="label" id="label">Connecting…</div>
      <div class="sub" id="sub"></div>
      <div class="big" id="big">–</div>
      <div class="bar" id="bar"><div id="barFill"></div></div>
    </section>
    <div class="glance hidden" id="glance"><span id="glLast"></span><span class="best" id="glBest"></span></div>
    <button id="goalBtn" class="wide hidden">⚽ Goal!</button>
    <button id="standbyBtn" class="wide">Standby</button>
    <section class="card hidden" id="runnerCard">
      <h2>Next runner</h2>
      <div class="runner">
        <input id="nameIn" type="text" maxlength="16" placeholder="Name" autocomplete="off" enterkeyhint="done">
        <button id="nameClear" aria-label="No name">✕</button>
      </div>
      <div class="chips" id="chips"></div>
      <div class="note" id="nextNote"></div>
    </section>
    <section class="card" id="durCard">
      <h2 id="durTitle">Seconds to score</h2>
      <div class="stepper">
        <button id="minus" aria-label="Less">−</button>
        <div class="val"><span id="durVal">5</span> <small>s</small></div>
        <button id="plus" aria-label="More">+</button>
      </div>
      <div class="note" id="lockNote">You can also turn the knob on the box.</div>
    </section>
    <button id="startBtn" class="wide" data-cmd="start">Start by hand</button>
  </div>

  <div class="tab" id="tab-results">
    <section class="card empty hidden" id="resEmpty"><b id="resEmptyTitle"></b><span id="resEmptyText"></span></section>
    <section class="card hidden" id="boardCard">
      <h2>Leaderboard</h2>
      <ol class="results" id="board"></ol>
      <div class="note" id="noBoard">Enter a name before a run to get on the leaderboard.</div>
    </section>
    <section class="card hidden" id="resultsCard">
      <h2>Last runs</h2>
      <ol class="results" id="results"></ol>
      <div class="note" id="noResults">No times yet. Pass the sensor to start.</div>
      <div class="note" id="invNote">Was a run not right? Tap <b>Invalid</b>: it stays in this list but no longer counts for the leaderboard. Tap <b>Undo</b> to count it again.</div>
      <div class="links"><button id="clearBtn">Clear all results</button></div>
    </section>
  </div>

  <div class="tab" id="tab-settings">
    <section class="card">
      <h2>Options</h2>
      <label class="toggle" id="ticksRow">Beep on the last 3 seconds <input type="checkbox" id="optTicks"></label>
      <label class="toggle">Buzzer on the box <input type="checkbox" id="optBuzz"></label>
      <label class="toggle">Sound on this phone <input type="checkbox" id="optPhone"></label>
      <div class="toggle">Screen
        <div class="seg" id="themeSeg" role="group" aria-label="Screen theme">
          <button type="button" data-theme="light">Light</button>
          <button type="button" data-theme="dark">Dark</button>
          <button type="button" data-theme="auto">Auto</button>
        </div>
      </div>
      <div class="links">
        <button data-cmd="test">Test buzzer</button>
        <button id="testPhone">Test phone sound</button>
      </div>
    </section>
    <section class="card">
      <h2>Device</h2>
      <dl class="rows">
        <div><dt>Box</dt><dd id="dvBox">–</dd></div>
        <div><dt>Address</dt><dd id="dvAddr">–</dd></div>
        <div><dt>On for</dt><dd id="dvUp">–</dd></div>
        <div><dt>Started</dt><dd id="dvBoots">–</dd></div>
        <div><dt>Last start</dt><dd id="dvWhy">–</dd></div>
        <div><dt>Phones connected</dt><dd id="dvClients">–</dd></div>
        <div><dt>Slowest loop</dt><dd><span id="dvGap">–</span><small id="dvGapWhy"></small></dd></div>
        <div><dt>Loops over 50 ms</dt><dd id="dvSlow">–</dd></div>
        <div><dt>Short passes caught</dt><dd id="dvCaught">–</dd></div>
        <div class="hidden" id="dvBatRow"><dt>Battery</dt><dd id="dvBat">–</dd></div>
      </dl>
      <div class="note">The box looks at the sensor between other jobs. These show how long the longest job kept
        it away. Reset them before a training to measure just that training.</div>
      <div class="links"><button type="button" id="diagReset">Reset measurements</button></div>
    </section>
  </div>
</main>

<div class="toast hidden" id="toast" role="status" aria-live="polite"><span id="toastMsg"></span><button type="button" id="toastBtn">Undo</button></div>

<nav class="tabs" aria-label="Sections"><div class="in">
  <button type="button" data-tab="timer"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="14" r="7"/><path d="M12 14l3-3M10 3h4M12 3v4"/></svg>Timer<span class="live hidden" id="tabLive"></span></button>
  <button type="button" data-tab="results"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M8 21h8M12 17v4M7 4h10v5a5 5 0 0 1-10 0V4zM7 6H4v1a3 3 0 0 0 3 3M17 6h3v1a3 3 0 0 1-3 3"/></svg>Results<span class="badge hidden" id="tabBadge"></span></button>
  <button type="button" data-tab="settings"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 7h10M18 7h2M4 17h4M12 17h8"/><circle cx="16" cy="7" r="2"/><circle cx="10" cy="17" r="2"/></svg>Settings</button>
</div></nav>

<script>
const $ = id => document.getElementById(id);
let S = null, remAt = 0, lastEv = null, lastTickSec = 99, online = false;
let phoneSound = true;
try { phoneSound = localStorage.getItem('phoneSound') !== '0'; } catch (e) {}
$('optPhone').checked = phoneSound;

/* ---------------- sound (Web Audio, no files needed) ---------------- */
let ctx = null;
function audio() {
  if (!ctx) { const A = window.AudioContext || window.webkitAudioContext; if (A) ctx = new A(); }
  if (ctx && ctx.state === 'suspended') ctx.resume();
  return ctx;
}
function tone(freq, dur, type, vol, when) {
  const c = audio(); if (!c || !phoneSound) return;
  const t = c.currentTime + (when || 0);
  const o = c.createOscillator(), g = c.createGain();
  o.type = type || 'sine'; o.frequency.value = freq;
  g.gain.setValueAtTime(0.0001, t);
  g.gain.exponentialRampToValueAtTime(vol, t + 0.01);
  g.gain.setValueAtTime(vol, t + Math.max(0.02, dur - 0.04));
  g.gain.exponentialRampToValueAtTime(0.0001, t + dur);
  o.connect(g); g.connect(c.destination);
  o.start(t); o.stop(t + dur + 0.05);
}
const SOUND = {
  start:   () => tone(880, 0.15, 'square', 0.3),
  tick:    () => tone(660, 0.08, 'square', 0.3),
  timeout: () => { tone(233, 1.1, 'sawtooth', 0.35); tone(311, 1.1, 'sawtooth', 0.35); buzz([400, 100, 400]); },
  goal:    () => { tone(784, 0.12, 'sine', 0.3); tone(988, 0.12, 'sine', 0.3, 0.12); tone(1319, 0.3, 'sine', 0.3, 0.24); buzz([80, 60, 80]); },
  finish:  () => { tone(880, 0.1, 'square', 0.3); tone(1320, 0.35, 'square', 0.3, 0.15); buzz([100, 80, 300]); },
};
function buzz(p) { if (phoneSound && navigator.vibrate) navigator.vibrate(p); }

/* ---------------- tabs ---------------- */
let tab = 'timer';
try { tab = localStorage.getItem('tab') || 'timer'; } catch (e) {}
function showTab(t) {
  tab = ['timer', 'results', 'settings'].includes(t) ? t : 'timer';
  document.querySelectorAll('.tab').forEach(el => el.classList.toggle('on', el.id === 'tab-' + tab));
  document.querySelectorAll('.tabs button').forEach(b => {
    b.classList.toggle('on', b.dataset.tab === tab);
    if (b.dataset.tab === tab) b.setAttribute('aria-current', 'page'); else b.removeAttribute('aria-current');
  });
  try { localStorage.setItem('tab', tab); } catch (e) {}
  window.scrollTo(0, 0);
}
document.querySelectorAll('.tabs button').forEach(b => b.onclick = () => showTab(b.dataset.tab));
showTab(tab);

$('unlockBtn').onclick = () => { audio(); tone(880, 0.08, 'sine', 0.2); $('unlock').classList.add('hidden'); };

/* ---------------- talking to the box ---------------- */
async function req(url, opts) {
  const ac = new AbortController();
  const t = setTimeout(() => ac.abort(), 1500);
  try {
    const r = await fetch(url, Object.assign({ cache: 'no-store', signal: ac.signal }, opts || {}));
    if (!r.ok) throw new Error(r.status);
    const s = await r.json();
    setOnline(true);
    apply(s);
    return s;
  } finally { clearTimeout(t); }
}
async function poll() {
  try { await req('/state'); } catch (e) { setOnline(false); }
  setTimeout(poll, 150);
}
function cmd(c) { req('/cmd?c=' + c, { method: 'POST' }).catch(() => setOnline(false)); }
function setting(k, v) { req('/settings?' + k + '=' + v, { method: 'POST' }).catch(() => setOnline(false)); }

let fails = 0;
function setOnline(on) {
  online = on;
  fails = on ? 0 : fails + 1;
  const lost = fails >= 2;
  $('offline').classList.toggle('hidden', !lost);
  document.body.classList.toggle('lost', lost);
  if (lost) $('offlineTxt').textContent = 'Check that this phone is on the Wi-Fi ' +
    (S ? 'FootballTimer' + (S.box > 1 ? S.box : '') : 'of the box') + ' and the box is on. Trying again…';
  $('connDot').className = 'dot ' + (on ? 'on' : 'off');
  $('connTxt').textContent = on ? 'Online' : 'Offline';
  $('unlockDot').className = 'dot ' + (on ? 'on' : 'off');
  if (!on) $('unlockInfo').textContent = "Can't reach the box. Is this phone on its Wi-Fi?";
}

function apply(s) {
  S = s; remAt = performance.now();
  if (lastEv !== null && s.ev !== lastEv) {
    if (s.evt === 'start') lastTickSec = 99;
    if (SOUND[s.evt]) SOUND[s.evt]();
  }
  lastEv = s.ev;
  renderStatic();
}

/* ---------------- drawing ---------------- */
const gate = () => S && (S.mode === 'gate' || S.mode === 'start');   // this box keeps the times
const fin = () => S && S.mode === 'finish';
const two = () => S && (S.mode === 'start' || S.mode === 'finish');
const wifiName = n => 'FootballTimer' + (n > 1 ? n : '');
const fmt = ms => (ms / 1000).toFixed(2);
const esc = t => String(t).replace(/[&<>"']/g, c => '&#' + c.charCodeAt(0) + ';');
const same = (a, b) => a.toLowerCase() === b.toLowerCase();

function heroInfo() {
  if (!online && !S) return ['wait', 'Connecting…', 'Join the timer’s Wi-Fi (FootballTimer…)'];
  if (fin() && S.link.ok && S.link.standby) return ['', 'Standby', 'The start box is in standby. Wake it up from the phone on the start box.'];
  if (fin()) return S.link.ok
    ? ['ready', 'Finish gate', 'Connected to box ' + S.link.box + '. Watch the times on the start box: join “' + wifiName(S.link.box) + '”.']
    : ['wait', 'Finish gate', 'Looking for the start box…'];
  const st = S.mode === 'start';
  const standby = ['', 'Standby', st ? 'Both boxes ignore their sensors. Tap Wake up to get ready.'
                                     : 'The sensor is ignored. Tap Wake up to get ready.'];
  if (gate()) switch (S.st) {
    case 'idle':    return standby;
    case 'armed':   if (st && !S.link.ok) return ['wait', 'Waiting', 'Looking for the finish box…'];
                    return S.ready ? ['ready', 'Ready', st ? 'Pass the start box to start' : 'Pass the sensor to start']
                                   : ['wait', 'Waiting', 'Clear the sensor…'];
    case 'running': return ['run', S.run ? 'Go ' + S.run + '!' : 'Go!', st ? 'Run to the finish box' : 'Come back through the gate'];
    default: {
      const last = S.res[0] || { t: 0, n: '' };
      const p = last.n && S.lb.find(x => same(x.n, last.n));
      let sub = 'Ready again in a moment…';
      if (last.x) sub = 'Marked invalid';
      else if (S.runs > 1 && last.t === S.best) sub = 'New best time of the day!';
      else if (p && p.r > 1 && p.t === last.t) sub = 'Personal best!';
      return ['ready', last.n ? last.n + ': finish!' : 'Finish!', sub];
    }
  }
  switch (S.st) {
    case 'idle':    return standby;
    case 'armed':   return S.ready ? ['ready', 'Ready', 'Dribble past the sensor']
                                   : ['wait', 'Waiting', 'Clear the sensor…'];
    case 'running': return ['run', 'Go!', 'Score! Coach: tap Goal when it goes in.'];
    default:        return S.goal ? ['ready', 'Goal!', 'Scored in ' + (S.gt / 1000).toFixed(1) + ' s']
                                  : ['bad', 'Time up', 'Ready again in a moment…'];
  }
}

function renderStatic() {
  if (!S) return;
  const name = 'Football Timer' + (S.box > 1 ? ' ' + S.box : '');
  if (document.title !== name) {
    document.title = name; $('title').textContent = name; $('unlockName').textContent = name;
    document.querySelector('meta[name="apple-mobile-web-app-title"]').content = 'Timer' + (S.box > 1 ? ' ' + S.box : '');
  }
  const modeName = { shot: 'Shot clock', gate: 'Gate', start: 'Two boxes · start', finish: 'Two boxes · finish' }[S.mode] || '';
  $('unlockInfo').textContent = 'Ready · ' + modeName + (S.mode === 'finish' ? '' : ' · ' + S.runs + (S.runs === 1 ? ' run' : ' runs') + ' saved') +
                                (S.bat >= 0 ? ' · battery ' + S.bat + '%' : '');
  const [cls, label, sub] = heroInfo();
  $('hero').className = 'hero ' + cls;
  $('label').textContent = label;
  $('sub').textContent = sub;

  const running = S.st === 'running';
  const g = gate();
  $('startBtn').disabled = running;
  document.querySelectorAll('#modeSeg button').forEach(b => {
    b.classList.toggle('on', b.dataset.mode === S.mode || (b.dataset.mode === 'start' && two()));
    b.disabled = running;
  });
  document.querySelectorAll('#roleSeg button').forEach(b => {
    b.classList.toggle('on', b.dataset.role === S.mode);
    b.disabled = running;
  });
  $('roleCard').classList.toggle('hidden', !two());
  if (two()) {
    const L = S.link;
    $('linkNote').textContent = S.mode === 'start'
      ? (L.ok ? '✅ Finish box ' + L.box + ' connected. Its sensor: ' + (L.sensor ? 'blocked' : 'clear') + '.'
              : '⏳ Looking for the finish box… Set the other box to Finish and keep it within about 30 m.')
      : (L.ok ? '✅ Connected to start box ' + L.box + '.'
              : '⏳ Looking for the start box… Set the other box to Start.');
  }
  const f = fin();
  ['durCard', 'startBtn', 'standbyBtn'].forEach(id => $(id).classList.toggle('hidden', f));
  $('goalBtn').classList.toggle('hidden', !(S.mode === 'shot' && running));
  const idle = S.st === 'idle';
  $('standbyBtn').textContent = idle ? 'Wake up' : running ? 'Stop run and standby' : 'Standby';
  $('standbyBtn').classList.toggle('wake', idle);
  $('big').classList.toggle('hidden', f);

  const max = g ? S.gmax : S.max;
  const v = pendVal !== null ? pendVal : g ? S.set.gmin : S.set.dur;
  $('durTitle').textContent = g ? 'Minimum time before finish' : 'Seconds to score';
  $('durVal').textContent = v;
  $('minus').disabled = running || v <= 1;
  $('plus').disabled = running || v >= max;
  $('lockNote').textContent = running ? 'Locked while the clock runs.'
    : g ? 'The gate ignores the sensor this long after the start, so the player can pass through. Also on the knob (1–' + max + ' s).'
        : '1–' + max + ' s. Hold + or − to go faster. Also on the knob of the box.';
  $('big').classList.toggle('gate', g);
  $('ticksRow').classList.toggle('hidden', g || f);

  $('resultsCard').classList.toggle('hidden', !g || S.res.length === 0);
  $('boardCard').classList.toggle('hidden', !g || S.res.length === 0);
  $('runnerCard').classList.toggle('hidden', !g);
  $('bar').classList.toggle('hidden', g || f);
  if (g) {
    const valid = S.res.filter(r => !r.x).length;
    setHtml('results', S.res.map(r => {
      const best = !r.x && r.t === S.best && valid > 1;
      return '<li class="' + (r.x ? 'inv' : best ? 'best' : '') + '"><span>' +
        (r.n ? '<span class="who">' + esc(r.n) + '</span>' : '<span class="n who">No name</span>') +
        (best ? ' ★' : '') + (r.x ? '<span class="tag">INVALID</span>' : '') +
        '</span><span class="right"><span class="tm">' + fmt(r.t) + ' s</span>' +
        '<button class="act" data-inv="' + r.id + '">' + (r.x ? 'Undo' : 'Invalid') + '</button></span></li>';
    }).join(''));
    $('noResults').classList.toggle('hidden', S.res.length > 0);
    $('invNote').classList.toggle('hidden', S.res.length === 0);
    $('clearBtn').disabled = S.res.length === 0;

    setHtml('board', S.lb.map((p, i) =>
      '<li class="' + (i === 0 && S.lb.length > 1 ? 'gold' : '') + '"><span><span class="rank">' + (i + 1) + '.</span>' +
      esc(p.n) + ' <span class="n">(' + p.r + (p.r === 1 ? ' run' : ' runs') + ')</span></span><span>' +
      fmt(p.t) + ' s</span></li>').join(''));
    $('noBoard').classList.toggle('hidden', S.lb.length > 0);

    renderRunner();
  }

  $('optTicks').checked = S.set.ticks;
  $('optBuzz').checked = S.set.buzz;

  // Results tab: count on the tab, and a clear message where there are no results
  $('tabBadge').textContent = S.runs > 99 ? '99+' : S.runs;
  $('tabBadge').classList.toggle('hidden', !g || !S.runs);
  $('tabLive').classList.toggle('hidden', !running);
  const noRuns = g && S.res.length === 0;
  $('resEmpty').classList.toggle('hidden', g && !noRuns);
  if (!g || noRuns) {
    $('resEmptyTitle').textContent = noRuns ? 'No runs yet' : f ? 'Results are on the start box' : 'No results in shot clock mode';
    $('resEmptyText').textContent = noRuns ? 'Pass the sensor to start the first run. Times and the leaderboard show up here.'
                                  : f ? 'Open the start box’s Wi-Fi to see the times and the leaderboard.'
                                      : 'Times are kept in Gate and Two boxes mode.';
  }
  // Timer tab: last run and best time at a glance
  const last = g ? S.res.find(r => !r.x) : null;
  $('glance').classList.toggle('hidden', !last);
  if (last) {
    const top = S.lb[0];
    $('glLast').replaceChildren('Last: ', Object.assign(document.createElement('b'), { textContent: (last.n || 'No name') + ' ' + fmt(last.t) + ' s' }));
    $('glBest').replaceChildren(S.best ? 'Best: ' : '', Object.assign(document.createElement('b'),
      { textContent: S.best ? (top && top.t === S.best ? top.n + ' ' : '') + fmt(S.best) + ' s' : '' }));
  }

  // Settings tab: device details
  const up = S.up < 3600 ? Math.floor(S.up / 60) + ' min' : Math.floor(S.up / 3600) + ' h ' + Math.floor(S.up % 3600 / 60) + ' min';
  $('dvBox').textContent = 'Box ' + S.box;
  $('dvAddr').textContent = (S.box > 1 ? 'timer' + S.box : 'timer') + '.local';
  $('dvUp').textContent = up;
  $('dvBoots').textContent = S.boots + (S.boots === 1 ? ' time' : ' times');
  $('dvWhy').textContent = S.why;
  $('dvClients').textContent = S.clients;
  $('dvGap').textContent = S.gap + ' ms';
  $('dvGapWhy').textContent = S.gap ? gapCause(S.gapwhy) + ' · ' + ago(S.gapat) : '';
  $('dvSlow').textContent = S.slow;
  $('dvCaught').textContent = S.caught;
  renderBattery();
  $('sensorDot').className = 'dot ' + (S.sensor ? 'hit' : 'on');
  $('sensorTxt').textContent = S.sensor ? 'Blocked' : 'Clear';
}

function frame() {
  if (S && gate()) {
    let t = S.res.length ? fmt(S.res[0].t) : '0.00';
    if (S.st === 'running') t = ((S.el + performance.now() - remAt) / 1000).toFixed(1);
    else if (S.st === 'armed' && S.ready && !S.res.length) t = '0.00';
    $('big').textContent = t;
  } else if (S) {
    let rem = S.dur;
    if (S.st === 'running') {
      rem = Math.max(0, S.rem - (performance.now() - remAt));
      const sec = Math.ceil(rem / 1000);
      if (sec < lastTickSec) {
        if (S.set.ticks && sec <= 3 && rem < S.dur - 200 && sec > 0) SOUND.tick();
        lastTickSec = sec;
      }
    } else if (S.st === 'done') {
      rem = S.goal ? Math.max(0, S.dur - S.gt) : 0;   // goal: freeze the clock where it was
    }
    $('big').textContent = (rem / 1000).toFixed(1);
    $('barFill').style.width = (100 * rem / S.dur) + '%';
  }
  requestAnimationFrame(frame);
}

// Only touch the list when it changed, so a tap on a button in it isn't lost to a redraw.
const shown = {};
function setHtml(id, html) { if (shown[id] !== html) { shown[id] = html; $(id).innerHTML = html; } }

$('goalBtn').onclick = () => { audio(); cmd('goal'); };
$('standbyBtn').onclick = () => { if (S) { audio(); cmd(S.st === 'idle' ? 'arm' : 'pause'); } };

/* ---------------- device diagnostics ---------------- */
// What the box was doing during its slowest loop, in words.
// Battery boxes (18650 cell): charge in the header and on the Device card, a warning when low.
const BAT_LOW = 15;
let batWarned = false;
function renderBattery() {
  const has = S.bat >= 0 && S.batmv > 0;
  $('batPill').classList.toggle('hidden', !has);
  $('dvBatRow').classList.toggle('hidden', !has);
  if (!has) return;
  const low = S.bat < BAT_LOW;
  $('batTxt').textContent = S.bat + '%';
  $('batFill').style.width = Math.max(1, Math.round(S.bat / 100 * 15)) + 'px';
  $('batPill').classList.toggle('low', low);
  $('dvBat').textContent = S.bat + ' % · ' + (S.batmv / 1000).toFixed(2) + ' V';
  if (low && !batWarned) toast('Battery low (' + S.bat + '%). Charge the box after this training.');
  batWarned = low;
}

function gapCause(w) {
  if (!w) return 'cause unknown';
  if (w.startsWith('web:')) {
    const u = w.slice(4);
    if (u === '/') return 'sending the page';
    if (u === '/state') return 'answering a phone';
    if (u.endsWith('.png') || u === '/favicon.ico') return 'sending the logo or icons';
    if (u === '/manifest.json') return 'sending the app details';
    if (u === '/cmd' || u === '/settings' || u === '/name') return 'handling a button';
    return 'redirecting a phone to the timer';
  }
  return { save: 'saving runs to flash', link: 'talking to the other box', logic: 'timer logic',
           display: 'display and buzzer', battery: 'measuring the battery', dns: 'Wi-Fi name lookup', wifi: 'Wi-Fi system (not the timer)' }[w] || w;
}
function ago(s) {
  if (S.up - s < 60) return 'just now';
  const m = Math.floor((S.up - s) / 60);
  return m < 60 ? m + ' min ago' : Math.floor(m / 60) + ' h ' + (m % 60) + ' min ago';
}
$('diagReset').onclick = () => { cmd('diagreset'); toast('Measurements reset'); };

/* ---------------- messages with Undo ---------------- */
let toastTimer = null, toastUndo = null;
function toast(msg, undo) {
  $('toastMsg').textContent = msg;
  toastUndo = undo || null;
  $('toastBtn').classList.toggle('hidden', !undo);
  $('toast').classList.remove('hidden');
  clearTimeout(toastTimer);
  toastTimer = setTimeout(() => $('toast').classList.add('hidden'), 8000);
}
$('toastBtn').onclick = () => {
  const undo = toastUndo;
  $('toast').classList.add('hidden');
  clearTimeout(toastTimer);
  if (undo) undo();
};

// No "are you sure?": clear straight away, with Undo (the box keeps a copy for a minute).
$('clearBtn').onclick = () => {
  const n = S ? S.runs : 0;
  cmd('clear');
  toast(n + (n === 1 ? ' run' : ' runs') + ' cleared', () =>
    req('/cmd?c=restore', { method: 'POST' })
      .then(s => toast(s.runs ? 'Results are back' : 'Can\'t undo: a new run was already saved'))
      .catch(() => setOnline(false)));
};

$('results').addEventListener('click', e => {
  const b = e.target.closest('[data-inv]');
  if (!b) return;
  const id = b.dataset.inv;
  const r = S && S.res.find(x => String(x.id) === id);
  cmd('invalid&id=' + id);
  if (r) toast((r.n || 'No name') + ' · ' + fmt(r.t) + ' s ' + (r.x ? 'counts again' : 'marked invalid'),
               () => cmd('invalid&id=' + id));
});

/* ---------------- next runner ---------------- */
let nameTimer = null;
function sendName(n) {
  clearTimeout(nameTimer);
  nameTimer = null;
  req('/name?n=' + encodeURIComponent(n.trim()), { method: 'POST' }).catch(() => setOnline(false));
}
function renderRunner() {
  const inp = $('nameIn');
  if (document.activeElement !== inp && !nameTimer) inp.value = S.next;   // don't fight the typing
  // quick picks: everyone on the leaderboard, then other recent names
  const names = [];
  S.lb.forEach(p => names.push(p.n));
  S.res.forEach(r => { if (r.n && !names.some(n => same(n, r.n))) names.push(r.n); });
  const html = names.map(n => '<button data-name="' + esc(n) + '" class="' + (same(n, S.next) ? 'on' : '') + '">' + esc(n) + '</button>').join('');
  setHtml('chips', html);
  let note = S.next ? 'The next run counts for ' + S.next + '. The name stays for the runs after that.'
                    : 'No name: the time shows in the list, not on the leaderboard.';
  if (S.st === 'running' && S.run)
    note = 'Running now: ' + S.run + '. ' + (same(S.run, S.next)
      ? 'Type the next name now, or keep it for another run of ' + S.run + '.'
      : (S.next ? 'Next: ' + S.next + '.' : 'Next run: no name.'));
  $('nextNote').textContent = note;
}
$('nameIn').addEventListener('input', e => {
  clearTimeout(nameTimer);
  nameTimer = setTimeout(() => sendName(e.target.value), 500);
});
$('nameIn').addEventListener('keydown', e => { if (e.key === 'Enter') e.target.blur(); });
$('nameIn').addEventListener('change', e => sendName(e.target.value));
$('nameClear').onclick = () => { $('nameIn').value = ''; sendName(''); };
$('chips').addEventListener('click', e => {
  const b = e.target.closest('[data-name]');
  if (b) { $('nameIn').value = b.dataset.name; sendName(b.dataset.name); }
});

/* ---------------- buttons ---------------- */
document.addEventListener('click', e => {
  const b = e.target.closest('[data-cmd]');
  if (b && !b.disabled) { audio(); cmd(b.dataset.cmd); }
});
/* + / − : tap for one step, hold to keep going. The box gets the value once you let go,
   so holding doesn't send (and save) every step. */
let pendVal = null, pendTimer = null, holdTimer = null;
function bump(d) {
  if (!S || S.st === 'running') return;
  const g = gate(), max = g ? S.gmax : S.max;
  const cur = pendVal !== null ? pendVal : g ? S.set.gmin : S.set.dur;
  pendVal = Math.min(max, Math.max(1, cur + d));
  renderStatic();
  clearTimeout(pendTimer);
  pendTimer = setTimeout(() => {
    const key = g ? 'gmin' : 'dur', val = pendVal;
    req('/settings?' + key + '=' + val, { method: 'POST' })
      .catch(() => setOnline(false))
      .finally(() => { if (pendVal === val) pendVal = null; renderStatic(); });
  }, 500);
}
function stopHold() { clearTimeout(holdTimer); clearInterval(holdTimer); holdTimer = null; }
[['minus', -1], ['plus', 1]].forEach(([id, d]) => {
  const b = $(id);
  b.addEventListener('pointerdown', e => {
    e.preventDefault();
    stopHold();
    bump(d);
    holdTimer = setTimeout(() => { holdTimer = setInterval(() => bump(d), 90); }, 400);
  });
  ['pointerup', 'pointerleave', 'pointercancel'].forEach(ev => b.addEventListener(ev, stopHold));
  b.addEventListener('click', e => { if (e.detail === 0) bump(d); });   // keyboard
});
document.querySelectorAll('#modeSeg button').forEach(b => {
  b.onclick = () => {
    if (b.disabled || !S) return;
    if (b.dataset.mode === 'start' && two()) return;   // already in two-box mode (start or finish)
    setting('mode', b.dataset.mode);
  };
});
document.querySelectorAll('#roleSeg button').forEach(b => {
  b.onclick = () => { if (!b.disabled && S && S.mode !== b.dataset.role) setting('mode', b.dataset.role); };
});
$('optTicks').onchange = e => setting('ticks', e.target.checked ? 1 : 0);
$('optBuzz').onchange  = e => setting('buzz',  e.target.checked ? 1 : 0);
function showTheme() {
  document.querySelectorAll('#themeSeg button').forEach(b => b.classList.toggle('on', b.dataset.theme === theme));
}
document.querySelectorAll('#themeSeg button').forEach(b => b.onclick = () => {
  theme = b.dataset.theme;
  document.documentElement.dataset.theme = theme;
  try { localStorage.setItem('theme', theme); } catch (e) {}
  showTheme();
});
showTheme();
$('optPhone').onchange = e => {
  phoneSound = e.target.checked;
  try { localStorage.setItem('phoneSound', phoneSound ? '1' : '0'); } catch (err) {}
};
$('testPhone').onclick = () => { audio(); SOUND.timeout(); };

setOnline(false);
poll();
requestAnimationFrame(frame);
</script>
</body>
</html>
)rawliteral";
