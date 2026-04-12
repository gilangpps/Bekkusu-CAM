// Bekkusu-cam v3 - Mode switcher (JPN / VTG) + timestamped filenames
// AP: SSID and PASS defined below (change before flashing)
// Physical capture button: GPIO13
// LED flash: GPIO4
// Board: AI Thinker ESP32-CAM

#include "esp_camera.h"
#include <WiFi.h>
#include "esp_timer.h"
#include "img_converters.h"
#include "Arduino.h"
#include "FS.h"
#include "SD_MMC.h"
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_http_server.h"
#include <vector>

#define AP_SSID "bekkusu-cam"
#define AP_PASS "04012025"

// AI-Thinker default pins
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM       5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

#define LED_FLASH 4
#define CAPTURE_BTN_PIN 13

static httpd_handle_t camera_httpd = NULL;
static std::vector<uint8_t> last_jpeg;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
bool camera_ok = false;
volatile unsigned long capture_count = 0;

// ---------- Camera init ----------
bool initCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  config.frame_size = FRAMESIZE_UXGA;
  config.jpeg_quality = 8;
  config.fb_count = 1;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }
  Serial.println("Camera init OK");
  return true;
}

// ---------- Capture helpers ----------
bool captureOnceToMemory(std::vector<uint8_t> &out) {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) return false;
  if (fb->format == PIXFORMAT_JPEG) {
    out.resize(fb->len);
    memcpy(out.data(), fb->buf, fb->len);
    esp_camera_fb_return(fb);
    return true;
  } else {
    size_t out_len = 0;
    uint8_t * out_buf = NULL;
    bool ok = frame2jpg(fb, 80, &out_buf, &out_len);
    esp_camera_fb_return(fb);
    if (!ok) return false;
    out.resize(out_len);
    memcpy(out.data(), out_buf, out_len);
    free(out_buf);
    return true;
  }
}

bool captureToMemoryRetries(std::vector<uint8_t> &out, int tries = 8, int delay_ms = 120) {
  for (int i = 0; i < tries; ++i) {
    if (captureOnceToMemory(out)) {
      return true;
    }
    vTaskDelay(delay_ms / portTICK_PERIOD_MS);
  }
  return false;
}

void flushCameraFrames(int n = 2, int pause_ms = 30) {
  for (int i = 0; i < n; ++i) {
    camera_fb_t * fb = esp_camera_fb_get();
    if (fb) esp_camera_fb_return(fb);
    vTaskDelay(pause_ms / portTICK_PERIOD_MS);
  }
}

// ---------- HTTP Handlers ----------
esp_err_t index_handler(httpd_req_t *req) {
  const char* html = R"rawliteral(
<!doctype html>
<html>
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Bekkusu-cam</title>
<link href="https://fonts.googleapis.com/css2?family=Press+Start+2P&display=swap" rel="stylesheet">
<style>
:root{--milk:#fffaf0;--accent:#BC002D;--card:#fff8ee}
html,body{height:100%;margin:0;background:var(--milk);font-family:'Press Start 2P',monospace;color:var(--accent)}
*{box-sizing:border-box}
.container{max-width:980px;margin:28px auto;padding:22px;border-radius:10px;box-shadow:0 6px 20px rgba(0,0,0,0.06);background:var(--card)}
header{display:flex;justify-content:center;align-items:center;gap:18px;padding:12px 12px 6px 12px;flex-wrap:wrap}
header h1{font-size:28px;margin:0;color:var(--accent);text-align:center}
.mode-toggle{display:flex;gap:0;border-radius:10px;overflow:hidden;border:2px solid var(--accent);cursor:pointer;user-select:none}
.mode-btn{padding:10px 16px;font-family:'Press Start 2P',monospace;font-size:14px;border:none;cursor:pointer;transition:background .2s,color .2s}
.mode-btn.active{background:var(--accent);color:var(--milk)}
.mode-btn:not(.active){background:var(--milk);color:var(--accent)}
.previews{display:flex;gap:18px;justify-content:center;align-items:flex-start;padding:16px;flex-wrap:wrap}
.pane{flex:1 1 420px;max-width:460px;background:transparent;padding:10px;border-radius:10px;text-align:center;border:2px solid rgba(188,0,45,0.08)}
.pane h2{font-size:20px;color:var(--accent);margin:6px 0}
img.previewimg{width:100%;height:auto;border-radius:8px;border:4px solid rgba(188,0,45,0.06);display:block;margin:8px auto;background:var(--milk)}
.placeholder{width:100%;height:280px;display:flex;align-items:center;justify-content:center;border-radius:6px;background:linear-gradient(180deg,var(--milk),#fff7ee);color:var(--accent);font-size:18px}
.controls{display:flex;gap:14px;justify-content:center;padding:18px;flex-wrap:wrap}
button{border:none;padding:16px 20px;border-radius:14px;cursor:pointer;font-family:'Press Start 2P',monospace;font-size:18px;letter-spacing:0.5px}
.cheese{background:var(--accent);color:var(--milk);box-shadow:0 8px 16px rgba(0,0,0,0.08)}
.save{background:transparent;color:var(--accent);border:2px solid rgba(0,0,0,0.10)}
.retry{background:transparent;color:var(--accent);border:2px solid rgba(0,0,0,0.06)}
footer{padding:14px;text-align:center;font-size:16px;color:var(--accent);opacity:0.95;margin-top:8px}
@media (max-width:880px){ .previews{flex-direction:column;align-items:center} .pane{max-width:94%} }
</style>
</head>
<body>
<div class="container">
  <header>
    <h1>Bekkusu-cam</h1>
    <div class="mode-toggle" id="modeToggle">
      <button class="mode-btn active" data-mode="JPN">JPN</button>
      <button class="mode-btn" data-mode="VTG">VTG</button>
    </div>
  </header>

  <div class="previews">
    <div class="pane">
      <h2>main pov</h2>
      <div id="rawBox" class="placeholder">No preview — press cheese!</div>
      <img id="rawImg" class="previewimg" src="" alt="raw capture" style="display:none">
    </div>

    <div class="pane">
      <h2 id="artsyLabel">artsy &gt;&lt;</h2>
      <div id="resBox" class="placeholder">No result yet</div>
      <img id="result" class="previewimg" src="" alt="processed result" style="display:none">
    </div>
  </div>

  <div class="controls">
    <button class="cheese" id="btnCheese">cheese!</button>
    <button class="save" id="btnSave">yeay^^</button>
    <button class="retry" id="btnRetry">retry</button>
  </div>

  <footer>mini-cam that sculpt 7.386% of the world (?)</footer>
</div>

<canvas id="procCanvas" style="display:none"></canvas>
<a id="dlLink" style="display:none"></a>

<script>
// ---- mode config ----
const modes = {
  JPN: {
    type: 'duotone',
    dark:  [188, 0, 45],
    light: [255, 250, 240],
    levels: 4,
    accent: '#BC002D',
    label: 'artsy ><'
  },
  VTG: {
    type: 'vintage',
    saturation: 0.65,
    contrast:   1.10,
    brightness: 5,
    liftBlacks: 18,
    warmR: 8,
    warmG: -2,
    warmB: -10,
    accent: '#8B6F47',
    label: 'vintage ~'
  }
};
let currentMode = 'JPN';

function applyModeTheme(m) {
  const cfg = modes[m];
  document.documentElement.style.setProperty('--accent', cfg.accent);
  document.getElementById('artsyLabel').innerHTML = m === 'JPN' ? 'artsy &gt;&lt;' : 'vintage ~';
  document.querySelectorAll('.mode-btn').forEach(b => {
    b.classList.toggle('active', b.dataset.mode === m);
  });
}

document.getElementById('modeToggle').addEventListener('click', e => {
  const btn = e.target.closest('.mode-btn');
  if (!btn || btn.dataset.mode === currentMode) return;
  currentMode = btn.dataset.mode;
  applyModeTheme(currentMode);
  const resultImg = document.getElementById('result');
  if (document.getElementById('rawImg').style.display === 'block') {
    processLastJpeg();
  }
});

// ---- timestamp helper ----
function tsFilename(prefix, ext) {
  const d = new Date();
  const pad = (n,w) => String(n).padStart(w,'0');
  const ts = d.getFullYear()
    + pad(d.getMonth()+1,2) + pad(d.getDate(),2)
    + '_' + pad(d.getHours(),2) + pad(d.getMinutes(),2) + pad(d.getSeconds(),2);
  return prefix + '_' + ts + '.' + ext;
}

// ---- preview helpers ----
async function tryUpdateRawPreview(){
  try {
    const resp = await fetch('/last.jpg?ts=' + Date.now(), {cache:'no-store'});
    if (!resp.ok) {
      document.getElementById('rawImg').style.display = 'none';
      document.getElementById('rawBox').style.display = 'flex';
      document.getElementById('rawBox').innerText = 'No preview \u2014 press cheese!';
      return;
    }
    const blob = await resp.blob();
    const url = URL.createObjectURL(blob);
    const rawImg = document.getElementById('rawImg');
    rawImg.src = url;
    rawImg.style.display = 'block';
    document.getElementById('rawBox').style.display = 'none';
  } catch(e) {
    console.log('raw preview update failed', e);
  }
}

function sleep(ms){ return new Promise(r=>setTimeout(r,ms)); }

// ---- capture ----
async function takePic(){
  const btn = document.getElementById('btnCheese');
  btn.disabled = true;
  try {
    const r = await fetch('/capture');
    const j = await r.json();
    if (j.ok) {
      await sleep(150);
      await tryUpdateRawPreview();
      await processLastJpeg();
    } else {
      alert('capture failed: ' + (j.err || 'unknown'));
    }
  } catch(e) {
    alert('error: ' + e);
  } finally {
    btn.disabled = false;
  }
}

function downloadPic(){
  const dl = document.getElementById('dlLink');
  if (dl.href) dl.click();
  else window.location.href = '/download';
}

async function retryPic(){
  document.getElementById('result').style.display = 'none';
  document.getElementById('resBox').style.display = 'flex';
  document.getElementById('resBox').innerText = 'No result yet';
  document.getElementById('rawImg').style.display = 'none';
  document.getElementById('rawBox').style.display = 'flex';
  document.getElementById('rawBox').innerText = 'No preview \u2014 press cheese!';
  const dl = document.getElementById('dlLink'); dl.removeAttribute('href'); dl.removeAttribute('download');
  fetch('/retry').catch(()=>{});
}

// ---- image processing (mode-aware) ----
function clamp(v){ return v < 0 ? 0 : v > 255 ? 255 : Math.round(v); }

function applyDuotone(d, cfg) {
  const dark = cfg.dark, light = cfg.light, levels = cfg.levels;
  for (let i = 0; i < d.length; i += 4) {
    const r = d[i], g = d[i+1], b = d[i+2];
    const lum = (0.299*r + 0.587*g + 0.114*b) / 255;
    const p = Math.floor(lum * (levels - 1)) / (levels - 1);
    d[i]   = Math.round(dark[0] * (1-p) + light[0] * p);
    d[i+1] = Math.round(dark[1] * (1-p) + light[1] * p);
    d[i+2] = Math.round(dark[2] * (1-p) + light[2] * p);
  }
}

function applyVintage(d, cfg) {
  const sat = cfg.saturation;
  const con = cfg.contrast;
  const bri = cfg.brightness;
  const lift = cfg.liftBlacks;
  const wR = cfg.warmR, wG = cfg.warmG, wB = cfg.warmB;
  for (let i = 0; i < d.length; i += 4) {
    let r = d[i], g = d[i+1], b = d[i+2];
    const gray = 0.299*r + 0.587*g + 0.114*b;
    r = gray + (r - gray) * sat;
    g = gray + (g - gray) * sat;
    b = gray + (b - gray) * sat;
    r = (r - 128) * con + 128 + bri;
    g = (g - 128) * con + 128 + bri;
    b = (b - 128) * con + 128 + bri;
    r += lift; g += lift; b += lift;
    r += wR; g += wG; b += wB;
    d[i] = clamp(r); d[i+1] = clamp(g); d[i+2] = clamp(b);
  }
}

async function processLastJpeg(){
  try {
    const resp = await fetch('/last.jpg?ts=' + Date.now(), {cache:'no-store'});
    if (!resp.ok) { alert('No captured image to process'); return; }
    const blob = await resp.blob();
    const imgBitmap = await createImageBitmap(blob);
    const canvas = document.getElementById('procCanvas');
    canvas.width = imgBitmap.width; canvas.height = imgBitmap.height;
    const ctx = canvas.getContext('2d');
    ctx.drawImage(imgBitmap, 0, 0);
    const imageData = ctx.getImageData(0, 0, canvas.width, canvas.height);
    const d = imageData.data;
    const cfg = modes[currentMode];

    if (cfg.type === 'duotone') applyDuotone(d, cfg);
    else if (cfg.type === 'vintage') applyVintage(d, cfg);

    ctx.putImageData(imageData, 0, 0);
    const dataURL = canvas.toDataURL('image/jpeg', 0.92);
    const resultImg = document.getElementById('result');
    resultImg.src = dataURL;
    resultImg.style.display = 'block';
    document.getElementById('resBox').style.display = 'none';
    const dl = document.getElementById('dlLink');
    dl.href = dataURL;
    dl.download = tsFilename('bekkusu_' + currentMode.toLowerCase(), 'jpg');
  } catch(err) {
    alert('processing failed: ' + err);
  }
}

// ---- events ----
document.getElementById('btnCheese').addEventListener('click', takePic);
document.getElementById('btnSave').addEventListener('click', downloadPic);
document.getElementById('btnRetry').addEventListener('click', retryPic);

// ---- poll /status for physical button captures ----
let knownCount = -1;
let polling = true;
async function pollStatus(){
  while(polling){
    try {
      const r = await fetch('/status?ts='+Date.now(),{cache:'no-store'});
      if(r.ok){
        const j = await r.json();
        if(knownCount < 0){ knownCount = j.count; }
        else if(j.count !== knownCount){
          knownCount = j.count;
          await sleep(150);
          await tryUpdateRawPreview();
          await processLastJpeg();
        }
      }
    } catch(e){ console.log('poll err',e); }
    await sleep(600);
  }
}

window.addEventListener('load', ()=>{
  applyModeTheme(currentMode);
  tryUpdateRawPreview();
  pollStatus();
});
</script>
</body>
</html>
  )rawliteral";

  httpd_resp_set_type(req, "text/html");
  httpd_resp_send(req, html, strlen(html));
  return ESP_OK;
}

// serve last.jpg (raw capture)
esp_err_t last_jpg_handler(httpd_req_t *req) {
  portENTER_CRITICAL(&mux);
  bool has = !last_jpeg.empty();
  portEXIT_CRITICAL(&mux);
  if (!has) return httpd_resp_send_404(req);
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store, must-revalidate");
  httpd_resp_send(req, (const char*)last_jpeg.data(), last_jpeg.size());
  return ESP_OK;
}

// download raw capture (fallback)
esp_err_t download_handler(httpd_req_t *req) {
  portENTER_CRITICAL(&mux);
  bool has = !last_jpeg.empty();
  portEXIT_CRITICAL(&mux);
  if (!has) return httpd_resp_send_404(req);
  httpd_resp_set_type(req, "image/jpeg");
  httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=bekkusu_capture.jpg");
  httpd_resp_send(req, (const char*)last_jpeg.data(), last_jpeg.size());
  return ESP_OK;
}

// clear last image
esp_err_t retry_handler(httpd_req_t *req) {
  portENTER_CRITICAL(&mux);
  last_jpeg.clear();
  portEXIT_CRITICAL(&mux);
  const char* msg = "{\"ok\":true}";
  httpd_resp_set_type(req, "application/json");
  httpd_resp_send(req, msg, strlen(msg));
  return ESP_OK;
}

// status handler — browser polls this to detect physical button captures
esp_err_t status_handler(httpd_req_t *req) {
  char buf[48];
  snprintf(buf, sizeof(buf), "{\"count\":%lu}", capture_count);
  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Cache-Control", "no-cache, no-store");
  httpd_resp_send(req, buf, strlen(buf));
  return ESP_OK;
}

// capture handler with frame flush + retries + flash
esp_err_t capture_handler(httpd_req_t *req) {
  if (!camera_ok) {
    const char* err = "{\"ok\":false, \"err\":\"camera_not_ready\"}";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, err, strlen(err));
    return ESP_FAIL;
  }

  flushCameraFrames(2, 30);

  digitalWrite(LED_FLASH, HIGH);
  delay(80);
  digitalWrite(LED_FLASH, LOW);
  digitalWrite(LED_FLASH, HIGH);

  std::vector<uint8_t> buf;
  bool ok = captureToMemoryRetries(buf, 8, 120);

  digitalWrite(LED_FLASH, LOW);

  if (!ok) {
    const char* err = "{\"ok\":false, \"err\":\"capture_failed\"}";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, err, strlen(err));
    Serial.println("capture_handler: failed to get framebuffer after retries");
    return ESP_FAIL;
  }

  portENTER_CRITICAL(&mux);
  last_jpeg = std::move(buf);
  portEXIT_CRITICAL(&mux);
  capture_count++;

  const char* okmsg = "{\"ok\":true}";
  httpd_resp_set_type(req, "application/json");
  httpd_resp_send(req, okmsg, strlen(okmsg));
  return ESP_OK;
}

// ---------- Start HTTP server ----------
void startCameraServer() {
  Serial.println("Starting HTTP server...");
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 6;
  config.lru_purge_enable = true;
  config.stack_size = 8192;
  config.recv_wait_timeout = 5;

  if (httpd_start(&camera_httpd, &config) == ESP_OK) {
    Serial.println("Main HTTP server started (port 80)");
    httpd_uri_t index_uri = { .uri = "/", .method = HTTP_GET, .handler = index_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &index_uri);
    httpd_uri_t last_uri = { .uri = "/last.jpg", .method = HTTP_GET, .handler = last_jpg_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &last_uri);
    httpd_uri_t download_uri = { .uri = "/download", .method = HTTP_GET, .handler = download_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &download_uri);
    httpd_uri_t capture_uri = { .uri = "/capture", .method = HTTP_GET, .handler = capture_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &capture_uri);
    httpd_uri_t retry_uri = { .uri = "/retry", .method = HTTP_GET, .handler = retry_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &retry_uri);
    httpd_uri_t status_uri = { .uri = "/status", .method = HTTP_GET, .handler = status_handler, .user_ctx = NULL };
    httpd_register_uri_handler(camera_httpd, &status_uri);
    Serial.println("Registered UI and capture endpoints");
  } else {
    Serial.println("Failed to start main HTTP server");
  }
}

// ---------- Button ISR ----------
volatile bool capture_requested = false;
void IRAM_ATTR onCaptureBtn() { capture_requested = true; }

// ---------- Setup / Loop ----------
void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("=== Bekkusu-cam v3 booting ===");

  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  pinMode(LED_FLASH, OUTPUT);
  digitalWrite(LED_FLASH, LOW);

  pinMode(CAPTURE_BTN_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(CAPTURE_BTN_PIN), onCaptureBtn, FALLING);
  Serial.printf("Capture button on GPIO%d\n", CAPTURE_BTN_PIN);

  Serial.println("Initializing camera...");
  camera_ok = initCamera();
  if (!camera_ok) {
    Serial.println("Warning: camera init failed. AP and WebUI will still be available.");
  }

  Serial.println("Starting WiFi AP...");
  WiFi.mode(WIFI_AP);
  bool apOk = WiFi.softAP(AP_SSID, AP_PASS);
  IPAddress myIP = WiFi.softAPIP();
  Serial.print("AP IP address: ");
  Serial.println(myIP);
  Serial.printf("SSID: %s  PASS: %s\n", AP_SSID, AP_PASS);
  if (!apOk) Serial.println("softAP() returned false — check power/wifi stack");

  startCameraServer();
  Serial.println("Setup done. Open http://192.168.4.1/ in WiFi-connected device");
}

void loop() {
  if (capture_requested) {
    capture_requested = false;
    Serial.println("Physical capture button pressed");
    if (!camera_ok) {
      Serial.println("But camera is not ready");
      return;
    }
    flushCameraFrames(2, 30);

    digitalWrite(LED_FLASH, HIGH);
    vTaskDelay(80 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, LOW);
    vTaskDelay(10 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, HIGH);
    vTaskDelay(80 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, LOW);

    std::vector<uint8_t> tmp;
    if (captureToMemoryRetries(tmp, 8, 120)) {
      portENTER_CRITICAL(&mux);
      last_jpeg = std::move(tmp);
      portEXIT_CRITICAL(&mux);
      capture_count++;
      Serial.printf("Captured image, size %u bytes\n", (unsigned)last_jpeg.size());
    } else {
      Serial.println("captureToMemoryRetries failed from button");
    }
  }
  delay(20);
}
