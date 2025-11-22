#include <WiFi.h>
#include <WiFiUdp.h>
#include <TinyGPS++.h>

// ============================================
// NAUTY - ESP32 MAESTRO (SERVO 270° DIRECTO)
// Controla: Motor ESC, Servo 270° (directo), GPS
// Recibe: Comandos UDP del control
// Envía: Telemetría GPS al control
// ============================================

// WiFi
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// Puertos UDP
const int udpPortReceive = 9999;  // Recibir comandos
const int udpPortSend = 9998;     // Enviar telemetría

WiFiUDP udp;

// ============================================
// HARDWARE - PINES
// ============================================
// Motor Brushless ESC
#define MOTOR_PWM_PIN  12

// Servo 270° (directo, sin PCA9685)
#define SERVO_PIN      13

// GPS UART2
#define GPS_RX         16    // RX2
#define GPS_TX         17    // TX2

// ============================================
// OBJETOS
// ============================================
TinyGPSPlus gps;

// ============================================
// CONFIGURACIÓN SERVO 270°
// ============================================
int servo_pwm_freq = 50;
int servo_pwm_channel = 1;
int servo_pwm_resolution = 16;

// Valores PWM para servo 270° (50Hz, 16-bit)
// Servo 270° típicamente usa: 500us a 2500us
#define SERVO_MIN     1638   // 500us  - 0° (izquierda máxima)
#define SERVO_CENTER  4915   // 1500us - 135° (centro)
#define SERVO_MAX     8192   // 2500us - 270° (derecha máxima)

// ============================================
// CONFIGURACIÓN ESC
// ============================================
int motor_pwm_freq = 50;
int motor_pwm_resolution = 16;

// Valores PWM para ESC
#define ESC_STOP     3277   // 1000us - Neutro
#define ESC_MIN      2621   // 800us  - Reversa máxima
#define ESC_CENTER   3277   // 1000us - Neutro
#define ESC_MAX      6553   // 2000us - Adelante máximo

// ============================================
// VARIABLES DE CONTROL
// ============================================
float linear_vel = 0.0;      // -1.0 a 1.0
float angular_vel = 0.0;     // -1.0 a 1.0

// GPS
float latitude = 0.0;
float longitude = 0.0;
float altitude = 0.0;
float speed_kmh = 0.0;
int satellites = 0;

// Control remoto
IPAddress remoteIP;
uint16_t remotePort;
bool has_remote = false;

// ============================================
// TIMING
// ============================================
unsigned long lastTelemetry = 0;
unsigned long lastGPSRead = 0;
unsigned long lastCommandReceived = 0;
const int telemetryInterval = 200;      // 5Hz
const int gpsReadInterval = 100;        // 10Hz
const int commandTimeout = 1000;        // 1s sin comandos = parar

// ============================================
// SETUP
// ============================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n🚤 NAUTY - ESP32 MAESTRO (SERVO 270°)");
  
  // ============================================
  // GPS (UART2)
  // ============================================
  Serial2.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  Serial.println("✅ GPS inicializado en RX2/TX2");
  
  // ============================================
  // Servo 270° (directo, sin I2C)
  // ============================================
  ledcAttach(SERVO_PIN, servo_pwm_freq, servo_pwm_resolution);
  setServoAngle(135);  // Centrar servo en 135° (mitad de 270°)
  Serial.println("✅ Servo 270° inicializado en GPIO13");
  Serial.println("   → Centrado en 135° (mitad del rango)");
  
  // ============================================
  // Motor ESC
  // ============================================
  pinMode(MOTOR_PWM_PIN, OUTPUT);
  ledcAttach(MOTOR_PWM_PIN, motor_pwm_freq, motor_pwm_resolution);
  ledcWrite(MOTOR_PWM_PIN, ESC_STOP);
  Serial.println("✅ ESC inicializado - Armando...");
  delay(2000);
  Serial.println("✅ ESC armado");
  
  // ============================================
  // WiFi
  // ============================================
  Serial.print("📡 Conectando a WiFi: ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n✅ WiFi conectado!");
    Serial.print("📍 IP Nauty: ");
    Serial.println(WiFi.localIP());
    Serial.println("⚠️  IMPORTANTE: Usa esta IP en el control!");
    
    udp.begin(udpPortReceive);
    Serial.print("📡 Escuchando comandos en puerto: ");
    Serial.println(udpPortReceive);
  } else {
    Serial.println("\n❌ Error: No se pudo conectar a WiFi");
    Serial.println("⚠️  Continuando sin WiFi (solo GPS)");
  }
  
  Serial.println("\n🚤 NAUTY MAESTRO LISTO\n");
  printStatus();
}

// ============================================
// LOOP
// ============================================
void loop() {
  // Leer GPS
  if (millis() - lastGPSRead > gpsReadInterval) {
    readGPS();
    lastGPSRead = millis();
  }
  
  // Recibir comandos UDP
  receiveCommands();
  
  // Verificar timeout de comandos
  if (has_remote && (millis() - lastCommandReceived > commandTimeout)) {
    // Sin comandos por 1s = detener todo y centrar servo
    linear_vel = 0.0;
    angular_vel = 0.0;
    Serial.println("⚠️  Timeout de comandos - Deteniendo y centrando servo");
  }
  
  // Aplicar comandos al hardware
  applyCommands();
  
  // Enviar telemetría
  if (has_remote && (millis() - lastTelemetry > telemetryInterval)) {
    sendTelemetry();
    lastTelemetry = millis();
  }
}

// ============================================
// LEER GPS
// ============================================
void readGPS() {
  while (Serial2.available() > 0) {
    if (gps.encode(Serial2.read())) {
      if (gps.location.isValid()) {
        latitude = gps.location.lat();
        longitude = gps.location.lng();
      }
      if (gps.altitude.isValid()) {
        altitude = gps.altitude.meters();
      }
      if (gps.speed.isValid()) {
        speed_kmh = gps.speed.kmph();
      }
      if (gps.satellites.isValid()) {
        satellites = gps.satellites.value();
      }
    }
  }
}

// ============================================
// RECIBIR COMANDOS UDP
// ============================================
void receiveCommands() {
  int packetSize = udp.parsePacket();
  
  if (packetSize) {
    char packet[255];
    int len = udp.read(packet, 255);
    
    if (len > 0) {
      packet[len] = '\0';
      
      // Guardar IP y puerto del remitente
      remoteIP = udp.remoteIP();
      remotePort = udp.remotePort();
      has_remote = true;
      lastCommandReceived = millis();
      
      // Parse "linear,angular"
      String message = String(packet);
      int commaIndex = message.indexOf(',');
      
      if (commaIndex > 0) {
        linear_vel = message.substring(0, commaIndex).toFloat();
        angular_vel = message.substring(commaIndex + 1).toFloat();
        
        // Debug
        static unsigned long lastDebug = 0;
        if (millis() - lastDebug > 500) {
          Serial.printf("📥 Cmd: L=%.2f A=%.2f\n", linear_vel, angular_vel);
          lastDebug = millis();
        }
      }
    }
  }
}

// ============================================
// APLICAR COMANDOS AL HARDWARE
// ============================================
void applyCommands() {
  controlMotor(linear_vel);
  controlServo(angular_vel);
}

// ============================================
// CONTROL MOTOR ESC
// ============================================
void controlMotor(float vel) {
  // Limitar
  if (vel > 1.0) vel = 1.0;
  if (vel < -1.0) vel = -1.0;
  
  int pwm_value;
  
  if (abs(vel) < 0.05) {
    // Zona muerta
    pwm_value = ESC_CENTER;
  } else if (vel > 0) {
    // Adelante
    pwm_value = map((int)(vel * 100), 0, 100, ESC_CENTER, ESC_MAX);
  } else {
    // Reversa
    pwm_value = map((int)(-vel * 100), 0, 100, ESC_CENTER, ESC_MIN);
  }
  
  ledcWrite(MOTOR_PWM_PIN, pwm_value);
  
  // Debug motor
  static unsigned long lastMotorDebug = 0;
  static int last_pwm = -1;
  
  if (millis() - lastMotorDebug > 500 && pwm_value != last_pwm) {
    Serial.printf("🚀 Motor: vel=%.2f → PWM=%d (%.1fus)\n", 
                  vel, pwm_value, (float)pwm_value / 65535.0 * 20000.0);
    last_pwm = pwm_value;
    lastMotorDebug = millis();
  }
}

// ============================================
// CONTROL SERVO 270°
// ============================================
void controlServo(float angular) {
  // Limitar
  if (angular > 1.0) angular = 1.0;
  if (angular < -1.0) angular = -1.0;
  
  // Mapear angular_vel (-1.0 a +1.0) a ángulo (0° a 270°)
  // angular = -1.0 → 0° (izquierda máxima)
  // angular = 0.0  → 135° (centro)
  // angular = +1.0 → 270° (derecha máxima)
  float angle = 135.0 + (angular * 135.0);
  
  setServoAngle(angle);
}

// ============================================
// ESTABLECER ÁNGULO SERVO 270°
// ============================================
void setServoAngle(float angle) {
  // Limitar ángulo al rango del servo 270°
  if (angle > 270) angle = 270;
  if (angle < 0) angle = 0;
  
  // Mapear ángulo (0-270°) a PWM (SERVO_MIN a SERVO_MAX)
  // 0° → 500us (PWM 1638)
  // 135° → 1500us (PWM 4915)
  // 270° → 2500us (PWM 8192)
  int pwm_value = map((int)(angle * 10), 0, 2700, SERVO_MIN, SERVO_MAX);
  
  // Aplicar PWM
  ledcWrite(SERVO_PIN, pwm_value);
  
  // Debug servo
  static unsigned long lastServoDebug = 0;
  static int last_angle = -1;
  
  if (millis() - lastServoDebug > 500 && (int)angle != last_angle) {
    Serial.printf("🎛️  Servo: ang=%.1f° → PWM=%d (%.1fus)\n", 
                  angle, pwm_value, (float)pwm_value / 65535.0 * 20000.0);
    last_angle = (int)angle;
    lastServoDebug = millis();
  }
}

// ============================================
// ENVIAR TELEMETRÍA
// ============================================
void sendTelemetry() {
  if (!has_remote) return;
  
  // Formato: "OK,linear,angular,lat,lon,alt,speed,sats,rssi"
  String telemetry = "OK,";
  telemetry += String(linear_vel, 2) + ",";
  telemetry += String(angular_vel, 2) + ",";
  telemetry += String(latitude, 6) + ",";
  telemetry += String(longitude, 6) + ",";
  telemetry += String(altitude, 1) + ",";
  telemetry += String(speed_kmh, 1) + ",";
  telemetry += String(satellites) + ",";
  telemetry += String(WiFi.RSSI());
  
  // Enviar de vuelta al control
  udp.beginPacket(remoteIP, udpPortSend);
  udp.print(telemetry);
  udp.endPacket();
  
  // Debug
  static unsigned long lastTelDebug = 0;
  if (millis() - lastTelDebug > 2000) {
    Serial.printf("📤 Telemetría a %s:%d\n", 
                  remoteIP.toString().c_str(), remotePort);
    lastTelDebug = millis();
  }
}

// ============================================
// IMPRIMIR STATUS
// ============================================
void printStatus() {
  Serial.println("═══════════════════════════════════════");
  Serial.println("           NAUTY - STATUS");
  Serial.println("═══════════════════════════════════════");
  Serial.print("WiFi IP: ");
  Serial.println(WiFi.localIP());
  Serial.print("Motor ESC: ");
  Serial.println("✅ GPIO12");
  Serial.print("Servo 270°: ");
  Serial.println("✅ GPIO13 (directo)");
  Serial.println("   Rango: 0° a 270°");
  Serial.println("   Centro: 135°");
  Serial.print("GPS Satélites: ");
  Serial.println(satellites);
  Serial.print("Posición: ");
  Serial.print(latitude, 6);
  Serial.print(", ");
  Serial.println(longitude, 6);
  Serial.print("Velocidad: ");
  Serial.print(speed_kmh, 1);
  Serial.println(" km/h");
  Serial.println("═══════════════════════════════════════\n");
}

// ============================================
// PARADA DE EMERGENCIA
// ============================================
void emergencyStop() {
  ledcWrite(MOTOR_PWM_PIN, ESC_STOP);
  setServoAngle(135);  // Centrar servo en 135°
  linear_vel = 0.0;
  angular_vel = 0.0;
  Serial.println("🛑 PARADA DE EMERGENCIA - Servo centrado");
}