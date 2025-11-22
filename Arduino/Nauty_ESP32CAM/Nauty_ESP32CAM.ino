#include <WiFi.h>
#include <WiFiUdp.h>
#include <Wire.h>
#include <Adafruit_PWMServoDriver.h>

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
// Motor Brushless + ESC
#define MOTOR_PWM_PIN  12    // Señal PWM al ESC
#define MOTOR_DIR_PIN  4     // Cambio de dirección

// I2C para PCA9685
#define SDA_PIN        15
#define SCL_PIN        14

// ============================================
// PCA9685 - CONTROL DE SERVOS
// ============================================
Adafruit_PWMServoDriver pca = Adafruit_PWMServoDriver();

// Configuración del servo de dirección
#define SERVO_CHANNEL  0     // Canal PWM del servo en PCA9685
#define SERVO_MIN      150   // Pulso mínimo (ajustar según tu servo)
#define SERVO_MAX      600   // Pulso máximo (ajustar según tu servo)
#define SERVO_CENTER   375   // Centro (ajustar para que esté recto)

// ============================================
// VARIABLES DE CONTROL
// ============================================
float linear_vel = 0.0;      // Velocidad lineal (-1.0 a 1.0)
float angular_vel = 0.0;     // Velocidad angular (-1.0 a 1.0)

// PWM del motor
int motor_pwm_freq = 50;      // 50Hz para ESC estándar
int motor_pwm_resolution = 16; // 16-bit (0-65535)

// Valores PWM para ESC (microsegundos)
// A 50Hz con 16-bit: 65535 = 20ms
// 1000us (parado) = 3277
// 1500us (50%)    = 4915
// 2000us (100%)   = 6553
#define ESC_STOP     3277   // 1000us - Motor parado
#define ESC_MIN      3277   // 1000us - Mínimo
#define ESC_MAX      6553   // 2000us - Máximo

// ============================================
// TELEMETRÍA
// ============================================
unsigned long lastTelemetry = 0;
const int telemetryInterval = 100;  // Enviar telemetría cada 100ms

// ============================================
// SETUP
// ============================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n🚤 NAUTY - ESP32-CAM Iniciando...");
  
  // Configurar pines
  pinMode(MOTOR_PWM_PIN, OUTPUT);
  pinMode(MOTOR_DIR_PIN, OUTPUT);
  digitalWrite(MOTOR_DIR_PIN, LOW);  // Dirección inicial: adelante
  
  // Inicializar I2C
  Wire.begin(SDA_PIN, SCL_PIN);
  
  // Inicializar PCA9685
  pca.begin();
  pca.setPWMFreq(50);  // 50Hz para servos estándar
  delay(10);
  
  // Centrar servo
  setServoAngle(0);
  Serial.println("✅ Servo centrado");
  
  // Configurar PWM para motor (ESP32 Core 3.x)
  ledcAttach(MOTOR_PWM_PIN, motor_pwm_freq, motor_pwm_resolution);
  ledcWrite(MOTOR_PWM_PIN, ESC_STOP);  // Motor parado (1000us)
  Serial.println("✅ Motor inicializado - Armando ESC...");
  delay(2000);  // Esperar que ESC se arme
  Serial.println("✅ ESC armado");
  
  // Conectar WiFi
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
    Serial.println("\n✅ Conectado!");
    Serial.print("📍 IP: ");
    Serial.println(WiFi.localIP());
    
    // Iniciar UDP
    udp.begin(udpPort);
    Serial.print("📡 Escuchando en puerto: ");
    Serial.println(udpPort);
  } else {
    Serial.println("\n❌ Error: No se pudo conectar a WiFi");
    while(1) {
      digitalWrite(MOTOR_DIR_PIN, !digitalRead(MOTOR_DIR_PIN));
      delay(500);
    }
  }
  
  Serial.println("🚤 NAUTY LISTO - Esperando comandos...\n");
}

// ============================================
// LOOP PRINCIPAL
// ============================================
void loop() {
  // Leer comandos UDP
  receiveCommands();
  
  // Aplicar comandos al hardware
  applyCommands();
  
  // Enviar telemetría
  if (millis() - lastTelemetry > telemetryInterval) {
    sendTelemetry();
    lastTelemetry = millis();
  }
}

// ============================================
// RECIBIR COMANDOS POR UDP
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
  // 1. Control del Motor Brushless
  controlMotor(linear_vel);
  
  // 2. Control del Servo de Dirección
  controlServo(angular_vel);
}

// ============================================
// CONTROL MOTOR BRUSHLESS
// ============================================
void controlMotor(float vel) {
  // Limitar velocidad
  if (vel > 1.0) vel = 1.0;
  if (vel < -1.0) vel = -1.0;
  
  // Determinar dirección
  if (vel >= 0) {
    digitalWrite(MOTOR_DIR_PIN, LOW);   // Adelante
  } else {
    digitalWrite(MOTOR_DIR_PIN, HIGH);  // Atrás
    vel = -vel;  // Convertir a positivo
  }
  
  // Convertir velocidad (0.0-1.0) a PWM (ESC_MIN a ESC_MAX)
  // vel = 0.0 → ESC_STOP (parado)
  // vel = 1.0 → ESC_MAX (máxima velocidad)
  int pwm_value;
  
  if (vel < 0.05) {
    // Zona muerta - motor parado
    pwm_value = ESC_STOP;
  } else {
    // Mapear velocidad a rango PWM
    pwm_value = map((int)(vel * 100), 0, 100, ESC_MIN, ESC_MAX);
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
  
  // Convertir a ángulo del servo
  // angular = -1.0 → máximo izquierda
  // angular =  0.0 → centro
  // angular =  1.0 → máximo derecha
  
  // Mapear a rango del servo (ajustar según necesites)
  float angle = angular * 45.0;  // ±45 grados
  
  setServoAngle(angle);
}

// ============================================
// ESTABLECER ÁNGULO DEL SERVO
// ============================================
void setServoAngle(float angle) {
  // Convertir ángulo (-45 a +45) a pulso PWM
  // Centro: SERVO_CENTER
  // Rango: SERVO_MIN a SERVO_MAX
  
  int pulse = SERVO_CENTER + (int)(angle * (SERVO_MAX - SERVO_CENTER) / 45.0);
  
  // Limitar
  if (pulse < SERVO_MIN) pulse = SERVO_MIN;
  if (pulse > SERVO_MAX) pulse = SERVO_MAX;
  
  pca.setPWM(SERVO_CHANNEL, 0, pulse);
}

// ============================================
// ENVIAR TELEMETRÍA
// ============================================
void sendTelemetry() {
  // Crear mensaje de telemetría
  String telemetry = "OK,";
  telemetry += String(linear_vel, 2);
  telemetry += ",";
  telemetry += String(angular_vel, 2);
  telemetry += ",";
  telemetry += String(WiFi.RSSI());  // Señal WiFi
  
  // Enviar de vuelta al PC
  // El PC debe estar escuchando en puerto 9998
  IPAddress remoteIP = udp.remoteIP();
  
  if (remoteIP != IPAddress(0, 0, 0, 0)) {
    udp.beginPacket(remoteIP, 9998);
    udp.print(telemetry);
    udp.endPacket();
  }
}

// ============================================
// FUNCIONES DE EMERGENCIA
// ============================================
void emergencyStop() {
  ledcWrite(MOTOR_PWM_PIN, ESC_STOP);
  setServoAngle(0);
  linear_vel = 0.0;
  angular_vel = 0.0;
  Serial.println("🛑 PARADA DE EMERGENCIA");
}
