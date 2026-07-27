#pragma once
#include <Arduino.h>

// Main configuration page. Served at GET "/".
// Placeholders (%TOKEN%) are replaced server-side in webportal.cpp before
// sending, using values already saved in NVS (blank on first boot).
//
// Sensor assignment UX:
//  - The two probes keep whatever order the DallasTemperature library
//    enumerates them in (sensors.getAddress(addr, 0) / (addr, 1)) -- that
//    order is treated as the default: slot 0 = KIRISH, slot 1 = CHIQISH.
//  - A single "Joylarini almashtirish" (swap) button flips which slot maps
//    to which role. No per-row radio buttons, nothing to forget to select --
//    the technician only needs to touch the button if the default guess is
//    physically backwards, and can visually confirm by touching a probe and
//    watching which live reading moves before deciding.
//
// Live sensor readout design notes (kept deliberately lightweight):
//  - No JSON on this page. /temps returns a compact plain-text line:
//      "<rom0>,<temp0>;<rom1>,<temp1>"
//    always in library enumeration order (slot 0 first, slot 1 second) --
//    the swap only affects which slot is *displayed* as KIRISH vs CHIQISH,
//    never the underlying poll data.
//  - Only the two rows' rom/temp spans are patched per tick; nothing is
//    re-created, so a mid-poll swap or an in-flight submit is never
//    disturbed.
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
  padding:10px 0;border-bottom:1px solid #2d3946}
.sensor-row:last-child{border-bottom:none}
.role-label{font-size:13px;font-weight:bold;color:#2f81f7;width:70px;flex-shrink:0}
.sensor-rom{font-family:monospace;font-size:12px;color:#9fb3c8;flex:1;text-align:left;padding:0 8px}
.sensor-temp{font-size:20px;font-weight:bold;min-width:80px;text-align:right}
#swapBtn{width:100%;padding:10px;margin-top:10px;background:#1a2530;
  border:1px solid #2f81f7;color:#2f81f7;border-radius:8px;font-size:14px}
#swapBtn:active{background:#2f81f7;color:#fff}
button[type=submit]{width:100%;padding:12px;margin-top:14px;background:#2f81f7;
  color:#fff;border:none;border-radius:8px;font-size:15px}
</style></head>
<body>
<h1>Termo 24 &mdash; Katyolniy sozlamalari</h1>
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

  <fieldset><legend>Sensorlarni aniqlash</legend>
    <div class="sensor-row">
      <span class="role-label">KIRISH</span>
      <span class="sensor-rom" id="rom-kirish">%ROM0%</span>
      <span class="sensor-temp" id="temp-kirish">%TEMP0%&deg;C</span>
    </div>
    <div class="sensor-row">
      <span class="role-label">CHIQISH</span>
      <span class="sensor-rom" id="rom-chiqish">%ROM1%</span>
      <span class="sensor-temp" id="temp-chiqish">%TEMP1%&deg;C</span>
    </div>
    <button type="button" id="swapBtn">&#8646; Joylarini almashtirish</button>
    <input type="hidden" name="rom_kirish" id="rom_kirish" value="%ROM0%">
    <input type="hidden" name="rom_chiqish" id="rom_chiqish" value="%ROM1%">
  </fieldset>

  <button type="submit">Saqlash va qayta yuklash</button>
</form>

<script>
// slots[] always holds the two probes in DallasTemperature enumeration
// order (slot 0, slot 1) -- this never changes. `swapped` decides which
// slot is currently displayed/submitted as KIRISH vs CHIQISH.
var slots = [
  { rom: document.getElementById('rom-kirish').textContent,
    temp: document.getElementById('temp-kirish').textContent },
  { rom: document.getElementById('rom-chiqish').textContent,
    temp: document.getElementById('temp-chiqish').textContent }
];
var swapped = false;

function render(){
  var kirishSlot = swapped ? 1 : 0;
  var chiqishSlot = swapped ? 0 : 1;
  document.getElementById('rom-kirish').textContent = slots[kirishSlot].rom;
  document.getElementById('temp-kirish').textContent = slots[kirishSlot].temp;
  document.getElementById('rom-chiqish').textContent = slots[chiqishSlot].rom;
  document.getElementById('temp-chiqish').textContent = slots[chiqishSlot].temp;
  document.getElementById('rom_kirish').value = slots[kirishSlot].rom;
  document.getElementById('rom_chiqish').value = slots[chiqishSlot].rom;
}

function poll(){
  fetch('/temps').then(function(r){return r.text();}).then(function(txt){
    var rows = txt.trim().split(';');
    for (var i=0;i<rows.length && i<2;i++){
      var parts = rows[i].split(',');
      if (parts.length < 2) continue;
      slots[i].rom = parts[0];
      slots[i].temp = parts[1] + '\u00B0C';
    }
    render();
  }).catch(function(){ /* AP-mode Wi-Fi hiccup -- next tick will retry */ });
}

document.getElementById('swapBtn').addEventListener('click', function(){
  swapped = !swapped;
  render();
});

setInterval(poll, 1000);
poll();
render();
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