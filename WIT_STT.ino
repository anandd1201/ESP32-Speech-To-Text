#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <driver/i2s.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// OLED Configuration
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 32
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);

// WiFi + Wit.ai
const char* ssid = "Semicon ACT";
const char* password = "cracksen1605";
const char* service_access_token = "K7JD47VIBQLN47HNPJQHUIQUPWMXFO4I"; 

// I2S Pins
#define I2S_WS 25
#define I2S_SD 33
#define I2S_SCK 26
#define BUTTON_PIN 4 

#define SAMPLE_RATE 16000
#define I2S_PORT I2S_NUM_0
#define BUFFER_SIZE 1024
int16_t buffer[BUFFER_SIZE];

void updateDisplay(String message) {
  display.clearDisplay();
  display.setCursor(0, 0);
  display.println(message);
  display.display();
}

void setupI2S() {
  i2s_config_t config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = SAMPLE_RATE,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_RIGHT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = 0,
    .dma_buf_count = 8,
    .dma_buf_len = 512,
    .use_apll = false
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = -1,
    .data_in_num = I2S_SD
  };
  i2s_driver_install(I2S_PORT, &config, 0, NULL);
  i2s_set_pin(I2S_PORT, &pin_config);
}

void sendAudioToWit() {
  WiFiClientSecure client;
  client.setInsecure();

  if (!client.connect("api.wit.ai", 443)) {
    updateDisplay("Conn Failed");
    return;
  }

  String header = "POST /speech?v=20230215 HTTP/1.1\r\n"
                  "Host: api.wit.ai\r\n"
                  "Authorization: Bearer " + String(service_access_token) + "\r\n"
                  "Content-Type: audio/raw;encoding=signed-integer;bits=16;rate=16000;endian=little\r\n"
                  "Transfer-Encoding: chunked\r\n"
                  "Connection: close\r\n\r\n";
  client.print(header);

  updateDisplay("Listening...");
  size_t bytes_read;
  while (digitalRead(BUTTON_PIN) == LOW) {
    i2s_read(I2S_PORT, buffer, sizeof(buffer), &bytes_read, portMAX_DELAY);
    if (bytes_read > 0) {
      client.printf("%X\r\n", bytes_read);
      client.write((uint8_t*)buffer, bytes_read);
      client.print("\r\n");
    }
  }

  client.print("0\r\n\r\n");
  updateDisplay("Processing...");

  String finalResult = "";

  while (client.connected() || client.available()) {
    if (client.available()) {
      String line = client.readStringUntil('\n');
      
      // Look for the "text" key. 
      // Wit.ai sends partials first, then the full text last.
      // We keep updating finalResult so it holds the VERY last one received.
      int textIndex = line.indexOf("\"text\": \"");
      if (textIndex != -1) {
        int start = textIndex + 9;
        int end = line.indexOf("\"", start);
        finalResult = line.substring(start, end);
      }
    }
  }
  client.stop();

  if (finalResult != "") {
    updateDisplay(finalResult);
    Serial.println("Final: " + finalResult);
  } else {
    updateDisplay("No speech detected");
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON_PIN, INPUT_PULLUP);

  // Initialize OLED
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { 
    Serial.println(F("SSD1306 allocation failed"));
    for(;;);
  }
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(WHITE);
  updateDisplay("Connecting...");

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) { delay(500); }
  
  setupI2S();
  updateDisplay("Ready.");
}

void loop() {
  if (digitalRead(BUTTON_PIN) == LOW) {
    sendAudioToWit();
    while(digitalRead(BUTTON_PIN) == LOW) delay(10);
    delay(200); 
  }
}