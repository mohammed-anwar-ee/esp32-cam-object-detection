# ESP32-CAM Live Object Detection

Real-time camera streaming with object-detection overlays on an **ESP32-CAM**, served as a web page any phone or laptop can open.

Two firmware variants:

| Folder | Network | Detection |
| --- | --- | --- |
| `station_mode/` | Joins your Wi-Fi | Sends frames to the **Roboflow** inference API (COCO model) and draws the returned boxes, labels, and confidence |
| `access_point_mode/` | Creates its own Wi-Fi (`ESP32-Vision`), no internet needed | Lightweight on-device region detection (3 × 4 grid brightness analysis) |

## How it works

- Camera runs in JPEG mode with PSRAM double-buffering (falls back to QQVGA without PSRAM)
- A FreeRTOS task grabs frames and runs detection in the background
- Built-in HTTP server (`esp_http_server`):
  - `/` — web dashboard
  - `/stream` — MJPEG live video
  - `/status` — detections as JSON (label, confidence, x, y, w, h)

## Setup

1. Open the folder in Arduino IDE with the **ESP32** board package (AI-Thinker ESP32-CAM).
2. Station mode: set `WIFI_SSID`, `WIFI_PASSWORD`, and `ROBOFLOW_KEY` in `station_mode.ino`.
   Access-point mode: set `AP_PASSWORD` in `access_point_mode.ino`.
3. Upload, open the Serial Monitor (115200), and browse to the printed IP address.

> Never commit real Wi-Fi passwords or API keys. The values in this repository are placeholders.

## Hardware

AI-Thinker ESP32-CAM (OV2640), USB-to-serial adapter, 5 V supply.
