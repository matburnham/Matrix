// The web page. It fetches /status every second and redraws itself.
#pragma once

const char PAGE[] PROGMEM = R"html(<!DOCTYPE html>
<html lang="en"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Matrix sign</title>
<style>
body { font-family: system-ui, sans-serif; background: radial-gradient(circle at top, #14385a, #07131f 70%) fixed; color: #fff; max-width: 30em; margin: auto; padding: 1em; }
header { text-align: center; margin-bottom: 1em; }
h1 { font: italic 600 2.4em Georgia, "Times New Roman", serif; margin: .2em 0 0; color: #f4d58d; text-shadow: 0 0 .5em #b8860b; }
header p { font: small-caps 1.05em Georgia, serif; letter-spacing: .2em; margin: .2em; color: #cfe3f5; }
#clock { font: 2em Georgia, serif; font-variant-numeric: tabular-nums; }
section { background: #ffffff14; border: 1px solid #f4d58d55; border-radius: .8em; padding: 1em; margin-bottom: 1em; }
h2 { font: small-caps 1.1em Georgia, serif; letter-spacing: .1em; color: #f4d58d; margin: 0 0 .6em; }
input, button, textarea { font: inherit; font-size: 1.05em; border-radius: .5em; padding: .7em; box-sizing: border-box; }
input { width: 100%; border: 0; margin-bottom: .6em; }
input[type=range] { margin: 0; padding: .5em 0; }
button { width: 100%; background: #1f5f45; color: #fff; border: 2px solid transparent; }
button.current { border-color: #f4d58d; background: #8b1e2d; }
button.next { border: 2px dashed #f4d58d; }
#power.off { background: #555; }
textarea { width: 100%; border: 0; margin-bottom: .6em; font: .8em monospace; white-space: pre; }
.picture { display: flex; gap: .5em; align-items: center; margin-bottom: .4em; }
.picture span { flex: 1; }
.picture button { width: auto; padding: .4em .8em; }
summary { cursor: pointer; margin-bottom: .6em; }
.grid { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: .5em; }
.message { display: flex; gap: .5em; margin-bottom: .4em; }
.message button:first-child { flex: 1; min-width: 0; text-align: left; background: #ffffff1f; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.message button.delete { width: auto; padding: .4em .8em; background: #ffffff1f; }
h3 { font: small-caps 1em Georgia, serif; letter-spacing: .1em; color: #9db6cc; border-top: 1px solid #ffffff2e; padding-top: .8em; margin: 1em 0 .6em; }
#tests button { background: #3d4a58; }
#tests button.current { background: #8b1e2d; }
small { color: #9db6cc; }
</style></head><body>
<header>
<h1>The Matrix Sign</h1>
<p>&#10052; Season's Greetings &#10052;</p>
<div id="clock">--:--:--</div>
<small id="date"></small>
</header>
<section>
<button id="power">...</button>
<p id="info"></p>
</section>
<section>
<h2>Patterns</h2>
<p id="now"></p>
<div class="grid" id="patterns"></div>
<p><button id="next">Next / resume rotation</button></p>
<h3>Test patterns</h3>
<div class="grid" id="tests"></div>
</section>
<section>
<h2>Message</h2>
<form id="form"><input type="text" id="msg" maxlength="399" placeholder="Type a message" required><button>Send</button></form>
</section>
<section>
<h2>Pictures</h2>
<div id="pictures"></div>
<details><summary>Add or replace a picture</summary>
<textarea id="source" rows="16" spellcheck="false">name Tree
move still
background snow
rotate yes
colour G 00a000
colour Y ffaa00 twinkle
colour R ff0000 blink
colour B 6e2d00
frame
....Y....
....G....
...GRG...
..GGGGG..
..GYGGG..
.GGGGRGG.
GGRGGGYGG
....B....
</textarea>
<button id="add">Save picture</button>
<p id="problem"></p>
<small>A picture with the same name is replaced. Each frame is 8 rows; . is clear.</small>
</details>
</section>
<section id="recent" hidden>
<h2>Send again</h2>
<div id="history"></div>
</section>
<section>
<h2>Brightness <span id="level"></span></h2>
<input type="range" id="bright" min="1" max="100">
</section>
<section>
<h2>Scrolling speed <span id="pace"></span></h2>
<input type="range" id="speed" min="10" max="100">
</section>
<section>
<button id="font">...</button>
</section>
<small id="versions"></small>
<script>
const $ = id => document.getElementById(id);
let state = {}, dragging = false, pacing = false, shownHistory = '', shownButtons = '';
// The eye judges brightness roughly logarithmically but the LEDs are linear,
// so the slider follows a curve. The sign's own range is 1-255.
const GAMMA = 2.2;
const toRaw = pos => Math.max(1, Math.round(255 * Math.pow(pos / 100, GAMMA)));
const toPos = raw => Math.max(1, Math.round(100 * Math.pow(raw / 255, 1 / GAMMA)));
const label = pos => pos + '% (' + toRaw(pos) + ')';
const post = (url, data) => fetch(url, {method: 'POST', body: new URLSearchParams(data)}).then(refresh);

function button(text, click) {
  const b = document.createElement('button');
  b.type = 'button'; b.textContent = text; b.onclick = click;
  return b;
}

function draw(s) {
  state = s;
  $('clock').textContent = s.time || '--:--:--';
  $('date').textContent = s.date || 'Waiting for the time';
  $('power').textContent = s.on ? 'Sign is ON - tap to switch off' : 'Sign is OFF - tap to switch on';
  $('power').className = s.on ? '' : 'off';
  $('info').textContent = (s.manual ? 'Manual until the next scheduled change. ' : '') +
    (s.sunset ? 'On at sunset, ' + s.sunset + '; off at 01:00. ' : '') + (s.greeting ? 'Greeting: ' + s.greeting : '');
  const grid = $('patterns'), tests = $('tests');
  const items = s.patterns.map((name, id) => ({id, name})).concat(s.pictures);
  const names = Object.fromEntries(items.map(p => [p.id, p.name]));
  const wanted = JSON.stringify([s.order, s.pictures.map(p => [p.id, p.name, p.rotate, p.held])]);
  if (wanted !== shownButtons || !grid.children.length) {
    shownButtons = wanted;
    const patternButton = id => {
      const b = button(names[id], () => post('/pattern', {id}));
      b.dataset.id = id;
      return b;
    };
    // In the order of the rotation, then pictures left out of it. Any other
    // built-in pattern is only for testing the sign.
    const others = s.pictures.map(p => p.id).filter(id => !s.order.includes(id));
    grid.replaceChildren(...s.order.concat(others).map(patternButton));
    tests.replaceChildren(...s.patterns.map((name, id) => id).filter(id => !s.order.includes(id)).map(patternButton));
    $('pictures').replaceChildren(...s.pictures.map(p => {
      const row = document.createElement('div'), text = document.createElement('span');
      row.className = 'picture';
      text.textContent = p.name + (p.rotate ? ', in the rotation' : '') + (p.held ? '' : ' (not on the sign yet)');
      row.append(text, button('Delete', () => confirm('Delete ' + p.name + '?') && post('/picture/delete', {id: p.id})));
      return row;
    }));
  }
  const t = s.teensy;
  // While something is held or a message shows, the rotation moves on unseen, so
  // what comes next would keep changing: leave it out
  const next = t && t.mode !== 'h' && t.mode !== 't' ? t.next : -1;
  [...grid.children, ...tests.children].forEach(b => {
    const i = +b.dataset.id;
    b.className = !t ? '' : i === t.current && t.mode !== 'o' ? 'current' : i === next ? 'next' : '';
  });
  const name = t && names[t.current];
  $('now').textContent = !t ? 'The sign is not reporting what it is showing.' :
    ({r: 'Now: ' + name, h: 'Holding: ' + name, t: 'Showing your message', c: 'Counting down', o: 'Switched off'})[t.mode] +
    (next < 0 ? '.' : '. Next: ' + names[next]);
  if (!dragging) { $('bright').value = toPos(s.brightness); $('level').textContent = label(toPos(s.brightness)); }
  if (!pacing) { $('speed').value = s.speed; $('pace').textContent = s.speed; }
  $('font').textContent = 'Font is ' + (s.font ? 'proportional' : 'original') + ' - tap to change';
  const history = JSON.stringify(s.history);
  if (history !== shownHistory) {
    shownHistory = history;
    $('history').replaceChildren(...s.history.map(m => {
      const row = document.createElement('div');
      const remove = button('\u2715', () => confirm('Delete "' + m + '"?') && post('/msg/delete', {msg: m}));
      row.className = 'message';
      remove.className = 'delete';
      remove.title = 'Delete';
      remove.setAttribute('aria-label', 'Delete ' + m);
      row.append(button(m, () => post('/msg', {msg: m})), remove);
      return row;
    }));
    $('recent').hidden = !s.history.length;
  }
  $('versions').textContent = 'Web module ' + s.version + ' \u00b7 Sign ' + (t ? t.version : 'unknown') + ' \u00b7 up ' + s.uptime +
    (s.resets ? ' \u00b7 sign recovered from ' + s.resets + (s.resets > 1 ? ' freezes' : ' freeze') : '');
}

function refresh() {
  return fetch('/status').then(r => r.json()).then(draw).catch(() => $('date').textContent = 'Cannot reach the sign');
}

$('add').onclick = () => {
  $('problem').textContent = 'Saving...';
  fetch('/picture', {method: 'POST', body: new URLSearchParams({source: $('source').value})})
    .then(r => r.ok ? 'Saved' : r.text())
    .catch(() => 'Cannot reach the sign')
    .then(text => { $('problem').textContent = text; refresh(); });
};
$('speed').oninput = e => { pacing = true; $('pace').textContent = e.target.value; };
$('speed').onchange = e => post('/speed', {speed: e.target.value}).then(() => pacing = false);
$('power').onclick = () => post('/power', {on: state.on ? 0 : 1});
$('next').onclick = () => post('/next', {});
$('font').onclick = () => post('/font', {font: state.font ? 0 : 1});
$('form').onsubmit = e => { e.preventDefault(); post('/msg', {msg: $('msg').value}); $('msg').value = ''; };

// Send brightness while sliding, one request at a time
let wanted = null, sending = false;
function sendBrightness() {
  if (sending || wanted === null) return;
  const value = wanted; wanted = null; sending = true;
  fetch('/bright', {method: 'POST', body: new URLSearchParams({brightness: value})})
    .catch(() => {}).then(() => { sending = false; if (wanted === null) dragging = false; sendBrightness(); });
}
$('bright').oninput = e => { dragging = true; wanted = toRaw(e.target.value); $('level').textContent = label(+e.target.value); sendBrightness(); };

(function poll() { refresh().then(() => setTimeout(poll, 1000)); })();
</script>
</body></html>
)html";
