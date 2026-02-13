#include "esp_camera.h"
#include <WiFi.h>
#include <HTTPClient.h>
#include <base64.h>
#include "board_config.h" // uncomment only if using Freenove version
// #define CAMERA_MODEL_WROVER_KIT
const char* ssid = ""; //wifi login details here
const char* password = ""; // and here
const char* serverName = ""; //put google script URL here
unsigned long previousMillis = 0;
const long interval = 30000UL;
void captureAndUpload();
String urlEncode(String str) {
  String encoded = "";
  char hex[3];
  for (size_t i = 0; i < str.length(); i++) {
    char c = str[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      encoded += c;
    } else {
      sprintf(hex, "%02X", c);
      encoded += '%' + String(hex);
    }
  }
  return encoded;
}
void setup() {
  Serial.begin(115200);
  delay(100);
  WiFi.begin(ssid, password);
  Serial.print("Connecting to ");
  Serial.println(ssid);
  unsigned long startTime = millis();
  const unsigned long timeout = 20000;
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < timeout) {
    delay(500);
    Serial.print(". Status: ");
    Serial.println(WiFi.status());
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected! IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nWiFi FAILED! Final status: ");
    Serial.println(WiFi.status());
    while (true) delay(1000);
  }
  // Camera config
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
  config.xclk_freq_hz = 10000000;
  config.pixel_format = PIXFORMAT_JPEG;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 20;
  config.fb_count = 2;
  config.grab_mode = CAMERA_GRAB_LATEST;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed 0x%x\n", err);
    while (1);
  }
  sensor_t* s = esp_camera_sensor_get();
  s->set_vflip(s, 1); // Flip vertically 180 degrees
  // s->set_hmirror(s, 1); // Mirror horizontally if needed
  s->set_framesize(s, FRAMESIZE_QVGA);
}
void loop() {
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;
    captureAndUpload();
  }
}
void captureAndUpload() {
  pinMode(4, OUTPUT); // Flash LED on GPIO 4
  digitalWrite(4, HIGH); // Turn on flash
  delay(200); // Brief flash (adjust for brightness)
  camera_fb_t* fb = esp_camera_fb_get();
  digitalWrite(4, LOW); // Turn off
  Serial.println(fb->len);
  if (!fb) {
    Serial.println("Capture failed");
    return;
  }
  String base64Image = base64::encode(fb->buf, fb->len);
  Serial.print("Base64 start: ");
  Serial.println(base64Image.substring(0, 20));
  int chunkSize = 100000;
  int chunks = (base64Image.length() + chunkSize - 1) / chunkSize;
  HTTPClient http;
  http.setRedirectLimit(5);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  for (int i = 0; i < chunks; i++) {
    String chunk = base64Image.substring(i * chunkSize, (i + 1) * chunkSize);
    http.begin(serverName);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    String data = "myFile=" + urlEncode(chunk) + "&chunks=" + String(chunks) + "&chunk=" + String(i);
    int code = http.POST(data);
    Serial.printf("Chunk %d/%d - HTTP %d\n", i + 1, chunks, code);
    Serial.println(base64Image.length());
    http.end();
  }
  esp_camera_fb_return(fb);
}