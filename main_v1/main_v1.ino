// Bekkusu-cam - Fixed full sketch (AI-Thinker ESP32-CAM)
// AP: SSID and PASS defined below (change before flashing)
// Physical capture button: GPIO13 (do NOT use GPIO0)
// LED flash: GPIO4 (AI-Thinker typical)
// Board: AI Thinker ESP32-CAM in Arduino IDE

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

#define AP_SSID "your-ssid"
#define AP_PASS "your-pass"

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
#define CAPTURE_BTN_PIN 13  // moved off GPIO0 to avoid boot issues

static httpd_handle_t camera_httpd = NULL;
static httpd_handle_t stream_httpd = NULL;

static std::vector<uint8_t> last_jpeg; // last captured image in RAM
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
bool camera_ok = false;

// ---------------- Camera init ----------------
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

  // Conservative settings (works without PSRAM)
  config.frame_size = FRAMESIZE_QVGA; // change to FRAMESIZE_VGA if PSRAM enabled
  config.jpeg_quality = 12;
  config.fb_count = 1; // change to 2 if PSRAM is enabled

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }
  Serial.println("Camera init OK");
  return true;
}

// ---------------- Utility: capture to memory ----------------
bool captureToMemory(std::vector<uint8_t> &out) {
  if (!camera_ok) return false;
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed: fb is NULL");
    return false;
  }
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

// ---------------- HTTP Handlers ----------------

// index page (full HTML UI)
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
    :root{
      --fuchsia:#ff2fa6;
      --softblue:#8edfff;
      --bg:#0b0b12;
    }
    html,body{height:100%;margin:0;background:linear-gradient(180deg,#05060a,#081226);font-family:'Press Start 2P',monospace;color:var(--softblue);}
    .container{max-width:760px;margin:18px auto;padding:14px;border-radius:12px;box-shadow:0 6px 18px rgba(0,0,0,0.6);background:rgba(10,12,20,0.55);}
    header{display:flex;justify-content:space-between;align-items:center;padding:8px 12px;}
    header h1{font-size:16px;margin:0;color:var(--fuchsia);}
    .badge{background:rgba(255,255,255,0.05);padding:6px 8px;border-radius:8px;color:var(--softblue);}
    .preview{display:flex;justify-content:center;padding:12px;}
    img#stream {max-width:100%;border-radius:8px;border:4px solid rgba(255,255,255,0.03);}
    .controls{display:flex;gap:12px;justify-content:center;padding:12px;flex-wrap:wrap;}
    button{border:none;padding:10px 12px;border-radius:10px;cursor:pointer;font-family:'Press Start 2P',monospace;}
    .cheese{background:linear-gradient(90deg,var(--fuchsia),#ff7acb);color:#fff;}
    .save{background:linear-gradient(90deg,var(--softblue),#b3f0ff);color:#04131a;}
    .retry{background:rgba(255,255,255,0.06);color:var(--softblue);}
    footer{padding:10px;text-align:center;font-size:10px;color:#9fbfdc;opacity:0.9;}
    .note{font-size:10px;color:#b3cbe0;}
  </style>
</head>
<body>
  <div class="container">
    <header>
      <h1>Bekkusu-cam</h1>
      <div class="badge">[ O ]</div>
    </header>
    <div class="preview">
      <img id="stream" src="/stream" alt="camera stream">
    </div>
    <div class="controls">
      <button class="cheese" onclick="takePic()">cheese!</button>
      <button class="save" onclick="downloadPic()">yeay^^</button>
      <button class="retry" onclick="retryPic()">retry</button>
    </div>
    <p class="note">Press the physical GPIO13 button for capture (don't hold during boot).</p>
    <footer>mini-cam that sculpt 7.386% of the world (?)</footer>
  </div>

<script>
async function takePic(){
  try{
    const r = await fetch('/capture');
    const j = await r.json();
    if (j.ok) {
      document.getElementById('stream').src = '/last.jpg?ts=' + Date.now();
    } else {
      if (j.err) alert('capture failed: ' + j.err);
      else alert('capture failed');
    }
  }catch(e){alert('error: '+e)}
}

function downloadPic(){
  window.location.href = '/download';
}

async function retryPic(){
  await fetch('/retry');
  document.getElementById('stream').src = '/stream';
}
</script>
</body>
</html>
  )rawliteral";

  httpd_resp_set_type(req, "text/html");
  httpd_resp_send(req, html, strlen(html));
  return ESP_OK;
}

// serve last.jpg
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

// download as attachment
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

// capture handler (with flash)
esp_err_t capture_handler(httpd_req_t *req) {
  if (!camera_ok) {
    const char* err = "{\"ok\":false, \"err\":\"camera_not_ready\"}";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, err, strlen(err));
    return ESP_FAIL;
  }

  // Flash behavior (brief warm-up + capture)
  digitalWrite(LED_FLASH, HIGH);
  delay(80);
  digitalWrite(LED_FLASH, LOW);
  digitalWrite(LED_FLASH, HIGH);

  std::vector<uint8_t> buf;
  bool ok = captureToMemory(buf);

  digitalWrite(LED_FLASH, LOW);

  if (!ok) {
    const char* err = "{\"ok\":false}";
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, err, strlen(err));
    return ESP_FAIL;
  }

  portENTER_CRITICAL(&mux);
  last_jpeg = std::move(buf);
  portEXIT_CRITICAL(&mux);

  const char* okmsg = "{\"ok\":true}";
  httpd_resp_set_type(req, "application/json");
  httpd_resp_send(req, okmsg, strlen(okmsg));
  return ESP_OK;
}

// mjpeg stream (port 81)
static esp_err_t stream_handler(httpd_req_t *req) {
  if (!camera_ok) {
    return httpd_resp_send_404(req);
  }
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  const char* boundary = "frame";
  httpd_resp_set_type(req, "multipart/x-mixed-replace;boundary=frame");
  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed in stream");
      res = ESP_FAIL;
      break;
    }
    char part_header[64];
    size_t hlen = snprintf(part_header, sizeof(part_header),
                           "\r\n--%s\r\nContent-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n",
                           boundary, (unsigned)fb->len);
    if (httpd_resp_send_chunk(req, part_header, hlen) != ESP_OK) {
      esp_camera_fb_return(fb);
      res = ESP_FAIL;
      break;
    }
    if (httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len) != ESP_OK) {
      esp_camera_fb_return(fb);
      res = ESP_FAIL;
      break;
    }
    esp_camera_fb_return(fb);
    vTaskDelay(100 / portTICK_PERIOD_MS);
  }
  return res;
}

// ---------------- Server startup ----------------
void startCameraServer() {
  Serial.println("Starting HTTP servers...");
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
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
  } else {
    Serial.println("Failed to start main HTTP server");
  }

  httpd_config_t stream_config = HTTPD_DEFAULT_CONFIG();
  stream_config.server_port = 81;
  if (httpd_start(&stream_httpd, &stream_config) == ESP_OK) {
    Serial.println("Stream server started on port 81");
    httpd_uri_t stream_uri = { .uri = "/stream", .method = HTTP_GET, .handler = stream_handler, .user_ctx = NULL };
    httpd_register_uri_handler(stream_httpd, &stream_uri);
  } else {
    Serial.println("Failed to start stream server");
  }
}

// ---------------- Button interrupt ----------------
volatile bool capture_requested = false;
void IRAM_ATTR onCaptureBtn() {
  capture_requested = true;
}

// ---------------- Setup/Loop ----------------
void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println();
  Serial.println("=== Bekkusu-cam booting ===");

  // quiet brownout spam
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);

  pinMode(LED_FLASH, OUTPUT);
  digitalWrite(LED_FLASH, LOW);

  // button (GPIO13) - button should connect to GND when pressed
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
  if (!apOk) {
    Serial.println("softAP() returned false — check power/wifi stack");
  }

  startCameraServer();

  Serial.println("Setup done. Open http://192.168.4.1/ in WiFi-connected device");
}

void loop() {
  if (capture_requested) {
    capture_requested = false;
    Serial.println("Physical capture button pressed");
    if (!camera_ok) {
      Serial.println("But camera is not ready");
      // use return instead of continue to exit loop() cleanly
      return;
    }
    // flash + capture
    digitalWrite(LED_FLASH, HIGH);
    vTaskDelay(80 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, LOW);
    vTaskDelay(10 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, HIGH);
    vTaskDelay(80 / portTICK_PERIOD_MS);
    digitalWrite(LED_FLASH, LOW);

    std::vector<uint8_t> tmp;
    if (captureToMemory(tmp)) {
      portENTER_CRITICAL(&mux);
      last_jpeg = std::move(tmp);
      portEXIT_CRITICAL(&mux);
      Serial.printf("Captured image, size %u bytes\n", (unsigned)last_jpeg.size());
    } else {
      Serial.println("captureToMemory() failed from button");
    }
  }
  delay(20);
}