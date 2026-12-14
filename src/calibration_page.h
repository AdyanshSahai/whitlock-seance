#pragma once
#include <Arduino.h>

// the whole calibration page: live distance, the two thresholds, and buttons to capture or save them.
static const char CALIBRATION_PAGE[] PROGMEM = R"page(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>whitlock calibration</title>
<style>
  body { background:#111; color:#eee; font-family:sans-serif; max-width:360px; margin:auto; padding:16px; }
  #live { font-size:3.5rem; text-align:center; margin:8px 0 0; }
  #state { text-align:center; color:#e0a040; margin:0 0 20px; }
  label { display:block; margin:16px 0 4px; }
  input[type=range] { padding:0; accent-color:#e0a040; }
  input, button { box-sizing:border-box; width:100%; padding:12px; font-size:1rem; border-radius:8px; border:1px solid #444; }
  input { background:#222; color:#eee; }
  button { margin-top:6px; background:#333; color:#eee; }
  #save { margin-top:24px; background:#e0a040; color:#111; }
  #message { min-height:1.4em; text-align:center; }
</style>
</head>
<body>
<p id="live">--</p>
<p id="state"></p>
<label for="volume">volume: <span id="volumeValue"></span>%</label>
<input id="volume" type="range" min="0" max="100" oninput="showVolume()" onchange="sendVolume()">
<label for="enter">someone is near when closer than (cm)</label>
<input id="enter" type="number">
<button onclick="capture('enter')">use the live distance</button>
<label for="exit">they have gone when further than (cm)</label>
<input id="exit" type="number">
<button onclick="capture('exit')">use the live distance</button>
<button id="save" onclick="send('/save')">save</button>
<button onclick="send('/reset')">restore defaults</button>
<p id="message"></p>
<script>
const byId = id => document.getElementById(id);
let live = null, filled = false;

async function poll() {
  try {
    const s = await (await fetch('/status')).json();
    live = s.cm;
    byId('live').textContent = live === null ? 'no echo' : live + ' cm';
    byId('state').textContent = s.near ? 'someone is near' : 'nobody near';
    if (!filled) {
      byId('enter').value = s.enter;
      byId('exit').value = s.exit;
      byId('volume').value = s.volume;
      showVolume();
      filled = true;
    }
  } catch (e) { byId('state').textContent = 'connection lost'; }
  setTimeout(poll, 500);
}

function showVolume() {
  byId('volumeValue').textContent = byId('volume').value;
}

async function sendVolume() {
  const body = new URLSearchParams({ volume: byId('volume').value });
  const reply = await fetch('/volume', { method: 'POST', body });
  byId('message').textContent = await reply.text();
}

function capture(id) {
  if (live !== null) byId(id).value = live;
}

async function send(path) {
  const body = new URLSearchParams({ enter: byId('enter').value, exit: byId('exit').value });
  const reply = await fetch(path, { method: 'POST', body });
  byId('message').textContent = await reply.text();
  filled = false;
}

poll();
</script>
</body>
</html>)page";
