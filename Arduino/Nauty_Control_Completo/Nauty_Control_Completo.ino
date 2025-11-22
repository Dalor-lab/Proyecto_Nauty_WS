#include <WiFi.h>
#include <WiFiUdp.h>
#include <TFT_eSPI.h>
#include "nauty_images.h"  // Solo necesita 4 imágenes

// ============================================
// NAUTY - CONTROL OPTIMIZADO (4 IMÁGENES)
// Versión reducida que SÍ cabe en memoria
// ============================================

// WiFi
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// IP y puertos
const char* nautyIP = "192.168.43.73";  // ← CAMBIAR por IP del Maestro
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
  Serial.println("\n🚤 NAUTY - Control Optimizado");
  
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
    Serial.print("📍 IP: ");
    Serial.println(WiFi.localIP());
    
    showConnectedScreen();
    delay(1500);
    
    udp.begin(localPort);
    Serial.print("📡 Puerto: ");
    Serial.println(localPort);
    
    tft.fillScreen(COLOR_BG);
    drawInterface();
    
    Serial.println("✅ Listo");
  } else {
    showErrorScreen();
    while(1) delay(1000);
  }
}

void loop() {
  // DIAGNÓSTICO - VER VALORES RAW
  int raw1 = analogRead(34);  // JOY1 VRY
  int raw2 = analogRead(35);  // JOY2 VRX
  Serial.printf("RAW: JOY1(34)=%d JOY2(35)=%d\n", raw1, raw2);
  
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
  
  // Debug
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 1000) {
    Serial.printf("🎮 GPIO34=%d→L=%.2f GPIO35=%d→A=%.2f CAM=%s\n", 
                  joy1_y, linear_vel, joy2_x, angular_vel, 
                  camera_on ? "ON" : "OFF");
    lastDebug = millis();
  }
}

void sendCommands() {
  String cmd = String(linear_vel, 2) + "," + String(angular_vel, 2);
  
  udp.beginPacket(nautyIP, nautyPort);
  udp.print(cmd);
  udp.endPacket();
}

void receiveTelemetry() {
  int packetSize = udp.parsePacket();
  
  if (packetSize) {
    char packet[255];
    int len = udp.read(packet, 255);
    
    if (len > 0) {
      packet[len] = '\0';
      String data = String(packet);
      
      if (data.startsWith("OK,")) {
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
        
        lastTelemetryReceived = millis();
        connected_to_nauty = true;
      }
    }
  }
  
  if (millis() - lastTelemetryReceived > telemetryTimeout) {
    connected_to_nauty = false;
  }
}

void updateDisplay() {
  int state = getImageState();
  
  if (state != last_image_state) {
    drawImage(state);
    last_image_state = state;
  }
  
  drawData();
  drawConnectionStatus();
}

int getImageState() {
  int state = 0;
  if (abs(linear_vel) > 0.05) state |= 0x01;
  if (abs(angular_vel) > 0.05) state |= 0x02;
  if (camera_on) state |= 0x04;
  return state;
}

void drawImage(int state) {
  const uint16_t* img = nullptr;
  String name = "";
  
  // SOLO 4 IMÁGENES:
  // 0 = Off_All
  // 1 = On_Brushless  (motor ON)
  // 2 = On_Servo      (servo ON)
  // 3+ = On_All       (cualquier combinación)
  
  if (state == 0) {
    img = img_Off_All;
    name = "Off";
  } else if (state == 1) {
    img = img_On_Brushless;
    name = "Motor";
  } else if (state == 2) {
    img = img_On_Servo;
    name = "Servo";
  } else {
    img = img_On_All;
    name = "Active";
  }
  
  if (img != nullptr) {
    tft.pushImage(IMG_X, IMG_Y, IMG_WIDTH, IMG_HEIGHT, img);
    tft.drawRect(IMG_X-1, IMG_Y-1, IMG_WIDTH+2, IMG_HEIGHT+2, COLOR_TEXT);
    
    Serial.print("🖼️  ");
    Serial.println(name);
  }
}

void showSplashScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_ACCENT);
  tft.setTextSize(4);
  tft.setCursor(70, 90);
  tft.println("NAUTY");
  tft.setTextSize(2);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(80, 140);
  tft.println("Control");
  delay(2000);
}

void showConnectingScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_ACCENT);
  tft.setTextSize(2);
  tft.setCursor(60, 100);
  tft.println("Conectando...");
  tft.setCursor(140, 120);
}

void showConnectedScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_OK);
  tft.setTextSize(3);
  tft.setCursor(60, 100);
  tft.println("CONECTADO!");
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(80, 140);
  tft.print("IP: ");
  tft.println(WiFi.localIP());
}

void showErrorScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_RED);
  tft.setTextSize(3);
  tft.setCursor(80, 100);
  tft.println("ERROR");
  tft.setTextSize(2);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(40, 140);
  tft.println("Sin WiFi");
}

void drawInterface() {
  tft.setTextColor(COLOR_HEADER);
  tft.setTextSize(2);
  tft.setCursor(10, 10);
  tft.println("NAUTY CONTROL");
  
  tft.drawRect(IMG_X-1, IMG_Y-1, IMG_WIDTH+2, IMG_HEIGHT+2, COLOR_TEXT);
  tft.drawFastVLine(DATA_X-5, 0, SCREEN_HEIGHT, COLOR_TEXT);
  
  tft.setTextSize(1);
  tft.setTextColor(COLOR_ACCENT);
  
  int y = DATA_Y + 20;
  tft.setCursor(DATA_X, y);      tft.println("MOTOR:");
  tft.setCursor(DATA_X, y+25);   tft.println("SERVO:");
  tft.setCursor(DATA_X, y+50);   tft.println("CAMERA:");
  tft.setCursor(DATA_X, y+75);   tft.println("GPS:");
  tft.setCursor(DATA_X, y+100);  tft.println("POS:");
  tft.setCursor(DATA_X, y+145);  tft.println("ALT:");
  tft.setCursor(DATA_X, y+165);  tft.println("SPD:");
  tft.setCursor(DATA_X, y+185);  tft.println("RSSI:");
}

void drawData() {
  int y = DATA_Y + 20;
  int x = DATA_X;
  
  tft.fillRect(x, y+10, 90, 195, COLOR_BG);
  tft.setTextSize(1);
  
  // Motor
  y += 10;
  float motor_pct = linear_vel * 100.0;
  tft.setTextColor(abs(motor_pct) > 5 ? COLOR_OK : COLOR_TEXT);
  tft.setCursor(x, y);
  tft.printf("%+6.1f%%", motor_pct);
  
  int bar_w = map(abs(motor_pct), 0, 100, 0, 40);
  uint16_t bar_c = motor_pct > 0 ? COLOR_OK : COLOR_RED;
  tft.fillRect(x + 50, y + 2, bar_w, 4, bar_c);
  
  // Servo
  y += 25;
  float servo_ang = angular_vel * 45.0;
  String dir = "CENT";
  if (servo_ang < -5) dir = "IZQ";
  else if (servo_ang > 5) dir = "DER";
  
  tft.setTextColor(abs(servo_ang) > 5 ? COLOR_ACCENT : COLOR_TEXT);
  tft.setCursor(x, y);
  tft.printf("%-4s%+3.0f", dir.c_str(), servo_ang);
  tft.print((char)247);
  
  // Cámara
  y += 25;
  tft.setTextColor(camera_on ? COLOR_OK : COLOR_RED);
  tft.setCursor(x, y);
  tft.print(camera_on ? "ON " : "OFF");
  
  // GPS
  y += 25;
  tft.setTextColor(gps_sats >= 4 ? COLOR_OK : COLOR_WARN);
  tft.setCursor(x, y);
  tft.printf("%d sats", gps_sats);
  
  // Posición
  y += 25;
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(x, y);
  if (gps_lat != 0.0) {
    tft.printf("%.4f", gps_lat);
  } else {
    tft.print("---.----");
  }
  
  y += 10;
  tft.setCursor(x, y);
  if (gps_lon != 0.0) {
    tft.printf("%.4f", gps_lon);
  } else {
    tft.print("---.----");
  }
  
  // Altitud
  y += 35;
  tft.setCursor(x, y);
  if (gps_alt != 0.0) {
    tft.printf("%.0fm", gps_alt);
  } else {
    tft.print("---m");
  }
  
  // Velocidad
  y += 20;
  tft.setCursor(x, y);
  tft.printf("%.1fkm/h", gps_speed);
  
  // RSSI
  y += 20;
  uint16_t rssi_color = COLOR_TEXT;
  if (wifi_rssi > -60) rssi_color = COLOR_OK;
  else if (wifi_rssi > -75) rssi_color = COLOR_WARN;
  else rssi_color = COLOR_RED;
  
  tft.setTextColor(rssi_color);
  tft.setCursor(x, y);
  tft.printf("%ddBm", wifi_rssi);
}

void drawConnectionStatus() {
  int x = SCREEN_WIDTH - 15;
  int y = 5;
  
  if (connected_to_nauty) {
    tft.fillCircle(x, y, 5, COLOR_OK);
  } else {
    tft.fillCircle(x, y, 5, COLOR_RED);
  }
}