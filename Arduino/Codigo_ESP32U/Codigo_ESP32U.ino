#include <WiFi.h>
#include <WiFiUdp.h>

// WiFi
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// PC IP y Puerto
const char* udpAddress = "192.168.43.171";
const int udpPort = 8888;

WiFiUDP udp;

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

void setup() {
  Serial.begin(115200);
  
  // Configurar pines
  pinMode(JOY1_SW, INPUT_PULLUP);
  pinMode(JOY2_SW, INPUT_PULLUP);
  
  // Conectar WiFi
  Serial.println("Conectando a WiFi...");
  WiFi.begin(ssid, password);
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  
  Serial.println("\n¡Conectado!");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
  
  udp.begin(udpPort);
}

void loop() {
  // Leer joysticks (0-4095)
  joy1_y = analogRead(JOY1_VRY);  // Adelante/Atrás
  joy2_x = analogRead(JOY2_VRX);  // Izquierda/Derecha
  
  // Convertir a velocidades (-1.0 a 1.0)
  // Centro = ~2048, rango muerto = 200
  linear_vel = map_joystick(joy1_y, true);   // true = invertir si es necesario
  angular_vel = map_joystick(joy2_x, false);
  
  // Aplicar zona muerta
  if (abs(linear_vel) < 0.1) linear_vel = 0.0;
  if (abs(angular_vel) < 0.1) angular_vel = 0.0;
  
  // Crear mensaje (formato: "linear,angular\n")
  String message = String(linear_vel, 2) + "," + String(angular_vel, 2);
  
  // Enviar por UDP
  udp.beginPacket(udpAddress, udpPort);
  udp.print(message);
  udp.endPacket();
  
  // Debug
  Serial.print("Enviado: ");
  Serial.println(message);
  
  delay(50);  // 20Hz
}

float map_joystick(int raw_value, bool invert) {
  // Centro en 2048, rango 0-4095
  float normalized = (raw_value - 2048.0) / 2048.0;
  
  // Invertir si es necesario
  if (invert) normalized = -normalized;
  
  // Limitar a -1.0 a 1.0
  if (normalized > 1.0) normalized = 1.0;
  if (normalized < -1.0) normalized = -1.0;
  
  return normalized;
}