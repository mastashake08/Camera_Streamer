#include <Arduino.h>
#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"
#include "FS.h"
#include "SD.h"
#include "SPI.h"

// ===========================================
// WiFi Configuration - Read from SD Card
// ===========================================
// WiFi credentials will be read from /wifi.txt on SD card
// Format: SSID on first line, password on second line
String ssid = "";
String password = "";

// ===========================================
// LED Pin Definitions
// ===========================================
// Using built-in LED_BUILTIN definition from board variant (GPIO21)

// LED Status Indicators:
// - Fast Blink (100ms): Initializing/Connecting to WiFi
// - Slow Blink (500ms): WiFi connected, waiting for stream
// - Solid ON: Streaming active
// - Solid OFF: Error state

// ===========================================
// SD Card Pin Definitions
// ===========================================
#define SD_CS_PIN         21  // SD card chip select (shared with LED)

// ===========================================
// Camera Pin Definitions (XIAO ESP32S3 Sense)
// ===========================================
#define PWDN_GPIO_NUM     -1
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM     10
#define SIOD_GPIO_NUM     40
#define SIOC_GPIO_NUM     39

#define Y9_GPIO_NUM       48
#define Y8_GPIO_NUM       11
#define Y7_GPIO_NUM       12
#define Y6_GPIO_NUM       14
#define Y5_GPIO_NUM       16
#define Y4_GPIO_NUM       18
#define Y3_GPIO_NUM       17
#define Y2_GPIO_NUM       15
#define VSYNC_GPIO_NUM    38
#define HREF_GPIO_NUM     47
#define PCLK_GPIO_NUM     13

// ===========================================
// Global Variables
// ===========================================
httpd_handle_t stream_httpd = NULL;
httpd_handle_t camera_httpd = NULL;
bool isStreaming = false;
unsigned long lastBlinkTime = 0;
bool ledState = false;

// ===========================================
// Function Declarations
// ===========================================
void startCameraServer();
bool initCamera();
void blinkLED(int interval);
void setLED(bool state);
bool readWiFiConfig();

// ===========================================
// LED Control Functions
// ===========================================
void setLED(bool state) {
  digitalWrite(LED_BUILTIN, state ? HIGH : LOW);
  ledState = state;
}

void blinkLED(int interval) {
  unsigned long currentTime = millis();
  if (currentTime - lastBlinkTime >= interval) {
    ledState = !ledState;
    setLED(ledState);
    lastBlinkTime = currentTime;
  }
}

// ===========================================
// Read WiFi Configuration from SD Card
// ===========================================
bool readWiFiConfig() {
  Serial.println("\nInitializing SD card...");
  
  if (!SD.begin(SD_CS_PIN)) {
    Serial.println("✗ SD card mount failed!");
    Serial.println("Please check:");
    Serial.println("  - SD card is properly inserted");
    Serial.println("  - SD card is formatted as FAT32");
    Serial.println("  - Card is 32GB or smaller");
    return false;
  }
  
  uint8_t cardType = SD.cardType();
  if (cardType == CARD_NONE) {
    Serial.println("✗ No SD card attached");
    return false;
  }
  
  Serial.print("✓ SD Card Type: ");
  if (cardType == CARD_MMC) {
    Serial.println("MMC");
  } else if (cardType == CARD_SD) {
    Serial.println("SDSC");
  } else if (cardType == CARD_SDHC) {
    Serial.println("SDHC");
  } else {
    Serial.println("UNKNOWN");
  }
  
  // Read WiFi credentials from file
  File file = SD.open("/wifi.txt");
  if (!file) {
    Serial.println("✗ Failed to open /wifi.txt");
    Serial.println("\nPlease create a file named 'wifi.txt' in the SD card root with:");
    Serial.println("  Line 1: Your WiFi SSID");
    Serial.println("  Line 2: Your WiFi Password");
    Serial.println("\nExample wifi.txt:");
    Serial.println("  MyWiFiNetwork");
    Serial.println("  MyPassword123");
    return false;
  }
  
  // Read SSID (first line)
  ssid = "";
  while (file.available()) {
    char c = file.read();
    if (c == '\n' || c == '\r') {
      break;
    }
    ssid += c;
  }
  
  // Skip any remaining newline characters
  while (file.available() && (file.peek() == '\n' || file.peek() == '\r')) {
    file.read();
  }
  
  // Read password (second line)
  password = "";
  while (file.available()) {
    char c = file.read();
    if (c == '\n' || c == '\r') {
      break;
    }
    password += c;
  }
  
  file.close();
  
  // Trim whitespace
  ssid.trim();
  password.trim();
  
  if (ssid.length() == 0) {
    Serial.println("✗ SSID is empty in wifi.txt");
    return false;
  }
  
  Serial.println("✓ WiFi configuration loaded from SD card");
  Serial.printf("  SSID: %s\n", ssid.c_str());
  Serial.printf("  Password: %s\n", password.length() > 0 ? "********" : "(empty)");
  
  return true;
}

// ===========================================
// Camera Initialization
// ===========================================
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
  config.pin_sccb_sda = SIOD_GPIO_NUM;  // Updated from deprecated pin_sscb_sda
  config.pin_sccb_scl = SIOC_GPIO_NUM;  // Updated from deprecated pin_sscb_scl
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.frame_size = FRAMESIZE_UXGA;  // UXGA resolution
  config.pixel_format = PIXFORMAT_JPEG; // For streaming
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.jpeg_quality = 12;
  config.fb_count = 1;
  
  // If PSRAM is present, use higher quality settings
  if(config.pixel_format == PIXFORMAT_JPEG) {
    if(psramFound()) {
      config.jpeg_quality = 10;
      config.fb_count = 2;
      config.grab_mode = CAMERA_GRAB_LATEST;
    } else {
      // Limit frame size when PSRAM is not available
      config.frame_size = FRAMESIZE_SVGA;
      config.fb_location = CAMERA_FB_IN_DRAM;
    }
  } else {
    // Best option for face detection/recognition
    config.frame_size = FRAMESIZE_240X240;
    config.fb_count = 2;
  }
  
  // Initialize camera
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    return false;
  }
  
  // Get sensor settings
  sensor_t * s = esp_camera_sensor_get();
  // Initial sensors are flipped vertically and colors are a bit saturated
  if (s->id.PID == OV3660_PID) {
    s->set_vflip(s, 1);        // flip it back
    s->set_brightness(s, 1);   // up the brightness just a bit
    s->set_saturation(s, -2);  // lower the saturation
  }
  // Drop down frame size for higher initial frame rate
  if(config.pixel_format == PIXFORMAT_JPEG) {
    s->set_framesize(s, FRAMESIZE_QVGA);
  }
  
  Serial.println("Camera initialized successfully!");
  return true;
}

// ===========================================
// Stream Handler
// ===========================================
static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t * _jpg_buf = NULL;
  char * part_buf[64];

  res = httpd_resp_set_type(req, "multipart/x-mixed-replace; boundary=frame");
  if(res != ESP_OK) {
    return res;
  }

  // Turn on LED to indicate streaming is active
  isStreaming = true;
  setLED(true);

  while(true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed");
      res = ESP_FAIL;
    } else {
      if(fb->format != PIXFORMAT_JPEG) {
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if(!jpeg_converted) {
          Serial.println("JPEG compression failed");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }
    if(res == ESP_OK) {
      size_t hlen = snprintf((char *)part_buf, 64, "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    if(res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    if(res == ESP_OK) {
      res = httpd_resp_send_chunk(req, "\r\n--frame\r\n", 13);
    }
    if(fb) {
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if(_jpg_buf) {
      free(_jpg_buf);
      _jpg_buf = NULL;
    }
    if(res != ESP_OK) {
      break;
    }
  }
  
  // Turn off streaming indicator when client disconnects
  isStreaming = false;
  
  return res;
}

// ===========================================
// Index Page Handler
// ===========================================
static esp_err_t index_handler(httpd_req_t *req) {
  const char* html = 
    "<!DOCTYPE html>"
    "<html>"
    "<head>"
    "<title>XIAO ESP32S3 Camera Stream</title>"
    "<style>"
    "body { font-family: Arial; text-align: center; margin: 0; padding: 20px; background: #1a1a1a; color: #fff; }"
    "h1 { color: #4CAF50; }"
    "img { max-width: 90%; height: auto; border: 3px solid #4CAF50; border-radius: 10px; }"
    ".info { margin: 20px; padding: 10px; background: #333; border-radius: 5px; }"
    "</style>"
    "</head>"
    "<body>"
    "<h1>📷 XIAO ESP32S3 Camera Stream</h1>"
    "<div class='info'>"
    "<p>Live video stream from Seeed XIAO ESP32S3 Sense</p>"
    "</div>"
    "<img src='/stream' />"
    "</body>"
    "</html>";
  
  return httpd_resp_send(req, html, HTTPD_RESP_USE_STRLEN);
}

// ===========================================
// Start Camera Web Server
// ===========================================
void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  httpd_uri_t index_uri = {
    .uri       = "/",
    .method    = HTTP_GET,
    .handler   = index_handler,
    .user_ctx  = NULL
  };

  httpd_uri_t stream_uri = {
    .uri       = "/stream",
    .method    = HTTP_GET,
    .handler   = stream_handler,
    .user_ctx  = NULL
  };

  Serial.println("Starting web server...");
  if (httpd_start(&camera_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(camera_httpd, &index_uri);
    httpd_register_uri_handler(camera_httpd, &stream_uri);
    Serial.println("Camera server started successfully!");
  } else {
    Serial.println("Failed to start camera server!");
  }
}

// ===========================================
// Setup Function
// ===========================================
void setup() {
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  Serial.println();
  Serial.println("========================================");
  Serial.println("  XIAO ESP32S3 Camera Streamer");
  Serial.println("========================================");
  
  // Initialize LED
  pinMode(LED_BUILTIN, OUTPUT);
  setLED(false);
  Serial.println("\nLED Status Indicators:");
  Serial.println("  Fast Blink: Connecting to WiFi");
  Serial.println("  Slow Blink: Ready for streaming");
  Serial.println("  Solid ON:   Streaming active");
  
  // Read WiFi configuration from SD card
  if (!readWiFiConfig()) {
    Serial.println("\n✗ Failed to load WiFi configuration from SD card");
    setLED(false);
    return;
  }
  
  // Initialize camera
  Serial.println("\nInitializing camera...");
  if (!initCamera()) {
    Serial.println("Camera initialization failed!");
    Serial.println("Please check:");
    Serial.println("  - Camera module is properly connected");
    Serial.println("  - PSRAM is enabled in platformio.ini");
    // Error state: LED stays off
    setLED(false);
    return;
  }
  
  // Connect to WiFi
  Serial.println("\nConnecting to WiFi...");
  Serial.printf("SSID: %s\n", ssid.c_str());
  
  WiFi.begin(ssid.c_str(), password.c_str());
  WiFi.setSleep(false);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    blinkLED(100);  // Fast blink while connecting
    delay(100);
    Serial.print(".");
    attempts++;
  }
  Serial.println();
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✓ WiFi connected successfully!");
    Serial.println("========================================");
    Serial.println("  Camera Stream Information");
    Serial.println("========================================");
    Serial.printf("IP Address: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("Stream URL: http://%s/\n", WiFi.localIP().toString().c_str());
    Serial.printf("Direct Stream: http://%s/stream\n", WiFi.localIP().toString().c_str());
    Serial.println("========================================");
    Serial.println("\nOpen the URL in your web browser to view the stream!");
    
    // Start the camera server
    startCameraServer();
  } else {
    Serial.println("\n✗ WiFi connection failed!");
    Serial.println("Please check:");
    Serial.println("  - WiFi credentials are correct");
    Serial.println("  - Router is powered on and in range");
    Serial.println("  - 2.4GHz WiFi is enabled (ESP32 doesn't support 5GHz)");
    // Error state: LED stays off
    setLED(false);
  }
}

// ===========================================
// Loop Function
// ===========================================
void loop() {
  static unsigned long lastStatusPrint = 0;
  
  // Update LED based on current state
  if (WiFi.status() != WL_CONNECTED) {
    // WiFi disconnected - fast blink
    blinkLED(100);
  } else if (isStreaming) {
    // Streaming active - solid ON
    setLED(true);
  } else {
    // WiFi connected, waiting for stream - slow blink
    blinkLED(500);
  }
  
  // Print status every 10 seconds
  if (millis() - lastStatusPrint >= 10000) {
    if (WiFi.status() == WL_CONNECTED) {
      Serial.printf("[Status] %s | IP: %s\n", 
                    isStreaming ? "Streaming" : "Ready", 
                    WiFi.localIP().toString().c_str());
    } else {
      Serial.println("[Status] WiFi disconnected - attempting reconnection...");
      WiFi.reconnect();
    }
    lastStatusPrint = millis();
  }
  
  delay(10);  // Small delay for LED updates
}