#include "esp_camera.h"
#include "esp_http_server.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

extern const char* ROBOFLOW_KEY;

// =====================
// آخر نتيجة تعرف
// =====================
struct Detection {
  char label[32];
  float confidence;
  int x, y, width, height;
};

#define MAX_DETECTIONS 10
Detection detections[MAX_DETECTIONS];
int detectionCount = 0;
unsigned long lastDetectionTime = 0;
bool isDetecting = false;

// =====================
// إرسال صورة لـ Roboflow
// =====================
void runDetection() {
  if (isDetecting) return;
  isDetecting = true;

  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) { isDetecting = false; return; }

  HTTPClient http;
  String url = "https://detect.roboflow.com/coco/3?api_key=";
  url += ROBOFLOW_KEY;
  url += "&confidence=40&overlap=30";

  http.begin(url);
  http.addHeader("Content-Type", "application/octet-stream");

  int httpCode = http.POST(fb->buf, fb->len);
  esp_camera_fb_return(fb);

  if (httpCode == 200) {
    String response = http.getString();
    StaticJsonDocument<4096> doc;
    DeserializationError error = deserializeJson(doc, response);

    if (!error) {
      JsonArray preds = doc["predictions"].as<JsonArray>();
      detectionCount = 0;
      for (JsonObject pred : preds) {
        if (detectionCount >= MAX_DETECTIONS) break;
        strlcpy(detections[detectionCount].label,
                pred["class"].as<const char*>(), 32);
        detections[detectionCount].confidence = pred["confidence"];
        detections[detectionCount].x          = pred["x"];
        detections[detectionCount].y          = pred["y"];
        detections[detectionCount].width      = pred["width"];
        detections[detectionCount].height     = pred["height"];
        detectionCount++;
      }
      lastDetectionTime = millis();
    }
  }

  http.end();
  isDetecting = false;
}

// =====================
// مهمة التعرف (كل 3 ثواني)
// =====================
void detectionTask(void* arg) {
  for (;;) {
    runDetection();
    vTaskDelay(pdMS_TO_TICKS(3000));
  }
}

// =====================
// Handler: /status
// =====================
static esp_err_t statusHandler(httpd_req_t* req) {
  String json = "{\"detections\":[";
  for (int i = 0; i < detectionCount; i++) {
    if (i > 0) json += ",";
    json += "{\"label\":\"" + String(detections[i].label) + "\",";
    json += "\"confidence\":" + String(detections[i].confidence, 2) + ",";
    json += "\"x\":" + String(detections[i].x) + ",";
    json += "\"y\":" + String(detections[i].y) + ",";
    json += "\"w\":" + String(detections[i].width) + ",";
    json += "\"h\":" + String(detections[i].height) + "}";
  }
  json += "],\"detecting\":" + String(isDetecting ? "true" : "false") + "}";

  httpd_resp_set_type(req, "application/json");
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");
  return httpd_resp_sendstr(req, json.c_str());
}

// =====================
// Handler: /stream
// =====================
#define PART_BOUNDARY "frame"
static const char* STREAM_CONTENT_TYPE =
  "multipart/x-mixed-replace;boundary=" PART_BOUNDARY;
static const char* STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* STREAM_PART =
  "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

static esp_err_t streamHandler(httpd_req_t* req) {
  char buf[64];
  httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true) {
    camera_fb_t* fb = esp_camera_fb_get();
    if (!fb) break;

    httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    size_t hlen = snprintf(buf, sizeof(buf), STREAM_PART, fb->len);
    httpd_resp_send_chunk(req, buf, hlen);
    esp_err_t res = httpd_resp_send_chunk(req, (const char*)fb->buf, fb->len);
    esp_camera_fb_return(fb);
    if (res != ESP_OK) break;
  }
  return ESP_OK;
}

// =====================
// Handler: / (صفحة الويب)
// =====================
static esp_err_t rootHandler(httpd_req_t* req) {
  const char* html = R"rawhtml(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>ESP32 Vision</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: 'Segoe UI', sans-serif;
      background: #0f0f0f;
      color: #eee;
      display: flex;
      flex-direction: column;
      align-items: center;
      padding: 20px;
      min-height: 100vh;
    }
    h1 { font-size: 1.3em; margin-bottom: 16px; color: #fff; letter-spacing: 1px; }

    #cam-wrap {
      position: relative;
      width: 100%;
      max-width: 640px;
    }
    #stream {
      width: 100%;
      display: block;
      border-radius: 12px;
      border: 2px solid #333;
    }
    #overlay-canvas {
      position: absolute;
      top: 0; left: 0;
      width: 100%; height: 100%;
      border-radius: 12px;
      pointer-events: none;
    }

    #status-bar {
      width: 100%;
      max-width: 640px;
      margin-top: 12px;
      background: #1a1a1a;
      border-radius: 10px;
      padding: 12px 16px;
      font-size: 0.9em;
      color: #aaa;
      display: flex;
      align-items: center;
      gap: 10px;
    }
    #spinner {
      width: 14px; height: 14px;
      border: 2px solid #444;
      border-top-color: #4fc3f7;
      border-radius: 50%;
      animation: spin 0.8s linear infinite;
      display: none;
    }
    #spinner.active { display: block; }
    @keyframes spin { to { transform: rotate(360deg); } }

    #detections-box {
      width: 100%;
      max-width: 640px;
      margin-top: 12px;
      display: flex;
      flex-wrap: wrap;
      gap: 8px;
    }
    .det-chip {
      background: #1e2a1e;
      border: 1px solid #2e5c2e;
      border-radius: 20px;
      padding: 6px 14px;
      font-size: 0.85em;
      color: #81c784;
      display: flex;
      align-items: center;
      gap: 6px;
    }
    .det-chip .conf {
      background: #2e5c2e;
      border-radius: 10px;
      padding: 2px 7px;
      font-size: 0.8em;
      color: #a5d6a7;
    }
    #no-detection {
      color: #555;
      font-size: 0.9em;
      padding: 8px 0;
    }
  </style>
</head>
<body>
  <h1>📷 ESP32 Vision</h1>

  <div id="cam-wrap">
    <img id="stream" src="/stream" alt="stream">
    <canvas id="overlay-canvas"></canvas>
  </div>

  <div id="status-bar">
    <div id="spinner"></div>
    <span id="status-text">جاري التعرف...</span>
  </div>

  <div id="detections-box">
    <span id="no-detection">في انتظار النتائج...</span>
  </div>

<script>
  const canvas  = document.getElementById('overlay-canvas');
  const ctx     = canvas.getContext('2d');
  const stream  = document.getElementById('stream');
  const spinner = document.getElementById('spinner');
  const statusT = document.getElementById('status-text');
  const detBox  = document.getElementById('detections-box');

  const COLORS = ['#ef5350','#42a5f5','#66bb6a','#ffa726','#ab47bc','#26c6da'];

  function resizeCanvas() {
    canvas.width  = stream.offsetWidth;
    canvas.height = stream.offsetHeight;
  }
  stream.addEventListener('load', resizeCanvas);
  window.addEventListener('resize', resizeCanvas);

  async function poll() {
    try {
      const res  = await fetch('/status');
      const data = await res.json();

      spinner.classList.toggle('active', data.detecting);
      statusT.textContent = data.detecting
        ? 'جاري التحليل...'
        : 'آخر تحليل: ' + new Date().toLocaleTimeString('ar');

      resizeCanvas();
      ctx.clearRect(0, 0, canvas.width, canvas.height);

      // حساب نسبة التحجيم (الكاميرا 320x240، العرض مختلف)
      const scaleX = canvas.width  / 320;
      const scaleY = canvas.height / 240;

      detBox.innerHTML = '';
      if (data.detections.length === 0) {
        detBox.innerHTML = '<span id="no-detection">ما اكتشف شيء</span>';
      }

      data.detections.forEach((d, i) => {
        const color = COLORS[i % COLORS.length];

        // رسم المربع على الكاميرا
        const bx = (d.x - d.w / 2) * scaleX;
        const by = (d.y - d.h / 2) * scaleY;
        const bw = d.w * scaleX;
        const bh = d.h * scaleY;

        ctx.strokeStyle = color;
        ctx.lineWidth   = 2.5;
        ctx.strokeRect(bx, by, bw, bh);

        // تسمية فوق المربع
        ctx.fillStyle = color;
        ctx.fillRect(bx, by - 22, bw, 22);
        ctx.fillStyle = '#fff';
        ctx.font      = 'bold 13px Segoe UI';
        ctx.fillText(d.label + ' ' + Math.round(d.confidence * 100) + '%', bx + 5, by - 6);

        // chip تحت الصورة
        const chip = document.createElement('div');
        chip.className = 'det-chip';
        chip.style.borderColor = color;
        chip.style.color = color;
        chip.innerHTML = d.label +
          '<span class="conf" style="background:' + color + '22;color:' + color + '">' +
          Math.round(d.confidence * 100) + '%</span>';
        detBox.appendChild(chip);
      });

    } catch(e) {}
    setTimeout(poll, 1000);
  }

  poll();
</script>
</body>
</html>
)rawhtml";

  httpd_resp_set_type(req, "text/html");
  return httpd_resp_sendstr(req, html);
}

// =====================
// تشغيل السيرفر
// =====================
void startServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port      = 80;
  config.max_uri_handlers = 8;

  httpd_handle_t server = NULL;
  if (httpd_start(&server, &config) == ESP_OK) {
    httpd_uri_t root_uri   = { "/",       HTTP_GET, rootHandler,   NULL };
    httpd_uri_t stream_uri = { "/stream", HTTP_GET, streamHandler, NULL };
    httpd_uri_t status_uri = { "/status", HTTP_GET, statusHandler, NULL };

    httpd_register_uri_handler(server, &root_uri);
    httpd_register_uri_handler(server, &stream_uri);
    httpd_register_uri_handler(server, &status_uri);

    Serial.println("السيرفر شغال على بورت 80");
  }

  xTaskCreatePinnedToCore(detectionTask, "detection", 8192, NULL, 1, NULL, 0);
}
