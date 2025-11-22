#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>
#include <TinyGPS++.h>

// ============================================
// CONFIGURACIÓN WIFI
// ============================================
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// Puerto UDP para recibir comandos
const int udpPort = 9999;
WiFiUDP udp;

// ============================================
// HARDWARE - PINES
// ============================================
// Motor Brushless ESC (solo PWM, sin dirección)
#define MOTOR_PWM_PIN  12    // Señal PWM al ESC

// I2C0 para PCA9685 (Servo)
#define I2C0_SDA       21
#define I2C0_SCL       22

// I2C1 para ESP32-CAM
#define I2C1_SDA       25
#define I2C1_SCL       26
#define CAM_I2C_ADDR   0x30  // Dirección I2C de ESP32-CAM

// GPS UART2
#define GPS_RX         16    // RX2 - conecta a TX del GPS
#define GPS_TX         17    // TX2 - conecta a RX del GPS

// ============================================
// OBJETOS
// ============================================
Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver(0x40);
TinyGPSPlus gps;
TwoWire I2C_CAM = TwoWire(1);  // I2C1 para cámara

// ============================================
// CONFIGURACIÓN SERVO
// ============================================
#define SERVO_CHANNEL  0     // Canal PWM del servo en PCA9685
#define SERVO_MIN      150   // Pulso mínimo
#define SERVO_MAX      600   // Pulso máximo
#define SERVO_CENTER   375   // Centro

// ============================================
// CONFIGURACIÓN ESC
// ============================================
int motor_pwm_freq = 50;      // 50Hz para ESC
int motor_pwm_resolution = 16; // 16-bit

// Valores PWM para ESC (microsegundos)
#define ESC_STOP     3277   // 1000us - Neutro/Parado
#define ESC_MIN      2621   // 800us  - Reversa máxima
#define ESC_CENTER   3277   // 1000us - Neutro
#define ESC_MAX      6553   // 2000us - Adelante máximo

// ============================================
// VARIABLES DE CONTROL
// ============================================
float linear_vel = 0.0;      // Velocidad lineal (-1.0 a 1.0)
float angular_vel = 0.0;     // Velocidad angular (-1.0 a 1.0)

// GPS
float latitude = 0.0;
float longitude = 0.0;
float altitude = 0.0;
float speed_kmh = 0.0;
int satellites = 0;

// ============================================
// TELEMETRÍA
// ============================================
unsigned long lastTelemetry = 0;
unsigned long lastGPSRead = 0;
unsigned long lastCameraCheck = 0;
const int telemetryInterval = 200;    // 200ms
const int gpsReadInterval = 100;      // 100ms
const int cameraCheckInterval = 5000; // 5s

// ============================================
// SETUP
// ============================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n🚤 NAUTY - ESP32 MAESTRO Iniciando...");
  
  // ============================================
  // Inicializar GPS (UART2)
  // ============================================
  Serial2.begin(9600, SERIAL_8N1, GPS_RX, GPS_TX);
  Serial.println("✅ GPS inicializado en RX2/TX2");
  
  // ============================================
  // Inicializar I2C0 para PCA9685
  // ============================================
  Wire.begin(I2C0_SDA, I2C0_SCL);
  pca.begin();
  pca.setPWMFreq(50);  // 50Hz para servos
  delay(10);
  
  // Centrar servo
  setServoAngle(0);
  Serial.println("✅ PCA9685 inicializado - Servo centrado");
  
  // ============================================
  // Inicializar I2C1 para ESP32-CAM
  // ============================================
  I2C_CAM.begin(I2C1_SDA, I2C1_SCL, 100000);  // 100kHz
  Serial.println("✅ I2C1 inicializado para ESP32-CAM");
  
  // ============================================
  // Inicializar Motor ESC
  // ============================================
  pinMode(MOTOR_PWM_PIN, OUTPUT);
  ledcAttach(MOTOR_PWM_PIN, motor_pwm_freq, motor_pwm_resolution);
  ledcWrite(MOTOR_PWM_PIN, ESC_STOP);  // Neutro
  Serial.println("✅ ESC inicializado - Armando...");
  delay(2000);  // Esperar que ESC se arme
  Serial.println("✅ ESC armado");
  
  // ============================================
  // Conectar WiFi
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
    Serial.print("📍 IP: ");
    Serial.println(WiFi.localIP());
    
    // Iniciar UDP
    udp.begin(udpPort);
    Serial.print("📡 Escuchando en puerto: ");
    Serial.println(udpPort);
  } else {
    Serial.println("\n❌ Error: No se pudo conectar a WiFi");
  }
  
  // ============================================
  // Inicializar ESP32-CAM
  // ============================================
  delay(1000);
  sendCameraCommand(0x01);  // Comando: Iniciar streaming
  Serial.println("📷 Comando enviado a ESP32-CAM para iniciar streaming");
  
  Serial.println("\n🚤 NAUTY LISTO - Sistema operativo\n");
  printStatus();
}

// ============================================
// LOOP PRINCIPAL
// ============================================
void loop() {
  // Leer GPS
  if (millis() - lastGPSRead > gpsReadInterval) {
    readGPS();
    lastGPSRead = millis();
  }
  
  // Leer comandos UDP
  receiveCommands();
  
  // Aplicar comandos al hardware
  applyCommands();
  
  // Verificar cámara periódicamente
  if (millis() - lastCameraCheck > cameraCheckInterval) {
    checkCamera();
    lastCameraCheck = millis();
  }
  
  // Enviar telemetría
  if (millis() - lastTelemetry > telemetryInterval) {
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
    char incomingPacket[255];
    int len = udp.read(incomingPacket, 255);
    
    if (len > 0) {
      incomingPacket[len] = '\0';
      
      // Parse "linear,angular"
      String message = String(incomingPacket);
      int commaIndex = message.indexOf(',');
      
      if (commaIndex > 0) {
        linear_vel = message.substring(0, commaIndex).toFloat();
        angular_vel = message.substring(commaIndex + 1).toFloat();
        
        Serial.print("📥 Cmd: L=");
        Serial.print(linear_vel, 2);
        Serial.print(" A=");
        Serial.println(angular_vel, 2);
      }
    }
  }
}

// ============================================
// APLICAR COMANDOS AL HARDWARE
// ============================================
void applyCommands() {
  // Control del motor
  controlMotor(linear_vel);
  
  // Control del servo
  controlServo(angular_vel);
}

// ============================================
// CONTROL MOTOR ESC
// ============================================
void controlMotor(float vel) {
  // Limitar velocidad
  if (vel > 1.0) vel = 1.0;
  if (vel < -1.0) vel = -1.0;
  
  int pwm_value;
  
  if (abs(vel) < 0.05) {
    // Zona muerta - neutro
    pwm_value = ESC_CENTER;
  } else if (vel > 0) {
    // Adelante: mapear 0.0-1.0 a CENTER-MAX
    pwm_value = map((int)(vel * 100), 0, 100, ESC_CENTER, ESC_MAX);
  } else {
    // Reversa: mapear -1.0-0.0 a MIN-CENTER
    pwm_value = map((int)(-vel * 100), 0, 100, ESC_CENTER, ESC_MIN);
  }
  
  ledcWrite(MOTOR_PWM_PIN, pwm_value);
}

// ============================================
// CONTROL SERVO DIRECCIÓN
// ============================================
void controlServo(float angular) {
  // Limitar ángulo
  if (angular > 1.0) angular = 1.0;
  if (angular < -1.0) angular = -1.0;
  
  // Convertir a ángulo del servo (±45 grados)
  float angle = angular * 45.0;
  
  setServoAngle(angle);
}

// ============================================
// ESTABLECER ÁNGULO DEL SERVO
// ============================================
void setServoAngle(float angle) {
  // Convertir ángulo (-45 a +45) a pulso PWM
  int pulse = SERVO_CENTER + (int)(angle * (SERVO_MAX - SERVO_CENTER) / 45.0);
  
  // Limitar
  if (pulse < SERVO_MIN) pulse = SERVO_MIN;
  if (pulse > SERVO_MAX) pulse = SERVO_MAX;
  
  pca.setPWM(SERVO_CHANNEL, 0, pulse);
}

// ============================================
// COMUNICACIÓN CON ESP32-CAM (I2C)
// ============================================
void sendCameraCommand(uint8_t cmd) {
  I2C_CAM.beginTransmission(CAM_I2C_ADDR);
  I2C_CAM.write(cmd);
  uint8_t error = I2C_CAM.endTransmission();
  
  if (error == 0) {
    Serial.print("📷 Comando enviado a cámara: 0x");
    Serial.println(cmd, HEX);
  } else {
    Serial.print("❌ Error I2C cámara: ");
    Serial.println(error);
  }
}

void checkCamera() {
  I2C_CAM.beginTransmission(CAM_I2C_ADDR);
  uint8_t error = I2C_CAM.endTransmission();
  
  if (error == 0) {
    Serial.println("📷 Cámara OK");
  } else {
    Serial.println("⚠️  Cámara no responde");
  }
}

// ============================================
// ENVIAR TELEMETRÍA
// ============================================
void sendTelemetry() {
  // Crear mensaje de telemetría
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
  IPAddress remoteIP = udp.remoteIP();
  
  if (remoteIP != IPAddress(0, 0, 0, 0)) {
    udp.beginPacket(remoteIP, 9998);
    udp.print(telemetry);
    udp.endPacket();
  }
}

// ============================================
// IMPRIMIR STATUS
// ============================================
void printStatus() {
  Serial.println("═══════════════════════════════════════");
  Serial.println("           NAUTY - STATUS");
  Serial.println("═══════════════════════════════════════");
  Serial.print("WiFi: ");
  Serial.println(WiFi.localIP());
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
  setServoAngle(0);
  linear_vel = 0.0;
  angular_vel = 0.0;
  Serial.println("🛑 PARADA DE EMERGENCIA");
}