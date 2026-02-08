/**
 * TeleGuard - IoT Smart Access System
 * Based on ESP32-CAM & Telegram Bot API
 * * Author: Muhammad Bintang Alkautsar (@starbaudelaire)
 * Features: Visual Notification, Remote Unlocking, HTTP Multipart Upload
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include "soc/soc.h"
#include "soc/rtc_cntl_reg.h"
#include "esp_camera.h"
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>

// Import Credentials
#include "secrets.h"

// ================= HARDWARE CONFIGURATION =================
#define SERVO_PIN       12
#define BUTTON_PIN      13
#define FLASH_LED_PIN   4

// Camera Pin Definition (AI Thinker Model)
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

// ================= GLOBAL OBJECTS & VARIABLES =================
Servo doorServo;
WiFiClientSecure clientTCP;
UniversalTelegramBot bot(SECRET_BOT_TOKEN, clientTCP);

// Logic States
int lastButtonState = HIGH;      
int currentButtonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

bool isFlashActive = false;
unsigned long flashTimer = 0;
bool isDoorOpen = false;
unsigned long doorTimer = 0;
bool pendingPhotoRequest = false;
bool useFlashForPhoto = false;

// Bot Polling
int botDelay = 1000;
unsigned long lastBotRun = 0;

// ================= INITIALIZATION FUNCTIONS =================

void configCamera() {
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

  // Optimize for Streaming/Upload speed vs Quality
  if(psramFound()){
    config.frame_size = FRAMESIZE_SVGA; 
    config.jpeg_quality = 12;  
    config.fb_count = 1;
  } else {
    config.frame_size = FRAMESIZE_VGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    delay(1000);
    ESP.restart();
  }
}

void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(SECRET_SSID, SECRET_PASS);
  clientTCP.setCACert(TELEGRAM_CERTIFICATE_ROOT);

  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected. IP: " + WiFi.localIP().toString());
}

// ================= CORE FUNCTIONS =================

// Custom HTTP Multipart POST to bypass SSL overhead (Faster Upload)
String sendPhotoToTelegram(bool useFlash) {
  const char* telegramDomain = "api.telegram.org";
  String responseBody = "";
  camera_fb_t * fb = NULL;

  // Clear buffer
  fb = esp_camera_fb_get(); 
  esp_camera_fb_return(fb); 
  
  // Flash Handling
  if (useFlash) {
    digitalWrite(FLASH_LED_PIN, HIGH);
    delay(300); 
  }

  // Capture
  fb = esp_camera_fb_get();
  if(!fb) {
    Serial.println("Camera capture failed");
    digitalWrite(FLASH_LED_PIN, LOW);
    return "Camera Error";
  }

  if (useFlash) {
    delay(100); 
    digitalWrite(FLASH_LED_PIN, LOW);
  }

  // Connection
  WiFiClientSecure client_upload; 
  client_upload.setInsecure(); // Skip certificate check for speed

  if (client_upload.connect(telegramDomain, 443)) {
    Serial.println("Sending photo...");
    
    String head = "--TeleGuardBoundary\r\nContent-Disposition: form-data; name=\"chat_id\"; \r\n\r\n" + SECRET_CHAT_ID + "\r\n--TeleGuardBoundary\r\nContent-Disposition: form-data; name=\"photo\"; filename=\"capture.jpg\"\r\nContent-Type: image/jpeg\r\n\r\n";
    String tail = "\r\n--TeleGuardBoundary--\r\n";

    uint32_t totalLen = fb->len + head.length() + tail.length();

    client_upload.println("POST /bot" + SECRET_BOT_TOKEN + "/sendPhoto HTTP/1.1");
    client_upload.println("Host: " + String(telegramDomain));
    client_upload.println("Content-Length: " + String(totalLen));
    client_upload.println("Content-Type: multipart/form-data; boundary=TeleGuardBoundary");
    client_upload.println();
    client_upload.print(head);

    // Send Image Data in Chunks
    uint8_t *fbBuf = fb->buf;
    size_t fbLen = fb->len;
    for (size_t n=0; n<fbLen; n+=1024) {
      if (n+1024 < fbLen) client_upload.write(fbBuf, 1024);
      else client_upload.write(fbBuf, fbLen % 1024);
      fbBuf += 1024;
    }
    client_upload.print(tail);
    esp_camera_fb_return(fb); 
    
    // Wait for response (Timeout 10s)
    long startTimer = millis();
    boolean state = false;
    while ((millis() - startTimer) < 10000) {
      while (client_upload.available()) {
        char c = client_upload.read();
        if (c == '\n') {
          if (responseBody.length()==0) state=true;
          responseBody = "";
        } else if (c != '\r') {
            if (state) responseBody += String(c);
        }
      }
      if (responseBody.length()>0) break;
    }
    client_upload.stop();
    return "OK";
  } else {
    esp_camera_fb_return(fb);
    return "Connection Error";
  }
}

void handleTelegramMessage(int numNewMessages) {
  for (int i = 0; i < numNewMessages; i++) {
    String chat_id = String(bot.messages[i].chat_id);
    if (chat_id != SECRET_CHAT_ID) continue; // Security Check

    String text = bot.messages[i].text;
    String from_name = bot.messages[i].from_name;

    if (text == "/start") {
      bot.sendMessage(SECRET_CHAT_ID, "✅ <b>SUP3K Online!</b>\nSystem Ready.", "HTML");
    }
    else if (text == "/photo") {
      bot.sendMessage(SECRET_CHAT_ID, "📸 Capturing...", "");
      pendingPhotoRequest = true;
      useFlashForPhoto = false;
    }
    else if (text == "/flash") {
      digitalWrite(FLASH_LED_PIN, HIGH);
      isFlashActive = true;
      flashTimer = millis();
      bot.sendMessage(SECRET_CHAT_ID, "💡 Flash ON (1.5s)", "");
    }
    else if (text == "/buka") {
      bot.sendMessage(SECRET_CHAT_ID, "🔓 Door Unlocked", "");
      doorServo.write(90); // Unlock Position
      isDoorOpen = true;
      doorTimer = millis();
    }
    else if (text == "/tolak") {
      bot.sendMessage(SECRET_CHAT_ID, "⛔ Access Denied", "");
    }
  }
}

// ================= SETUP & LOOP =================

void setup() {
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0); // Disable brownout detector
  Serial.begin(115200);

  // Pin Config
  pinMode(FLASH_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  
  doorServo.attach(SERVO_PIN);
  doorServo.write(0); // Locked Position

  configCamera();
  connectWiFi();

  bot.sendMessage(SECRET_CHAT_ID, "🔄 TeleGuard System Rebooted", "");
}

void loop() {
  // 1. Hardware Button Handling (Debounce)
  int reading = digitalRead(BUTTON_PIN);
  if (reading != lastButtonState) lastDebounceTime = millis();
  
  if ((millis() - lastDebounceTime) > debounceDelay) {
    if (reading != currentButtonState) {
      currentButtonState = reading;
      
      // Trigger on Press (LOW)
      if (currentButtonState == LOW) {
        Serial.println("Doorbell Pressed!");
        bot.sendMessage(SECRET_CHAT_ID, "🔔 <b>Ding Dong! Guest Detected.</b>", "HTML");
        
        // Immediate Photo Capture
        String status = sendPhotoToTelegram(true); // Auto-flash on doorbell
        
        if (status == "OK") {
          // Send Action Keyboard
          String keyboardJson = "[[{ \"text\": \"✅ BUKA\", \"callback_data\": \"/buka\" }], [{ \"text\": \"⛔ TOLAK\", \"callback_data\": \"/tolak\" }]]";
          bot.sendMessageWithInlineKeyboard(SECRET_CHAT_ID, "Select Action:", "", keyboardJson);
        } else {
          bot.sendMessage(SECRET_CHAT_ID, "⚠ Camera Error: " + status, "");
        }
      }
    }
  }
  lastButtonState = reading;

  // 2. Handle Pending Photo Request (Non-blocking)
  if (pendingPhotoRequest) {
    sendPhotoToTelegram(useFlashForPhoto);
    pendingPhotoRequest = false;
  }

  // 3. Auto-Close Door (5 Seconds)
  if (isDoorOpen && (millis() - doorTimer >= 5000)) {
    doorServo.write(0); // Lock Position
    isDoorOpen = false;
    bot.sendMessage(SECRET_CHAT_ID, "🔒 Door Auto-Locked", "");
  }

  // 4. Auto-Off Flash (1.5 Seconds)
  if (isFlashActive && (millis() - flashTimer >= 1500)) {
    digitalWrite(FLASH_LED_PIN, LOW);
    isFlashActive = false;
  }

  // 5. Telegram Polling
  if (millis() > lastBotRun + botDelay) {
    int numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    while (numNewMessages) {
      handleTelegramMessage(numNewMessages);
      numNewMessages = bot.getUpdates(bot.last_message_received + 1);
    }
    lastBotRun = millis();
  }
}