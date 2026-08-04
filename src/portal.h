#pragma once
#include <Arduino.h>

// Main configuration page. Served at GET "/".
// Placeholders (%TOKEN%) are replaced server-side in webportal.cpp before
// sending, using values already saved in NVS (blank on first boot).
//
// The MAX6675 channels are fixed in hardware, so the setup page is now a
// live diagnostics view rather than a sensor-assignment screen.
const char CONFIG_PAGE_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Termo 24 Sozlash</title>
<style>
body{font-family:sans-serif;background:#0f1720;color:#e6edf3;margin:0;padding:16px}
h1{font-size:18px;margin:0 0 12px}
fieldset{border:1px solid #2d3946;border-radius:8px;margin-bottom:14px;padding:10px 12px}
legend{padding:0 6px;color:#9fb3c8;font-size:13px}
label{display:block;font-size:13px;color:#9fb3c8;margin-top:8px}
input[type=text],input[type=password],select{
  width:100%;box-sizing:border-box;padding:8px;margin-top:4px;
  background:#1a2530;border:1px solid #2d3946;border-radius:6px;color:#e6edf3;font-size:14px}
.sensor-row{display:flex;align-items:center;justify-content:space-between;
  padding:10px 0;border-bottom:1px solid #2d3946;gap:10px}
.sensor-row:last-child{border-bottom:none}
.role-label{font-size:13px;font-weight:bold;color:#2f81f7;min-width:68px;flex-shrink:0}
.sensor-pin{font-family:monospace;font-size:12px;color:#9fb3c8;flex:1}
.sensor-temp{font-size:18px;font-weight:bold;min-width:90px;text-align:right}
button[type=submit]{width:100%;padding:12px;margin-top:14px;background:#2f81f7;
  color:#fff;border:none;border-radius:8px;font-size:15px}
p.note{color:#9fb3c8;font-size:13px;line-height:1.4;margin:0}
</style></head>
<body>
<h1>Termo 24 &mdash; Qurilma sozlamalari</h1>
<form id="cfg" action="/save" method="POST">

  <fieldset><legend>Wi-Fi</legend>
    <label>SSID</label>
    <input type="text" name="ssid" value="%SSID%" required>
    <label>Parol</label>
    <input type="password" name="pass" value="%PASS%">
  </fieldset>

  <fieldset><legend>Server</legend>
    <label>API manzil (https://...)</label>
    <input type="text" name="api_url" value="%API_URL%" required>
    <label>Qurilma UUID</label>
    <input type="text" name="device_uuid" value="%DEVICE_UUID%" required>
    <label>Vaqt mintaqasi</label>
    <select name="tz">%TZ_OPTIONS%</select>
  </fieldset>

  <fieldset><legend>MAX6675 sensorlar</legend>
    <p class="note">SO GPIO18 ga, SCK GPIO17 ga ulangan. Quyidagi kanallar fixed CS pinlar orqali o'qiladi.</p>
    <div id="sensorRows">%SENSOR_ROWS%</div>
  </fieldset>

  <button type="submit">Saqlash va qayta yuklash</button>
</form>

<script>
function ensureRows(){
  var rows = document.getElementById('sensorRows');
  if (!rows || rows.children.length) return;
  var csPins = [1,2,3,4,5,6,7,15,16,10,11,14];
  var html = '';
  for (var i = 0; i < csPins.length; i++) {
    var channel = i + 1;
    html += '<div class="sensor-row">';
    html += '<span class="role-label">CH' + String(channel).padStart(2, '0') + '</span>';
    html += '<span class="sensor-pin">CS GPIO ' + csPins[i] + '</span>';
    html += '<span class="sensor-temp" id="temp-' + channel + '">--.--&deg;C</span>';
    html += '</div>';
  }
  rows.innerHTML = html;
}

function poll(){
  fetch('/temps').then(function(r){return r.text();}).then(function(txt){
    var rows = txt.trim().split(';');
    for (var i=0;i<rows.length;i++){
      var parts = rows[i].split(',');
      if (parts.length < 2) continue;
      var channel = parseInt(parts[0], 10);
      var tempEl = document.getElementById('temp-' + channel);
      if (tempEl) tempEl.textContent = parts[1] + '\u00B0C';
    }
  }).catch(function(){ /* AP-mode Wi-Fi hiccup -- next tick will retry */ });
}

setInterval(poll, 1000);
ensureRows();
poll();
</script>
</body></html>
)HTML";

// Shown after a successful /save, right before the device reboots.
const char SAVE_OK_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Saqlandi</title>
<style>body{font-family:sans-serif;background:#0f1720;color:#e6edf3;
padding:40px 16px;text-align:center}</style></head>
<body><h2>Sozlamalar saqlandi.</h2><p>Qurilma qayta yuklanmoqda...</p></body></html>
)HTML";

// Sent for OS captive-portal probe URLs so the phone/laptop pops the
// "sign in to network" prompt pointing at "/".
const char CAPTIVE_REDIRECT_BODY[] PROGMEM =
    "<!DOCTYPE html><html><head>"
    "<meta http-equiv=\"refresh\" content=\"0; url=http://192.168.4.1/\">"
    "</head><body>Redirecting...</body></html>";