#include <TFT_eSPI.h>
#include "nauty_images.h"

// ============================================
// NAUTY - CONTROL VISUAL TEST (SIN WIFI)
// Prueba de disposición de pantalla
// ============================================

TFT_eSPI tft = TFT_eSPI();

// Pines Joystick
#define JOY1_VRX 34  // Brushless (vertical)
#define JOY1_VRY 35
#define JOY1_SW  25
#define JOY2_VRX 32  // Servo (horizontal)
#define JOY2_VRY 33
#define JOY2_SW  26

// Variables de estado
float brushless_power = 0.0;   // 0-100%
float servo_angle = 0.0;       // -45 a +45 grados
bool camera_on = false;        // Simulado con botón joystick

// Variables simuladas GPS (para prueba)
float gps_lat = 6.248456;
float gps_lon = -75.581234;
float gps_alt = 1035.2;
float gps_speed = 12.5;
int gps_sats = 8;

// Colores
#define COLOR_BG       0x0000    // Negro
#define COLOR_TEXT     0xFFFF    // Blanco
#define COLOR_ACCENT   0x07FF    // Cyan
#define COLOR_OK       0x07E0    // Verde
#define COLOR_WARN     0xFFE0    // Amarillo
#define COLOR_RED      0xF800    // Rojo

// Dimensiones pantalla (rotación 1: 240x320)
#define SCREEN_WIDTH  240
#define SCREEN_HEIGHT 320

// Área de imagen
#define IMG_WIDTH  200
#define IMG_HEIGHT 150
#define IMG_X      20   // Centrado: (240-200)/2
#define IMG_Y      10   // Margen superior

// Área de datos
#define DATA_Y     170  // Debajo de la imagen

// Control de actualización
unsigned long lastUpdate = 0;
const int updateInterval = 100;  // 100ms

// Estado anterior para detectar cambios
int last_image_state = -1;

// ============================================
// PLACEHOLDERS PARA IMÁGENES
// Aquí irán tus imágenes convertidas
// ============================================

// IMPORTANTE: Convierte tus PNG a arrays usando:
// https://javl.github.io/image2cpp/
// Formato: RGB565, 200x150 pixels

// Ejemplo de estructura (reemplaza con tus arrays reales):
// const uint16_t img_Off_All[30000] PROGMEM = { /* datos */ };
// const uint16_t img_On_Brushless[30000] PROGMEM = { /* datos */ };
// etc...

// Por ahora, usaremos rectángulos de colores para visualizar

// ============================================
// SETUP
// ============================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n🚤 NAUTY - Visual Test");
  
  // Inicializar pantalla
  tft.init();
  tft.setRotation(1);  // 240x320 vertical
  tft.fillScreen(COLOR_BG);
  
  // Configurar joysticks
  pinMode(JOY1_SW, INPUT_PULLUP);
  pinMode(JOY2_SW, INPUT_PULLUP);
  
  // Pantalla de inicio
  tft.setTextColor(COLOR_ACCENT);
  tft.setRotation(3);
  tft.setTextSize(3);
  tft.setCursor(30, 140);
  tft.println("NAUTY TEST");
  tft.setTextSize(2);
  tft.setCursor(20, 180);
  tft.println("Visual Layout");
  
  delay(2000);
  tft.fillScreen(COLOR_BG);
  
  // Dibujar interfaz inicial
  drawInterface();
  
  Serial.println("✅ Sistema listo");
  Serial.println("📋 Controles:");
  Serial.println("   JOY1 Y-axis: Brushless power");
  Serial.println("   JOY2 X-axis: Servo direction");
  Serial.println("   JOY1 Button: Toggle Camera");
}

// ============================================
// LOOP
// ============================================
void loop() {
  // Leer joysticks
  readJoysticks();
  
  // Actualizar pantalla
  if (millis() - lastUpdate > updateInterval) {
    updateDisplay();
    lastUpdate = millis();
  }
  
  delay(10);
}

// ============================================
// LEER JOYSTICKS
// ============================================
void readJoysticks() {
  // Leer Joystick 1 Y (Brushless)
  int joy1_y = analogRead(JOY1_VRY);
  brushless_power = map(joy1_y, 0, 4095, -100, 100);
  
  // Zona muerta
  if (abs(brushless_power) < 10) brushless_power = 0;
  
  // Leer Joystick 2 X (Servo)
  int joy2_x = analogRead(JOY2_VRX);
  servo_angle = map(joy2_x, 0, 4095, -45, 45);
  
  // Zona muerta
  if (abs(servo_angle) < 5) servo_angle = 0;
  
  // Botón para toggle cámara
  static bool last_button_state = HIGH;
  bool button_state = digitalRead(JOY1_SW);
  
  if (button_state == LOW && last_button_state == HIGH) {
    camera_on = !camera_on;
    Serial.print("📷 Cámara: ");
    Serial.println(camera_on ? "ON" : "OFF");
    delay(200);  // Debounce
  }
  
  last_button_state = button_state;
}

// ============================================
// ACTUALIZAR PANTALLA
// ============================================
void updateDisplay() {
  // Determinar qué imagen mostrar
  int current_state = getImageState();
  
  // Solo actualizar imagen si cambió el estado
  if (current_state != last_image_state) {
    drawImage(current_state);
    last_image_state = current_state;
  }
  
  // Actualizar datos (siempre)
  drawData();
}

// ============================================
// DETERMINAR ESTADO DE IMAGEN
// ============================================
int getImageState() {
  bool brush_on = (abs(brushless_power) > 0);
  bool servo_on = (abs(servo_angle) > 0);
  bool cam_on = camera_on;
  
  // Codificar estado en un número
  // bit 0: brushless
  // bit 1: servo  
  // bit 2: camera
  
  int state = 0;
  if (brush_on) state |= 0x01;
  if (servo_on) state |= 0x02;
  if (cam_on)   state |= 0x04;
  
  return state;
}

// ============================================
// DIBUJAR IMAGEN SEGÚN ESTADO
// ============================================
void drawImage(int state) {
  const uint16_t* img_ptr = nullptr;
  String name = "";
  
  switch(state) {
    case 0b000:  // Todo OFF
      img_ptr = img_Off_All;
      name = "Off_All";
      break;
      
    case 0b001:  // Solo Brushless
      img_ptr = img_On_Brushless;
      name = "On_Brushless";
      break;
      
    case 0b010:  // Solo Servo
      img_ptr = img_On_Servo;
      name = "On_Servo";
      break;
      
    case 0b011:  // Brushless + Servo
      img_ptr = img_On_ServosBrushless;
      name = "On_ServosBrushless";
      break;
      
    case 0b100:  // Solo Cámara
      img_ptr = img_On_Camera;
      name = "On_Camera";
      break;
      
    case 0b101:  // Cámara + Brushless
      img_ptr = img_On_Camera_Brushless;
      name = "On_Camera_Brushless";
      break;
      
    case 0b110:  // Cámara + Servo
      img_ptr = img_On_ServoCamera;
      name = "On_ServoCamera";
      break;
      
    case 0b111:  // Todo ON
      img_ptr = img_On_All;
      name = "On_All";
      break;
  }

  
  // Dibujar imagen real
  if (img_ptr != nullptr) {
    tft.pushImage(IMG_X, IMG_Y, IMG_WIDTH, IMG_HEIGHT, img_ptr);
    
    // Borde
    tft.drawRect(IMG_X-1, IMG_Y-1, IMG_WIDTH+2, IMG_HEIGHT+2, COLOR_TEXT);
    
    Serial.print("🖼️  Imagen: ");
    Serial.println(name);
  }
}

// ============================================
// DIBUJAR INTERFAZ INICIAL
// ============================================
void drawInterface() {
  // Marco para imagen
  tft.drawRect(IMG_X-1, IMG_Y-1, IMG_WIDTH+2, IMG_HEIGHT+2, COLOR_TEXT);
  
  // Línea separadora
  tft.drawFastHLine(0, DATA_Y-5, SCREEN_WIDTH, COLOR_TEXT);
  
  // Etiquetas de datos (estáticas)
  tft.setTextSize(1);
  tft.setTextColor(COLOR_ACCENT);
  
  int y = DATA_Y;
  tft.setCursor(5, y);      tft.print("BRUSHLESS:");
  tft.setCursor(5, y+20);   tft.print("SERVO:");
  tft.setCursor(5, y+40);   tft.print("CAMERA:");
  tft.setCursor(5, y+60);   tft.print("GPS:");
  tft.setCursor(5, y+80);   tft.print("POS:");
  tft.setCursor(5, y+100);  tft.print("ALT:");
  tft.setCursor(5, y+120);  tft.print("SPD:");
}

// ============================================
// DIBUJAR DATOS (ACTUALIZAR VALORES)
// ============================================
void drawData() {
  int y = DATA_Y;
  int x_val = 100;  // Columna de valores
  
  // Limpiar área de valores
  tft.fillRect(x_val, y, SCREEN_WIDTH - x_val - 5, 140, COLOR_BG);
  
  tft.setTextSize(1);
  
  // Brushless
  tft.setTextColor(abs(brushless_power) > 0 ? COLOR_OK : COLOR_TEXT);
  tft.setCursor(x_val, y);
  tft.printf("%+6.1f%%", brushless_power);
  
  // Barra visual de potencia
  int bar_width = map(abs(brushless_power), 0, 100, 0, 50);
  uint16_t bar_color = brushless_power > 0 ? COLOR_OK : COLOR_RED;
  tft.fillRect(x_val + 60, y + 2, bar_width, 6, bar_color);
  
  // Servo
  y += 20;
  String servo_dir = "CENT";
  if (servo_angle < -5) servo_dir = "IZQ";
  else if (servo_angle > 5) servo_dir = "DER";
  
  tft.setTextColor(abs(servo_angle) > 0 ? COLOR_ACCENT : COLOR_TEXT);
  tft.setCursor(x_val, y);
  tft.printf("%-4s %+3.0f", servo_dir.c_str(), servo_angle);
  tft.print((char)247);  // Símbolo de grado
  
  // Cámara
  y += 20;
  tft.setTextColor(camera_on ? COLOR_OK : COLOR_RED);
  tft.setCursor(x_val, y);
  tft.print(camera_on ? "ON " : "OFF");
  
  // GPS - Satélites
  y += 20;
  tft.setTextColor(gps_sats >= 4 ? COLOR_OK : COLOR_WARN);
  tft.setCursor(x_val, y);
  tft.printf("%d sats", gps_sats);
  
  // Posición
  y += 20;
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(x_val, y);
  tft.printf("%.4f", gps_lat);
  
  y += 10;
  tft.setCursor(x_val, y);
  tft.printf("%.4f", gps_lon);
  
  // Altitud
  y += 20;
  tft.setCursor(x_val, y);
  tft.printf("%.1fm", gps_alt);
  
  // Velocidad
  y += 20;
  tft.setCursor(x_val, y);
  tft.printf("%.1f km/h", gps_speed);
  
  // Debug en serial
  static unsigned long lastDebug = 0;
  if (millis() - lastDebug > 500) {
    Serial.printf("Brush:%.1f%% Servo:%.0f° Cam:%s\n", 
                  brushless_power, servo_angle, camera_on ? "ON" : "OFF");
    lastDebug = millis();
  }
}

// ============================================
// FUNCIONES PARA CARGAR IMÁGENES REALES
// ============================================

// Cuando tengas los arrays de las imágenes, usa esto:
/*
void drawImageReal(int state) {
  const uint16_t* img_ptr = nullptr;
  
  switch(state) {
    case 0b000: img_ptr = img_Off_All; break;
    case 0b001: img_ptr = img_On_Brushless; break;
    case 0b010: img_ptr = img_On_Servo; break;
    case 0b011: img_ptr = img_On_ServosBrushless; break;
    case 0b100: img_ptr = img_On_Camera; break;
    case 0b101: img_ptr = img_On_Camera_Brushless; break;
    case 0b110: img_ptr = img_On_ServoCamera; break;
    case 0b111: img_ptr = img_On_All; break;
  }
  
  if (img_ptr != nullptr) {
    tft.pushImage(IMG_X, IMG_Y, IMG_WIDTH, IMG_HEIGHT, img_ptr);
  }
}
*/
