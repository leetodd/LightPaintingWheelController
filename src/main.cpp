#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <Preferences.h>
#include <FastLED.h>

// -------------------- Hardware settings --------------------
#define LED_PIN 18
#define LED_TYPE WS2812B
#define COLOR_ORDER RGB  // Keep RGB: this is the order that worked on your LEDs.

// Maximum capacity compiled into the firmware.
// Set this to at least the largest number of physical LEDs you intend to connect.
// The web page lets you choose how many of these LEDs are active.
#define MAX_LEDS 300

#define MAX_BRIGHTNESS 100

CRGB leds[MAX_LEDS];

// -------------------- Wi-Fi access point --------------------
const char *AP_SSID = "LightPainting";
const char *AP_PASSWORD = "LightPaint60";

WebServer server(80);
Preferences preferences;

const uint8_t PRESET_COUNT = 3;

// -------------------- Controller state --------------------
String currentPattern = "rainbow";
String direction = "forward";

uint16_t activeLeds = 60;
uint8_t brightness = 50;
uint16_t speedMs = 100;
uint8_t sections = 8;

CRGB colour1 = CRGB::Red;
CRGB colour2 = CRGB::White;

bool running = true;
bool autoSequence = false;
uint16_t sequenceSeconds = 10;

uint32_t lastFrame = 0;
uint32_t frameCount = 0;
uint32_t lastPatternChange = 0;

const char *PATTERNS[] = {
  "rainbow", "spokes", "chase", "fade", "solid",
  "comet", "scanner", "twinkle", "bands", "pulse", "theatre"
};
const uint8_t PATTERN_COUNT = sizeof(PATTERNS) / sizeof(PATTERNS[0]);

// -------------------- Web page --------------------
const char PAGE[] PROGMEM = R"rawliteral(
<!doctype html>
<html>
<head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Light Painting Wheel</title>
<style>
:root { color-scheme: dark; }
body { font-family: system-ui, sans-serif; max-width: 720px; margin: 0 auto; padding: 16px; background:#10141b; color:#f3f5f7; }
h1 { font-size:1.5rem; margin-bottom:4px; }
.sub { color:#aeb8c6; margin-top:0; }
.card { background:#1b2330; border:1px solid #303b4c; border-radius:14px; padding:16px; margin:14px 0; }
label { display:block; margin:14px 0 6px; font-weight:600; }
select, input[type=number] { width:100%; box-sizing:border-box; padding:10px; border-radius:8px; border:1px solid #526176; background:#101722; color:white; font-size:1rem; }
input[type=range] { width:100%; }
.row { display:grid; grid-template-columns:1fr 1fr; gap:12px; }
.colors { display:grid; grid-template-columns:1fr 1fr; gap:12px; }
input[type=color] { width:100%; height:46px; border:0; background:transparent; }
button { border:0; border-radius:9px; padding:12px 14px; margin:4px 3px 4px 0; font-size:1rem; font-weight:650; cursor:pointer; background:#34445a; color:white; }
button.primary { background:#087f5b; }
button.stop { background:#b42332; }
button:active { transform:scale(.98); }
.small { font-size:.9rem; color:#b9c4d2; }
.status { padding:10px; border-radius:8px; background:#101722; line-height:1.5; }
.preset-buttons button { min-width:30%; }
.checkrow { display:flex; align-items:center; gap:10px; margin-top:12px; }
.checkrow label { display:inline; margin:0; }
</style>
</head>
<body>
<h1>Light Painting Wheel</h1>
<p class="sub">Connect to the LightPainting Wi-Fi network, then use these controls.</p>

<div class="card">
  <div class="status" id="status">Connecting to controller…</div>
  <div style="margin-top:12px">
    <button class="primary" id="startBtn">▶ Start</button>
    <button class="stop" id="stopBtn">■ Stop</button>
  </div>
</div>

<div class="card">
  <label for="pattern">Pattern</label>
  <select id="pattern">
    <option value="rainbow">Rainbow</option>
    <option value="spokes">Alternating spokes</option>
    <option value="chase">Colour chase</option>
    <option value="fade">Colour fade</option>
    <option value="solid">Solid colour</option>
    <option value="comet">Comet with fading tail</option>
    <option value="scanner">Scanner / bouncing light</option>
    <option value="twinkle">Random twinkle</option>
    <option value="bands">Colour bands</option>
    <option value="pulse">Colour pulse</option>
    <option value="theatre">Theatre chase</option>
  </select>

  <label for="direction">Direction</label>
  <select id="direction">
    <option value="forward">Forward</option>
    <option value="reverse">Reverse</option>
  </select>

  <label for="ledCount">Number of active LEDs: <span id="ledCountLabel">60</span></label>
  <input id="ledCount" type="range" min="1" max="300" value="60">
  <div class="small">Maximum is set by MAX_LEDS in the firmware. Only physically connected LEDs will light.</div>

  <label for="brightness">Brightness: <span id="brightnessLabel">50%</span></label>
  <input id="brightness" type="range" min="1" max="100" value="50">
  <div>
    <button class="brightnessBtn" data-brightness="25">25%</button>
    <button class="brightnessBtn" data-brightness="50">50%</button>
    <button class="brightnessBtn" data-brightness="75">75%</button>
    <button class="brightnessBtn" data-brightness="100">100%</button>
  </div>

  <label for="speed">Speed: <span id="speedLabel">Medium</span></label>
  <input id="speed" type="range" min="20" max="500" value="420">
  <div class="small">Left = slow, right = fast.</div>

  <label for="sections">Sections / bands: <span id="sectionsLabel">8</span></label>
  <input id="sections" type="range" min="2" max="30" value="8">

  <div class="colors">
    <div><label for="c1">Colour 1</label><input id="c1" type="color" value="#ff0000"></div>
    <div><label for="c2">Colour 2</label><input id="c2" type="color" value="#ffffff"></div>
  </div>
</div>

<div class="card">
  <h3>Automatic sequence</h3>
  <div class="checkrow"><input id="autoSequence" type="checkbox"><label for="autoSequence">Cycle through all patterns automatically</label></div>
  <label for="sequenceSeconds">Seconds per pattern</label>
  <input id="sequenceSeconds" type="number" min="2" max="300" value="10">
  <p class="small">When enabled, the controller moves to the next pattern after the selected duration.</p>
</div>

<div class="card">
  <h3>Browser presets</h3>
  <p class="small">Presets are saved inside the controller and are available from any connected device.</p>
  <div class="preset-buttons">
    <button data-preset="1">Save preset 1</button>
    <button data-preset="2">Save preset 2</button>
    <button data-preset="3">Save preset 3</button>
  </div>
  <div class="preset-buttons">
    <button data-load-preset="1">Load preset 1</button>
    <button data-load-preset="2">Load preset 2</button>
    <button data-load-preset="3">Load preset 3</button>
  </div>
  <button id="forgetSettings">Forget saved settings</button>
</div>

<script>
const $ = id => document.getElementById(id);
let sendTimer = null;
let isLoading = false;

function getSettings() {
  return {
    pattern: $('pattern').value,
    direction: $('direction').value,
    leds: $('ledCount').value,
    brightness: $('brightness').value,
    speed: $('speed').value,
    sections: $('sections').value,
    c1: $('c1').value,
    c2: $('c2').value,
    auto: $('autoSequence').checked ? '1' : '0',
    sequenceSeconds: $('sequenceSeconds').value
  };
}

function updateLabels() {
  $('ledCountLabel').textContent = $('ledCount').value;
  $('brightnessLabel').textContent = $('brightness').value + '%';
  $('sectionsLabel').textContent = $('sections').value;
  const sliderValue = Number($('speed').value);
  const delayMs = 520 - sliderValue;
  $('speedLabel').textContent = delayMs >= 350 ? 'Slow' : (delayMs >= 120 ? 'Medium' : 'Fast');
}

function saveLastSettings() {
  localStorage.setItem('lpwheel-settings', JSON.stringify(getSettings()));
}

async function updateController() {
  if (isLoading) return;
  updateLabels();
  const s = getSettings();
  saveLastSettings();
  const params = new URLSearchParams(s);
  try {
    await fetch('/config?' + params.toString(), {cache:'no-store'});
  } catch (e) {
    $('status').textContent = 'Could not contact controller.';
  }
}

function scheduleUpdate() {
  updateLabels();
  clearTimeout(sendTimer);
  sendTimer = setTimeout(updateController, 120);
}

function applySettings(s) {
  isLoading = true;
  if (s.pattern) $('pattern').value = s.pattern;
  if (s.direction) $('direction').value = s.direction;
  if (s.leds) $('ledCount').value = s.leds;
  if (s.brightness) $('brightness').value = s.brightness;
  if (s.speed) $('speed').value = s.speed;
  if (s.sections) $('sections').value = s.sections;
  if (s.c1) $('c1').value = s.c1;
  if (s.c2) $('c2').value = s.c2;
  if (s.auto !== undefined) $('autoSequence').checked = s.auto === '1' || s.auto === true;
  if (s.sequenceSeconds) $('sequenceSeconds').value = s.sequenceSeconds;
  isLoading = false;
  updateLabels();
}

async function getStatus() {
  try {
    const r = await fetch('/status', {cache:'no-store'});
    const s = await r.json();
    $('status').innerHTML = '<strong>' + (s.running ? 'RUNNING' : 'STOPPED') +
      '</strong><br>Pattern: ' + s.pattern + ' | Direction: ' + s.direction +
      '<br>Active LEDs: ' + s.leds + ' | Brightness: ' + s.brightness + '%' +
      (s.auto ? '<br>Automatic sequence: ON' : '');
  } catch (e) {
    $('status').textContent = 'Could not contact controller.';
  }
}

async function command(path) {
  try { await fetch(path, {cache:'no-store'}); } catch(e) {}
  getStatus();
}

document.querySelectorAll('input,select').forEach(el => {
  el.addEventListener('input', scheduleUpdate);
  el.addEventListener('change', scheduleUpdate);
});
document.querySelectorAll('.brightnessBtn').forEach(btn => {
  btn.addEventListener('click', () => {
    $('brightness').value = btn.dataset.brightness;
    scheduleUpdate();
  });
});
$('startBtn').addEventListener('click', () => command('/start'));
$('stopBtn').addEventListener('click', () => command('/stop'));

document.querySelectorAll('[data-preset]').forEach(btn => {
  btn.addEventListener('click', async () => {
    const slot = btn.dataset.preset;
    try {
      const r = await fetch('/preset?slot=' + slot + '&action=save', {cache:'no-store'});
      if (!r.ok) throw new Error('save failed');
      btn.textContent = 'Saved to preset ' + slot;
      setTimeout(() => btn.textContent = 'Save preset ' + slot, 1200);
    } catch (e) {
      alert('Could not save preset ' + slot + '.');
    }
  });
});
document.querySelectorAll('[data-load-preset]').forEach(btn => {
  btn.addEventListener('click', async () => {
    const slot = btn.dataset.loadPreset;
    try {
      const r = await fetch('/preset?slot=' + slot + '&action=load', {cache:'no-store'});
      if (r.status === 404) { alert('No settings saved in preset ' + slot + ' yet.'); return; }
      if (!r.ok) throw new Error('load failed');
      applySettings(await r.json());
      saveLastSettings();
      btn.textContent = 'Loaded preset ' + slot;
      setTimeout(() => btn.textContent = 'Load preset ' + slot, 1200);
      getStatus();
    } catch (e) {
      alert('Could not load preset ' + slot + '.');
    }
  });
});
$('forgetSettings').addEventListener('click', () => {
  localStorage.removeItem('lpwheel-settings');
  alert('The browser remembers no last settings. Controller presets are kept safely in the ESP32.');
});

const saved = localStorage.getItem('lpwheel-settings');
if (saved) {
  try { applySettings(JSON.parse(saved)); } catch(e) {}
}
updateLabels();
updateController();
getStatus();
setInterval(getStatus, 2000);
</script>
</body>
</html>
)rawliteral";

// -------------------- Utility functions --------------------
CRGB parseColour(String value) {
  value.trim();
  if (value.startsWith("#")) value.remove(0, 1);
  if (value.length() != 6) return CRGB::White;

  long number = strtol(value.c_str(), nullptr, 16);
  return CRGB(
    (number >> 16) & 0xFF,
    (number >> 8) & 0xFF,
    number & 0xFF
  );
}

uint16_t positionForDirection(uint16_t position) {
  if (activeLeds == 0) return 0;
  position %= activeLeds;
  if (direction == "reverse") {
    return (activeLeds - position) % activeLeds;
  }
  return position;
}

void clearAllLeds() {
  fill_solid(leds, MAX_LEDS, CRGB::Black);
  FastLED.show();
}

void setPattern(String pattern) {
  bool valid = false;
  for (uint8_t i = 0; i < PATTERN_COUNT; i++) {
    if (pattern == PATTERNS[i]) {
      valid = true;
      break;
    }
  }
  if (valid && pattern != currentPattern) {
    currentPattern = pattern;
    frameCount = 0;
    lastFrame = 0;
    lastPatternChange = millis();
    fill_solid(leds, activeLeds, CRGB::Black);
  }
}

String jsonEscape(String value) {
  value.replace("\"", "\\\"");
  return value;
}

bool validPresetSlot(uint8_t slot) {
  return slot >= 1 && slot <= PRESET_COUNT;
}

String presetPrefix(uint8_t slot) {
  return "p" + String(slot) + "_";
}

uint32_t colourToValue(CRGB colour) {
  return ((uint32_t)colour.r << 16) | ((uint32_t)colour.g << 8) | colour.b;
}

CRGB valueToColour(uint32_t value) {
  return CRGB((value >> 16) & 0xFF, (value >> 8) & 0xFF, value & 0xFF);
}

String colourToHex(CRGB colour) {
  char buffer[8];
  snprintf(buffer, sizeof(buffer), "#%02X%02X%02X", colour.r, colour.g, colour.b);
  return String(buffer);
}

String currentSettingsJson() {
  String json = "{";
  json += "\"pattern\":\"" + jsonEscape(currentPattern) + "\"";
  json += ",\"direction\":\"" + jsonEscape(direction) + "\"";
  json += ",\"leds\":" + String(activeLeds);
  json += ",\"brightness\":" + String(brightness);
  json += ",\"speed\":" + String(520 - speedMs);
  json += ",\"sections\":" + String(sections);
  json += ",\"c1\":\"" + colourToHex(colour1) + "\"";
  json += ",\"c2\":\"" + colourToHex(colour2) + "\"";
  json += ",\"auto\":" + String(autoSequence ? "true" : "false");
  json += ",\"sequenceSeconds\":" + String(sequenceSeconds);
  json += "}";
  return json;
}

void savePreset(uint8_t slot) {
  String prefix = presetPrefix(slot);
  preferences.putBool((prefix + "saved").c_str(), true);
  preferences.putString((prefix + "pattern").c_str(), currentPattern);
  preferences.putString((prefix + "direction").c_str(), direction);
  preferences.putUShort((prefix + "leds").c_str(), activeLeds);
  preferences.putUChar((prefix + "brightness").c_str(), brightness);
  preferences.putUShort((prefix + "speedMs").c_str(), speedMs);
  preferences.putUChar((prefix + "sections").c_str(), sections);
  preferences.putUInt((prefix + "colour1").c_str(), colourToValue(colour1));
  preferences.putUInt((prefix + "colour2").c_str(), colourToValue(colour2));
  preferences.putBool((prefix + "auto").c_str(), autoSequence);
  preferences.putUShort((prefix + "sequenceSeconds").c_str(), sequenceSeconds);
}

bool loadPreset(uint8_t slot) {
  String prefix = presetPrefix(slot);
  if (!preferences.getBool((prefix + "saved").c_str(), false)) return false;

  setPattern(preferences.getString((prefix + "pattern").c_str(), "rainbow"));
  String savedDirection = preferences.getString((prefix + "direction").c_str(), "forward");
  direction = (savedDirection == "reverse") ? "reverse" : "forward";
  activeLeds = constrain(preferences.getUShort((prefix + "leds").c_str(), 60), 1, MAX_LEDS);
  brightness = constrain(preferences.getUChar((prefix + "brightness").c_str(), 50), 1, MAX_BRIGHTNESS);
  speedMs = constrain(preferences.getUShort((prefix + "speedMs").c_str(), 100), 20, 500);
  sections = constrain(preferences.getUChar((prefix + "sections").c_str(), 8), 2, 30);
  colour1 = valueToColour(preferences.getUInt((prefix + "colour1").c_str(), colourToValue(CRGB::Red)));
  colour2 = valueToColour(preferences.getUInt((prefix + "colour2").c_str(), colourToValue(CRGB::White)));
  autoSequence = preferences.getBool((prefix + "auto").c_str(), false);
  sequenceSeconds = constrain(preferences.getUShort((prefix + "sequenceSeconds").c_str(), 10), 2, 300);

  FastLED.setBrightness(map(brightness, 1, 100, 1, 255));
  fill_solid(leds, MAX_LEDS, CRGB::Black);
  frameCount = 0;
  lastFrame = 0;
  lastPatternChange = millis();
  return true;
}

// -------------------- Web handlers --------------------
void handleRoot() {
  server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
  server.send_P(200, "text/html", PAGE);
}

void handleConfig() {
  if (server.hasArg("pattern")) setPattern(server.arg("pattern"));

  if (server.hasArg("direction")) {
    String requestedDirection = server.arg("direction");
    if (requestedDirection == "forward" || requestedDirection == "reverse") {
      direction = requestedDirection;
    }
  }

  if (server.hasArg("leds")) {
    uint16_t requestedLeds = server.arg("leds").toInt();
    activeLeds = constrain(requestedLeds, 1, MAX_LEDS);
    fill_solid(leds, MAX_LEDS, CRGB::Black);
    frameCount = 0;
    lastFrame = 0;
  }

  if (server.hasArg("brightness")) {
    brightness = constrain(server.arg("brightness").toInt(), 1, MAX_BRIGHTNESS);
    FastLED.setBrightness(map(brightness, 1, 100, 1, 255));
  }

  if (server.hasArg("speed")) {
    int receivedSpeed = server.arg("speed").toInt();
    speedMs = constrain(520 - receivedSpeed, 20, 500);
  }

  if (server.hasArg("sections")) {
    sections = constrain(server.arg("sections").toInt(), 2, 30);
  }

  if (server.hasArg("c1")) colour1 = parseColour(server.arg("c1"));
  if (server.hasArg("c2")) colour2 = parseColour(server.arg("c2"));

  if (server.hasArg("auto")) {
    autoSequence = (server.arg("auto") == "1");
    lastPatternChange = millis();
  }

  if (server.hasArg("sequenceSeconds")) {
    sequenceSeconds = constrain(server.arg("sequenceSeconds").toInt(), 2, 300);
  }

  server.send(200, "text/plain", "OK");
}

void handlePreset() {
  uint8_t slot = server.hasArg("slot") ? server.arg("slot").toInt() : 0;
  String action = server.hasArg("action") ? server.arg("action") : "";

  if (!validPresetSlot(slot)) {
    server.send(400, "text/plain", "Invalid preset slot");
    return;
  }

  if (action == "save") {
    savePreset(slot);
    server.send(200, "text/plain", "Preset saved");
  } else if (action == "load") {
    if (!loadPreset(slot)) {
      server.send(404, "text/plain", "Preset is empty");
      return;
    }
    server.send(200, "application/json", currentSettingsJson());
  } else {
    server.send(400, "text/plain", "Invalid preset action");
  }
}

void handleStart() {
  running = true;
  lastFrame = 0;
  lastPatternChange = millis();
  server.send(200, "text/plain", "Started");
}

void handleStop() {
  running = false;
  fill_solid(leds, MAX_LEDS, CRGB::Black);
  FastLED.show();
  server.send(200, "text/plain", "Stopped");
}

void handleStatus() {
  String json = "{";
  json += "\"running\":" + String(running ? "true" : "false");
  json += ",\"pattern\":\"" + jsonEscape(currentPattern) + "\"";
  json += ",\"direction\":\"" + jsonEscape(direction) + "\"";
  json += ",\"leds\":" + String(activeLeds);
  json += ",\"brightness\":" + String(brightness);
  json += ",\"auto\":" + String(autoSequence ? "true" : "false");
  json += "}";
  server.send(200, "application/json", json);
}

// -------------------- Pattern rendering --------------------
void renderPattern() {
  if (activeLeds == 0) return;

  if (currentPattern == "rainbow") {
    if (direction == "reverse") {
      fill_rainbow(leds, activeLeds, (uint8_t)(frameCount & 0xFF), -7);
    } else {
      fill_rainbow(leds, activeLeds, (uint8_t)(frameCount & 0xFF), 7);
    }
    frameCount++;
  }
  else if (currentPattern == "spokes") {
    uint16_t sectionSize = max((uint16_t)1, (uint16_t)(activeLeds / sections));
    for (uint16_t i = 0; i < activeLeds; i++) {
      uint16_t p = positionForDirection(i);
      uint16_t section = p / sectionSize;
      leds[i] = (section % 2 == 0) ? colour1 : colour2;
    }
  }
  else if (currentPattern == "chase") {
    uint16_t blockSize = max((uint16_t)1, (uint16_t)(activeLeds / sections));
    for (uint16_t i = 0; i < activeLeds; i++) {
      uint16_t p = positionForDirection((i + frameCount) % activeLeds);
      uint16_t block = p / blockSize;
      leds[i] = (block % 2 == 0) ? colour1 : colour2;
    }
    frameCount++;
  }
  else if (currentPattern == "fade" || currentPattern == "pulse") {
    uint8_t amount = sin8((uint8_t)(frameCount * 4));
    CRGB blended = blend(colour1, colour2, amount);
    if (currentPattern == "pulse") {
      uint8_t level = beatsin8(8, 20, 255);
      blended.nscale8_video(level);
    }
    fill_solid(leds, activeLeds, blended);
    frameCount++;
  }
  else if (currentPattern == "solid") {
    fill_solid(leds, activeLeds, colour1);
  }
  else if (currentPattern == "comet") {
    fadeToBlackBy(leds, activeLeds, 45);
    uint16_t head = positionForDirection(frameCount % activeLeds);
    leds[head] += colour1;
    // Add a short, bright tail behind the comet.
    for (uint8_t tail = 1; tail <= 4; tail++) {
      uint16_t p;
      if (direction == "reverse") p = (head + tail) % activeLeds;
      else p = (head + activeLeds - (tail % activeLeds)) % activeLeds;
      CRGB tailColour = colour1;
      tailColour.nscale8(220 - tail * 42);
      leds[p] += tailColour;
    }
    frameCount++;
  }
  else if (currentPattern == "scanner") {
    fill_solid(leds, activeLeds, CRGB::Black);
    if (activeLeds == 1) {
      leds[0] = colour1;
    } else {
      uint32_t cycle = (uint32_t)(activeLeds - 1) * 2;
      uint32_t phase = frameCount % cycle;
      if (direction == "reverse") phase = (cycle - phase) % cycle;
      uint16_t head = (phase < activeLeds) ? phase : cycle - phase;
      leds[head] = colour1;
      for (uint8_t tail = 1; tail <= 5; tail++) {
        int idx = (int)head - tail;
        if (idx >= 0 && idx < activeLeds) {
          CRGB c = colour1;
          c.nscale8(220 - tail * 35);
          leds[idx] = c;
        }
      }
    }
    frameCount++;
  }
  else if (currentPattern == "twinkle") {
    fadeToBlackBy(leds, activeLeds, 35);
    uint16_t p1 = random16(activeLeds);
    uint16_t p2 = random16(activeLeds);
    leds[positionForDirection(p1)] += colour1;
    leds[positionForDirection(p2)] += colour2;
    frameCount++;
  }
  else if (currentPattern == "bands") {
    uint16_t bandSize = max((uint16_t)1, (uint16_t)(activeLeds / sections));
    for (uint16_t i = 0; i < activeLeds; i++) {
      uint16_t p = positionForDirection(i);
      leds[i] = ((p / bandSize) % 2 == 0) ? colour1 : colour2;
    }
  }
  else if (currentPattern == "theatre") {
    fill_solid(leds, activeLeds, CRGB::Black);
    uint8_t phase = frameCount % 3;
    for (uint16_t i = 0; i < activeLeds; i++) {
      uint16_t p = positionForDirection(i);
      if ((p + phase) % 3 == 0) leds[i] = ((p / 3) % 2 == 0) ? colour1 : colour2;
    }
    frameCount++;
  }
  else {
    fill_solid(leds, activeLeds, colour1);
  }

  FastLED.show();
}

void advanceAutomaticSequence() {
  uint8_t currentIndex = 0;
  for (uint8_t i = 0; i < PATTERN_COUNT; i++) {
    if (currentPattern == PATTERNS[i]) {
      currentIndex = i;
      break;
    }
  }
  currentIndex = (currentIndex + 1) % PATTERN_COUNT;
  setPattern(PATTERNS[currentIndex]);
  lastPatternChange = millis();
}

// -------------------- Setup and main loop --------------------
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println();
  Serial.println("Light Painting Wheel starting");

  FastLED.addLeds<LED_TYPE, LED_PIN, COLOR_ORDER>(leds, MAX_LEDS);
  FastLED.setBrightness(map(brightness, 1, 100, 1, 255));
  FastLED.clear(true);
  random16_add_entropy(analogRead(34));
  preferences.begin("lpwheel", false);

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASSWORD);

  Serial.print("Wi-Fi network: ");
  Serial.println(AP_SSID);
  Serial.print("Controller page: http://");
  Serial.println(WiFi.softAPIP());
  Serial.print("LED capacity compiled in: ");
  Serial.println(MAX_LEDS);
  Serial.print("Active LEDs at startup: ");
  Serial.println(activeLeds);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/config", HTTP_GET, handleConfig);
  server.on("/preset", HTTP_GET, handlePreset);
  server.on("/start", HTTP_GET, handleStart);
  server.on("/stop", HTTP_GET, handleStop);
  server.on("/status", HTTP_GET, handleStatus);
  server.begin();

  lastPatternChange = millis();
}

void loop() {
  server.handleClient();

  if (autoSequence && running &&
      millis() - lastPatternChange >= (uint32_t)sequenceSeconds * 1000UL) {
    advanceAutomaticSequence();
  }

  if (!running) return;

  uint32_t now = millis();
  if (now - lastFrame >= speedMs) {
    lastFrame = now;
    renderPattern();
  }
}
