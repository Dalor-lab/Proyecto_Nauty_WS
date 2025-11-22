#include <WiFi.h>
#include <WiFiUdp.h>
#include <TFT_eSPI.h>

// ============================================
// NAUTY - CONTROL REMOTO INDEPENDIENTE
// ESP32U (Control) → UDP DIRECTO → ESP32-CAM (Robot)
// ============================================

// WiFi
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// ESP32-CAM IP y Puerto (comunicación directa)
const char* nautyIP = "192.168.43.200";  // IP del ESP32-CAM (Nauty)
const int nautyPort = 9999;               // Puerto donde escucha el robot

// Puerto local del control
const int localPort = 8888;               // Puerto local del ESP32U

WiFiUDP udp;
TFT_eSPI tft = TFT_eSPI();

// Pines Joystick
#define JOY1_VRX 34
#define JOY1_VRY 35
#define JOY1_SW  25
#define JOY2_VRX 32
#define JOY2_VRY 33
#define JOY2_SW  26

// Variables
int joy1_x, joy1_y;
int joy2_x, joy2_y;
float linear_vel = 0.0;
float angular_vel = 0.0;

// Colores
#define COLOR_BG       0x0000    // Negro
#define COLOR_HEADER   0x001F    // Azul oscuro
#define COLOR_TEXT     0xFFFF    // Blanco
#define COLOR_ACCENT   0x07FF    // Cyan
#define COLOR_OK       0x07E0    // Verde
#define COLOR_WARN     0xFFE0    // Amarillo

// Control de actualización de pantalla
unsigned long lastDisplayUpdate = 0;
const int displayUpdateInterval = 100;  // 10Hz

void setup() {
  Serial.begin(115200);
  
  // Inicializar pantalla TFT
  tft.init();
  tft.setRotation(3);  // Horizontal (ajusta según tu orientación)
  tft.fillScreen(COLOR_BG);
  
  // Pantalla de inicio
  showSplashScreen();
  
  // Configurar pines
  pinMode(JOY1_SW, INPUT_PULLUP);
  pinMode(JOY2_SW, INPUT_PULLUP);
  
  // Conectar WiFi
  showConnectingScreen();
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
    
    // Actualizar puntos en pantalla
    tft.fillRect(120, 140, 80, 20, COLOR_BG);
    tft.setCursor(120, 140);
    tft.setTextColor(COLOR_ACCENT);
    tft.setTextSize(2);
    for(int i = 0; i < (attempts % 4); i++) {
      tft.print(".");
    }
  }
  
  if(WiFi.status() == WL_CONNECTED) {
    Serial.println("\n¡Conectado!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    
    showConnectedScreen();
    delay(2000);
    
    udp.begin(localPort);  // Puerto local del control
    
    // Dibujar interfaz principal
    drawMainInterface();
  } else {
    showErrorScreen();
    while(1) delay(1000);
  }
}

void loop() {
  // Leer joysticks (0-4095)
  joy1_y = analogRead(JOY1_VRY);  // Adelante/Atrás
  joy2_x = analogRead(JOY2_VRX);  // Izquierda/Derecha
  
  // Convertir a velocidades (-1.0 a 1.0)
  linear_vel = map_joystick(joy1_y, true);
  angular_vel = map_joystick(joy2_x, false);
  
  // Aplicar zona muerta
  if (abs(linear_vel) < 0.1) linear_vel = 0.0;
  if (abs(angular_vel) < 0.1) angular_vel = 0.0;
  
  // Crear mensaje (formato: "linear,angular\n")
  String message = String(linear_vel, 2) + "," + String(angular_vel, 2);
  
  // Enviar por UDP directamente al ESP32-CAM (Nauty)
  udp.beginPacket(nautyIP, nautyPort);
  udp.print(message);
  udp.endPacket();
  
  // Debug
  Serial.print("Enviado: ");
  Serial.println(message);
  
  // Actualizar pantalla
  if(millis() - lastDisplayUpdate > displayUpdateInterval) {
    updateDisplay();
    lastDisplayUpdate = millis();
  }
  
  delay(50);  // 20Hz
}

float map_joystick(int raw_value, bool invert) {
  float normalized = (raw_value - 2048.0) / 2048.0;
  if (invert) normalized = -normalized;
  if (normalized > 1.0) normalized = 1.0;
  if (normalized < -1.0) normalized = -1.0;
  return normalized;
}

// ============== FUNCIONES DE PANTALLA ==============

void showSplashScreen() {
  tft.fillScreen(COLOR_HEADER);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(3);
  tft.setCursor(80, 60);
  tft.println("NAUTY");
  
  tft.setTextSize(2);
  tft.setCursor(40, 100);
  tft.setTextColor(COLOR_ACCENT);
  tft.println("Control Remoto");
  
  tft.setTextSize(1);
  tft.setCursor(80, 130);
  tft.setTextColor(COLOR_TEXT);
  tft.println("v1.0 - WiFi");
  
  delay(2000);
}

void showConnectingScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(40, 80);
  tft.println("Conectando WiFi");
  
  tft.setTextSize(1);
  tft.setCursor(60, 110);
  tft.setTextColor(COLOR_ACCENT);
  tft.println(ssid);
}

void showConnectedScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_OK);
  tft.setTextSize(2);
  tft.setCursor(50, 60);
  tft.println("CONECTADO!");
  
  tft.setTextSize(1);
  tft.setCursor(40, 100);
  tft.setTextColor(COLOR_TEXT);
  tft.print("IP: ");
  tft.setTextColor(COLOR_ACCENT);
  tft.println(WiFi.localIP());
  
  tft.setCursor(40, 120);
  tft.setTextColor(COLOR_TEXT);
  tft.print("Robot: ");
  tft.setTextColor(COLOR_ACCENT);
  tft.println(nautyIP);
}

void showErrorScreen() {
  tft.fillScreen(COLOR_BG);
  tft.setTextColor(COLOR_WARN);
  tft.setTextSize(2);
  tft.setCursor(80, 80);
  tft.println("ERROR");
  
  tft.setTextSize(1);
  tft.setCursor(40, 110);
  tft.setTextColor(COLOR_TEXT);
  tft.println("No se pudo conectar");
}

void drawMainInterface() {
  tft.fillScreen(COLOR_BG);
  
  // Header
  tft.fillRect(0, 0, 320, 30, COLOR_HEADER);
  tft.setTextColor(COLOR_TEXT);
  tft.setTextSize(2);
  tft.setCursor(80, 7);
  tft.println("NAUTY CONTROL");
  
  // WiFi status
  tft.drawCircle(300, 15, 8, COLOR_OK);
  tft.fillCircle(300, 15, 6, COLOR_OK);
  
  // Labels
  tft.setTextSize(1);
  tft.setTextColor(COLOR_ACCENT);
  
  tft.setCursor(10, 45);
  tft.println("LINEAR:");
  
  tft.setCursor(10, 95);
  tft.println("ANGULAR:");
  
  tft.setCursor(10, 145);
  tft.println("JOY1 (Y):");
  
  tft.setCursor(160, 145);
  tft.println("JOY2 (X):");
  
  // Dibujar barras vacías
  drawBar(10, 60, 140, 20, 0.0, COLOR_OK);
  drawBar(10, 110, 140, 20, 0.0, COLOR_ACCENT);
}

void updateDisplay() {
  // Actualizar valores de velocidad
  tft.setTextSize(2);
  
  // Linear velocity
  tft.fillRect(160, 45, 140, 20, COLOR_BG);
  tft.setCursor(160, 45);
  tft.setTextColor(COLOR_OK);
  tft.print(linear_vel, 2);
  drawBar(10, 60, 140, 20, linear_vel, COLOR_OK);
  
  // Angular velocity
  tft.fillRect(160, 95, 140, 20, COLOR_BG);
  tft.setCursor(160, 95);
  tft.setTextColor(COLOR_ACCENT);
  tft.print(angular_vel, 2);
  drawBar(10, 110, 140, 20, angular_vel, COLOR_ACCENT);
  
  // Raw joystick values
  tft.setTextSize(1);
  
  tft.fillRect(10, 160, 100, 15, COLOR_BG);
  tft.setCursor(10, 160);
  tft.setTextColor(COLOR_TEXT);
  tft.print(joy1_y);
  
  tft.fillRect(160, 160, 100, 15, COLOR_BG);
  tft.setCursor(160, 160);
  tft.print(joy2_x);
}

void drawBar(int x, int y, int w, int h, float value, uint16_t color) {
  // Dibujar borde
  tft.drawRect(x, y, w, h, COLOR_TEXT);
  
  // Limpiar interior
  tft.fillRect(x+1, y+1, w-2, h-2, COLOR_BG);
  
  // Dibujar barra (valor de -1.0 a 1.0)
  int center = x + w/2;
  int barWidth = (int)(abs(value) * (w/2 - 2));
  
  if(value > 0) {
    // Positivo (derecha)
    tft.fillRect(center, y+2, barWidth, h-4, color);
  } else if(value < 0) {
    // Negativo (izquierda)
    tft.fillRect(center - barWidth, y+2, barWidth, h-4, color);
  }
  
  // Línea central
  tft.drawFastVLine(center, y, h, COLOR_TEXT);
}
