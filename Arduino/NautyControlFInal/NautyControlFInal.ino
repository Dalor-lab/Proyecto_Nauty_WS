#include <WiFi.h>
#include <WiFiUdp.h>
#include <TFT_eSPI.h>
#include "nauty_images.h"  // Solo necesita 4 imágenes

// ============================================
// NAUTY - CONTROL OPTIMIZADO (DEBUG UDP)
// Versión con prints de comunicación UDP
// ============================================

// WiFi
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// IP y puertos
const char* nautyIP = "192.168.43.73";  // ← IP del Maestro
const int nautyPort = 9999;
const int localPort = 9998;

WiFiUDP udp;
TFT_eSPI tft = TFT_eSPI();

// Pines Joystick (ESP32 Dev Module 30 pines)
#define JOY1_VRY 34  // Motor - GPIO34 (Input Only, ADC)
#define JOY1_SW  32  // Cámara - GPIO32 (con pull-up)
#define JOY2_VRX 35  // Servo - GPIO35 (Input Only, ADC)

// Calibración
#define JOY1_Y_CENTER 2048
#define JOY2_X_CENTER 2048
#define DEADZONE 200

// Variables
float linear_vel = 0.0;
float angular_vel = 0.0;
bool camera_on = false;

// Telemetría
float gps_lat = 0.0;
float gps_lon = 0.0;
float gps_alt = 0.0;
float gps_speed = 0.0;
int gps_sats = 0;
int wifi_rssi = 0;

// Colores
#define COLOR_BG       0x0000
#define COLOR_HEADER   0x001F
#define COLOR_TEXT     0xFFFF
#define COLOR_ACCENT   0x07FF
#define COLOR_OK       0x07E0
#define COLOR_WARN     0xFFE0
#define COLOR_RED      0xF800

// Pantalla
#define SCREEN_WIDTH  320
#define SCREEN_HEIGHT 240
#define IMG_WIDTH  200
#define IMG_HEIGHT 150
#define IMG_X      10
#define IMG_Y      40
#define DATA_X     220
#define DATA_Y     10

// Timing
unsigned long lastCommandSent = 0;
unsigned long lastDisplayUpdate = 0;
unsigned long lastTelemetryReceived = 0;
const int commandInterval = 50;
const int displayInterval = 100;
const int telemetryTimeout = 2000;

int last_image_state = -1;
bool connected_to_nauty = false;

void setup() {
  Serial.begin(115200);
  delay(100);
  Serial.println("\n🚤 NAUTY - Control con Debug UDP");
  
  tft.init();
  tft.setRotation(3);
  tft.fillScreen(COLOR_BG);
  
  showSplashScreen();
  
  pinMode(JOY1_SW, INPUT_PULLUP);
  
  Serial.println("📊 Calibrando...");
  calibrateJoysticks();
  
  showConnectingScreen();
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    
    tft.fillRect(140, 120, 80, 20, COLOR_BG);
    tft.setCursor(140, 120);
    tft.setTextColor(COLOR_ACCENT);
    tft.setTextSize(2);
    for(int i = 0; i < (attempts % 4); i++) {
      tft.print(".");
    }
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi conectado!");
    Serial.print("📍 IP Control: ");
    Serial.println(WiFi.localIP());
    
    showConnectedScreen();
    delay(1500);
    
    udp.begin(localPort);
    Serial.print("📡 Escuchando respuestas en puerto: ");
    Serial.println(localPort);
    Serial.print("📤 Enviando comandos a: ");
    Serial.print(nautyIP);
    Serial.print(":");
    Serial.println(nautyPort);
    
    tft.fillScreen(COLOR_BG);
    drawInterface();
    
    Serial.println("✅ Control listo - Esperando comunicación...\n");
  } else {
    showErrorScreen();
    while(1) delay(1000);
  }
}

void loop() {
  readJoysticks();
  
  if (millis() - lastCommandSent > commandInterval) {
    sendCommands();
    lastCommandSent = millis();
  }
  
  receiveTelemetry();
  
  if (millis() - lastDisplayUpdate > displayInterval) {
    updateDisplay();
    lastDisplayUpdate = millis();
  }
  
  delay(5);
}

void calibrateJoysticks() {
  int joy1_y = analogRead(JOY1_VRY);  // GPIO34
  int joy2_x = analogRead(JOY2_VRX);  // GPIO35
  
  Serial.print("  GPIO34 (JOY1_Y): ");
  Serial.println(joy1_y);
  Serial.print("  GPIO35 (JOY2_X): ");
  Serial.println(joy2_x);
  Serial.println("✅ OK");
}

void readJoysticks() {
  int joy1_y = analogRead(JOY1_VRY);
  int joy2_x = analogRead(JOY2_VRX);
  
  // Motor
  float linear_raw = (float)(JOY1_Y_CENTER - joy1_y) / 2048.0;
  
  if (abs(joy1_y - JOY1_Y_CENTER) < DEADZONE) {
    linear_vel = 0.0;
  } else {
    linear_vel = constrain(linear_raw, -1.0, 1.0);
  }
  
  // Servo
  float angular_raw = (float)(joy2_x - JOY2_X_CENTER) / 2048.0;
  
  if (abs(joy2_x - JOY2_X_CENTER) < DEADZONE) {
    angular_vel = 0.0;
  } else {
    angular_vel = constrain(angular_raw, -1.0, 1.0);
  }
  
  // Botón
  static bool last_btn = HIGH;
  static unsigned long last_press = 0;
  bool btn = digitalRead(JOY1_SW);
  
  if (btn == LOW && last_btn == HIGH && (millis() - last_press > 300)) {
    camera_on = !camera_on;
    Serial.print("📷 Cámara: ");
    Serial.println(camera_on ? "ON" : "OFF");
    last_press = millis();
  }
  
  last_btn = btn;
  
  // Debug REDUCIDO - solo cada 2 segundos
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 2000) {
    Serial.printf("🎮 Joysticks: L=%.2f A=%.2f CAM=%s\n", 
                  linear_vel, angular_vel, 
                  camera_on ? "ON" : "OFF");
    lastDebug = millis();
  }
}

void sendCommands() {
  String cmd = String(linear_vel, 2) + "," + String(angular_vel, 2);
  
  udp.beginPacket(nautyIP, nautyPort);
  udp.print(cmd);
  int result = udp.endPacket();
  
  // Debug de envío UDP
  static unsigned long lastSendDebug = 0;
  static float last_lin = -999;
  static float last_ang = -999;
  
  // Solo imprimir cuando hay cambio o cada 2 segundos
  if ((abs(linear_vel - last_lin) > 0.01 || abs(angular_vel - last_ang) > 0.01) ||
      (millis() - lastSendDebug > 2000)) {
    
    Serial.print("📤 Enviando: ");
    Serial.print(cmd);
    Serial.print(" → ");
    Serial.print(nautyIP);
    Serial.print(":");
    Serial.print(nautyPort);
    Serial.print(" [");
    Serial.print(result == 1 ? "OK" : "FAIL");
    Serial.println("]");
    
    last_lin = linear_vel;
    last_ang = angular_vel;
    lastSendDebug = millis();
  }
}

void receiveTelemetry() {
  int packetSize = udp.parsePacket();
  
  if (packetSize) {
    char packet[255];
    int len = udp.read(packet, 255);
    
    if (len > 0) {
      packet[len] = '\0';
      String data = String(packet);
      
      // Debug de recepción
      static unsigned long lastRecvDebug = 0;
      if (millis() - lastRecvDebug > 2000) {
        Serial.print("📥 Telemetría recibida desde: ");
        Serial.print(udp.remoteIP());
        Serial.print(":");
        Serial.println(udp.remotePort());
        lastRecvDebug = millis();
      }
      
      if (data.startsWith("OK,")) {
        lastTelemetryReceived = millis();
        connected_to_nauty = true;
        
        // Parse: OK,lin,ang,lat,lon,alt,spd,sat,rssi
        int idx = 3;
        int comma;
        
        comma = data.indexOf(',', idx); idx = comma + 1; // Skip linear
        comma = data.indexOf(',', idx); idx = comma + 1; // Skip angular
        
        comma = data.indexOf(',', idx);
        gps_lat = data.substring(idx, comma).toFloat();
        idx = comma + 1;
        
        comma = data.indexOf(',', idx);
        gps_lon = data.substring(idx, comma).toFloat();
        idx = comma + 1;
        
        comma = data.indexOf(',', idx);
        gps_alt = data.substring(idx, comma).toFloat();
        idx = comma + 1;
        
        comma = data.indexOf(',', idx);
        gps_speed = data.substring(idx, comma).toFloat();
        idx = comma + 1;
        
        comma = data.indexOf(',', idx);
        gps_sats = data.substring(idx, comma).toInt();
        idx = comma + 1;
        
        wifi_rssi = data.substring(idx).toInt();
      }
    }
  }
  
  // Verificar timeout
  if (millis() - lastTelemetryReceived > telemetryTimeout) {
    if (connected_to_nauty) {
      Serial.println("⚠️  Pérdida de conexión con Nauty");
      connected_to_nauty = false;
    }
  }
}

void updateDisplay() {
  selectImage();
  updateTelemetry();
}

void selectImage() {
  int state;
  
  if (!connected_to_nauty) {
    state = 3;  // Sin conexión
  } else if (abs(linear_vel) < 0.05 && abs(angular_vel) < 0.05) {
    state = 0;  // Quieto
  } else if (linear_vel > 0.05) {
    state = 1;  // Adelante
  } else {
    state = 2;  // Reversa/girando
  }
  
  if (state != last_image_state) {
    drawImage(state);
    last_image_state = state;
  }
}

void drawImage(int state) {
  const uint16_t* img = nullptr;
  
  if (state == 0) {
    img = img_Off_All;          // Quieto
  } else if (state == 1) {
    img = img_On_Brushless;     // Motor adelante
  } else if (state == 2) {
    img = img_On_Servo;         // Servo/Reversa
  } else if (state == 3) {
    img = img_Off_All;          // Desconectado
  } else {
    img = img_On_All;           // Fallback
  }
  
  if (img != nullptr) {
    tft.pushImage(IMG_X, IMG_Y, IMG_WIDTH, IMG_HEIGHT, img);
  }
}

void updateTelemetry() {
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  
  int y = DATA_Y;
  
  // GPS
  tft.setCursor(DATA_X, y);
  tft.print("GPS: ");
  tft.print(gps_sats);
  tft.print(" sat  ");
  y += 15;
  
  tft.setCursor(DATA_X, y);
  tft.print("Spd:");
  tft.print(gps_speed, 1);
  tft.print("km/h  ");
  y += 15;
  
  // WiFi
  tft.setCursor(DATA_X, y);
  tft.print("WiFi:");
  tft.print(wifi_rssi);
  tft.print("dBm  ");
  y += 20;
  
  // Estado
  tft.setCursor(DATA_X, y);
  if (connected_to_nauty) {
    tft.setTextColor(COLOR_OK, COLOR_BG);
    tft.print("ONLINE ");
  } else {
    tft.setTextColor(COLOR_RED, COLOR_BG);
    tft.print("OFFLINE");
  }
  y += 20;
  
  // Comandos
  tft.setTextColor(COLOR_TEXT, COLOR_BG);
  tft.setCursor(DATA_X, y);
  tft.print("L:");
  tft.print(linear_vel, 2);
  tft.print("  ");
  y += 15;
  
  tft.setCursor(DATA_X, y);
  tft.print("A:");
  tft.print(angular_vel, 2);
  tft.print("  ");
}

void drawInterface() {
  tft.setTextSize(2);
  tft.setTextColor(COLOR_HEADER);
  tft.setCursor(10, 10);
  tft.print("NAUTY CONTROL");
  
  drawImage(0);
  updateTelemetry();
}

void showSplashScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_ACCENT);
  tft.setTextSize(3);
  tft.setCursor(40, 100);
  tft.print("NAUTY");
  delay(1000);
}

void showConnectingScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(40, 100);
  tft.print("Conectando WiFi");
}

void showConnectedScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_OK);
  tft.setTextSize(2);
  tft.setCursor(40, 100);
  tft.print("WiFi OK!");
}

void showErrorScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_RED);
  tft.setTextSize(2);
  tft.setCursor(40, 100);
  tft.print("Error WiFi");
}