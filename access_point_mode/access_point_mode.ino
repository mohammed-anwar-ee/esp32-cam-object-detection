#include "esp_camera.h"
#include "camera_pins.h"
#include <WiFi.h>

// إعدادات الشبكة الخاصة بالـ ESP32
const char* AP_SSID     = "ESP32-Vision";
const char* AP_PASSWORD = "CHANGE_ME_8+_CHARS";

void startServer();

void setup() {
  Serial.begin(115200);
  Serial.println();

  // إعداد الكاميرا
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer   = LEDC_TIMER_0;
  config.pin_d0       = Y2_GPIO_NUM;
  config.pin_d1       = Y3_GPIO_NUM;
  config.pin_d2       = Y4_GPIO_NUM;
  config.pin_d3       = Y5_GPIO_NUM;
  config.pin_d4       = Y6_GPIO_NUM;
  config.pin_d5       = Y7_GPIO_NUM;
  config.pin_d6       = Y8_GPIO_NUM;
  config.pin_d7       = Y9_GPIO_NUM;
  config.pin_xclk     = XCLK_GPIO_NUM;
  config.pin_pclk     = PCLK_GPIO_NUM;
  config.pin_vsync    = VSYNC_GPIO_NUM;
  config.pin_href     = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn     = PWDN_GPIO_NUM;
  config.pin_reset    = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size   = FRAMESIZE_QVGA;
  config.pixel_format = PIXFORMAT_JPEG;
  config.grab_mode    = CAMERA_GRAB_LATEST;
  config.fb_location  = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count     = 2;

  if (!psramFound()) {
    config.fb_location  = CAMERA_FB_IN_DRAM;
    config.fb_count     = 1;
    config.frame_size   = FRAMESIZE_QQVGA;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("فشل تشغيل الكاميرا: 0x%x\n", err);
    return;
  }
  Serial.println("الكاميرا شغالة!");

  // تشغيل الـ ESP32 كشبكة واي فاي
  WiFi.softAP(AP_SSID, AP_PASSWORD);
  IPAddress IP = WiFi.softAPIP();
  Serial.print("شبكة ESP32-Vision شغالة! افتح المتصفح على: http://");
  Serial.println(IP);

  startServer();
}

void loop() {
  delay(10000);
}
