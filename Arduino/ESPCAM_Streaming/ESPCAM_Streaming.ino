#include <WiFi.h>
#include <Wire.h>
#include "esp_camera.h"
#include "esp_http_server.h"

// ============================================
// CONFIGURACIÓN WIFI
// ============================================
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// ============================================
// I2C ESCLAVO
// ============================================
#define I2C_SDA        14
#define I2C_SCL        15
#define I2C_SLAVE_ADDR 0x30

// ============================================
// PINES CÁMARA OV2640 (AI-Thinker ESP32-CAM)
// ============================================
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

// ============================================
// VARIABLES
// ============================================
httpd_handle_t stream_httpd = NULL;
httpd_handle_t camera_httpd = NULL;
volatile uint8_t i2c_command = 0;
bool streaming_active = true;

// ============================================
// SETUP
// ============================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n📷 ESP32-CAM - Streaming Iniciando...");
  
  // ============================================
  // Inicializar I2C como esclavo
  // ============================================
  Wire.begin(I2C_SLAVE_ADDR, I2C_SDA, I2C_SCL, 0);
  Wire.onReceive(onI2CReceive);
  Wire.onRequest(onI2CRequest);
  Serial.println("✅ I2C Esclavo inicializado (0x30)");
  
  // ============================================
  // Inicializar cámara
  // ============================================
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
  
  // Configuración de calidad
  if(psramFound()){
    config.frame_size = FRAMESIZE_VGA;     // 640x480
    config.jpeg_quality = 10;              // 0-63 (menor = mejor calidad)
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }
  
  // Inicializar cámara
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("❌ Error al inicializar cámara: 0x%x\n", err);
    return;
  }
  
  // Ajustes de imagen
  sensor_t * s = esp_camera_sensor_get();
  s->set_brightness(s, 0);     // -2 a 2
  s->set_contrast(s, 0);       // -2 a 2
  s->set_saturation(s, 0);     // -2 a 2
  s->set_special_effect(s, 0); // 0 = Sin efecto
  s->set_whitebal(s, 1);       // Balance de blancos
  s->set_awb_gain(s, 1);       // Auto white balance gain
  s->set_wb_mode(s, 0);        // 0 = Auto
  s->set_exposure_ctrl(s, 1);  // Auto exposure
  s->set_aec2(s, 0);           // AEC DSP
  s->set_ae_level(s, 0);       // -2 a 2
  s->set_aec_value(s, 300);    // 0 a 1200
  s->set_gain_ctrl(s, 1);      // Auto gain
  s->set_agc_gain(s, 0);       // 0 a 30
  s->set_gainceiling(s, (gainceiling_t)0);  // 0 a 6
  s->set_bpc(s, 0);            // Black pixel correction
  s->set_wpc(s, 1);            // White pixel correction
  s->set_raw_gma(s, 1);        // Gamma correction
  s->set_lenc(s, 1);           // Lens correction
  s->set_hmirror(s, 0);        // Espejo horizontal
  s->set_vflip(s, 0);          // Voltear vertical
  s->set_dcw(s, 1);            // DCW
  s->set_colorbar(s, 0);       // Barra de color (test)
  
  Serial.println("✅ Cámara inicializada");
  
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
    
    // ============================================
    // Iniciar servidor de streaming
    // ============================================
    startCameraServer();
    
    Serial.println("\n📷 STREAMING DISPONIBLE EN:");
    Serial.print("   http://");
    Serial.print(WiFi.localIP());
    Serial.println(":81/stream");
    Serial.println("\n🚤 ESP32-CAM LISTO\n");
  } else {
    Serial.println("\n❌ Error: No se pudo conectar a WiFi");
  }
}

// ============================================
// LOOP
// ============================================
void loop() {
  // El servidor HTTP maneja el streaming en segundo plano
  // Aquí solo procesamos comandos I2C si llegan
  
  if (i2c_command != 0) {
    processI2CCommand(i2c_command);
    i2c_command = 0;
  }
  
  delay(10);
}

// ============================================
// CALLBACK I2C - RECIBIR COMANDO
// ============================================
void onI2CReceive(int numBytes) {
  if (numBytes > 0) {
    i2c_command = Wire.read();
    Serial.print("📥 Comando I2C recibido: 0x");
    Serial.println(i2c_command, HEX);
  }
}

// ============================================
// CALLBACK I2C - ENVIAR RESPUESTA
// ============================================
void onI2CRequest() {
  // Enviar estado de la cámara
  uint8_t status = streaming_active ? 0x01 : 0x00;
  Wire.write(status);
}

// ============================================
// PROCESAR COMANDOS I2C
// ============================================
void processI2CCommand(uint8_t cmd) {
  switch(cmd) {
    case 0x01:  // Iniciar streaming
      streaming_active = true;
      Serial.println("📷 Streaming activado");
      break;
      
    case 0x02:  // Detener streaming
      streaming_active = false;
      Serial.println("📷 Streaming desactivado");
      break;
      
    case 0x03:  // Aumentar calidad
      {
        sensor_t * s = esp_camera_sensor_get();
        int q = s->status.quality;
        if (q > 0) {
          s->set_quality(s, q - 5);
          Serial.printf("📷 Calidad: %d\n", q - 5);
        }
      }
      break;
      
    case 0x04:  // Disminuir calidad
      {
        sensor_t * s = esp_camera_sensor_get();
        int q = s->status.quality;
        if (q < 63) {
          s->set_quality(s, q + 5);
          Serial.printf("📷 Calidad: %d\n", q + 5);
        }
      }
      break;
      
    default:
      Serial.printf("⚠️  Comando I2C desconocido: 0x%X\n", cmd);
      break;
  }
}

// ============================================
// HANDLER DE STREAMING
// ============================================
static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t * _jpg_buf = NULL;
  char * part_buf[64];
  
  static int64_t last_frame = 0;
  if(!last_frame) {
    last_frame = esp_timer_get_time();
  }
  
  res = httpd_resp_set_type(req, "multipart/x-mixed-replace; boundary=frame");
  if(res != ESP_OK){
    return res;
  }
  
  while(true){
    if (!streaming_active) {
      delay(100);
      continue;
    }
    
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("❌ Error capturando frame");
      res = ESP_FAIL;
    } else {
      if(fb->format != PIXFORMAT_JPEG){
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if(!jpeg_converted){
          Serial.println("❌ Error convirtiendo JPEG");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }
    
    if(res == ESP_OK){
      size_t hlen = snprintf((char *)part_buf, 64, 
        "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", 
        _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    
    if(res == ESP_OK){
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    
    if(res == ESP_OK){
      res = httpd_resp_send_chunk(req, "\r\n--frame\r\n", 13);
    }
    
    if(fb){
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if(_jpg_buf){
      free(_jpg_buf);
      _jpg_buf = NULL;
    }
    
    if(res != ESP_OK){
      break;
    }
    
    // Control de frame rate
    int64_t fr_end = esp_timer_get_time();
    int64_t frame_time = fr_end - last_frame;
    last_frame = fr_end;
    frame_time /= 1000;
    
    // Limitar a ~15 FPS
    if(frame_time < 66) {
      delay(66 - frame_time);
    }
  }
  
  return res;
}

// ============================================
// INICIAR SERVIDOR HTTP
// ============================================
void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 81;
  
  httpd_uri_t stream_uri = {
    .uri       = "/stream",
    .method    = HTTP_GET,
    .handler   = stream_handler,
    .user_ctx  = NULL
  };
  
  Serial.printf("Iniciando servidor en puerto: %d\n", config.server_port);
  if (httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
    Serial.println("✅ Servidor de streaming iniciado");
  } else {
    Serial.println("❌ Error iniciando servidor");
  }
}