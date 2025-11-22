#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"
#include "soc/soc.h"           // NUEVO: Para brownout
#include "soc/rtc_cntl_reg.h"  // NUEVO: Para brownout

// ========================================
// CONFIGURACIÓN WIFI
// ========================================
const char* ssid = "Dalor-Huawei";
const char* password = "Dalor2004";

// ========================================
// CONFIGURACIÓN DE PINES PARA CV-JH640-750V2
// ========================================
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

// ========================================
// LED Indicador (GPIO 33 en la mayoría de ESP32-CAM)
// ========================================
#define LED_PIN 33

// ========================================
// VARIABLES GLOBALES
// ========================================
httpd_handle_t stream_httpd = NULL;

// ========================================
// HANDLER DEL STREAM
// ========================================
static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t * fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t * _jpg_buf = NULL;
  char * part_buf[64];

  res = httpd_resp_set_type(req, "multipart/x-mixed-replace; boundary=frame");
  if (res != ESP_OK) {
    return res;
  }

  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Error al capturar imagen");
      res = ESP_FAIL;
    } else {
      if (fb->format != PIXFORMAT_JPEG) {
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if (!jpeg_converted) {
          Serial.println("Error en conversión JPEG");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }

    if (res == ESP_OK) {
      size_t hlen = snprintf((char *)part_buf, 64, 
                            "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n", 
                            _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, "\r\n--frame\r\n", 13);
    }
    if (fb) {
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if (_jpg_buf) {
      free(_jpg_buf);
      _jpg_buf = NULL;
    }
    if (res != ESP_OK) {
      break;
    }
  }
  return res;
}

// ========================================
// INICIAR SERVIDOR DE STREAM
// ========================================
void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.server_port = 80;

  httpd_uri_t stream_uri = {
    .uri       = "/stream",
    .method    = HTTP_GET,
    .handler   = stream_handler,
    .user_ctx  = NULL
  };

  Serial.printf("Iniciando servidor en puerto: '%d'\n", config.server_port);
  if (httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
  }
}

// ========================================
// CONFIGURACIÓN DE LA CÁMARA
// ========================================
void setupCamera() {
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
  config.fb_location = CAMERA_FB_IN_PSRAM;
  
  config.frame_size = FRAMESIZE_VGA;
  config.jpeg_quality = 12;
  config.fb_count = 2;
  config.grab_mode = CAMERA_GRAB_LATEST;

  Serial.println("Iniciando cámara CV-JH640-750V2...");
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Error al inicializar cámara: 0x%x\n", err);
    
    config.pin_pwdn = -1;
    config.xclk_freq_hz = 16000000;
    config.fb_count = 1;
    
    err = esp_camera_init(&config);
    if (err != ESP_OK) {
      Serial.println("FALLO: Intentando frecuencia más baja...");
      config.xclk_freq_hz = 10000000;
      err = esp_camera_init(&config);
      
      if (err != ESP_OK) {
        Serial.println("FALLO CRÍTICO: No se puede inicializar la cámara");
        while(1) { 
          digitalWrite(LED_PIN, !digitalRead(LED_PIN));
          delay(200); // Parpadeo rápido = ERROR
        }
      }
    }
  }
  
  Serial.println("Cámara inicializada correctamente!");
  
  if (psramFound()) {
    Serial.println("PSRAM encontrada");
  } else {
    Serial.println("PSRAM NO encontrada");
  }

  sensor_t * s = esp_camera_sensor_get();
  if (s != NULL) {
    s->set_framesize(s, FRAMESIZE_VGA);
    s->set_quality(s, 12);
    s->set_brightness(s, 0);
    s->set_contrast(s, 0);
    s->set_saturation(s, 0);
    s->set_sharpness(s, 0);
    s->set_denoise(s, 0);
    s->set_special_effect(s, 0);
    s->set_whitebal(s, 1);
    s->set_awb_gain(s, 1);
    s->set_wb_mode(s, 0);
    s->set_exposure_ctrl(s, 1);
    s->set_aec2(s, 0);
    s->set_ae_level(s, 0);
    s->set_aec_value(s, 300);
    s->set_gain_ctrl(s, 1);
    s->set_agc_gain(s, 0);
    s->set_gainceiling(s, (gainceiling_t)0);
    s->set_bpc(s, 0);
    s->set_wpc(s, 1);
    s->set_raw_gma(s, 1);
    s->set_lenc(s, 1);
    s->set_hmirror(s, 0);
    s->set_vflip(s, 0);
    s->set_dcw(s, 1);
    s->set_colorbar(s, 0);
    
    Serial.println("Sensor configurado VGA (640x480) - OPTIMIZADO!");
  }
}

// ========================================
// CONECTAR WIFI CON REINTENTOS
// ========================================
void connectWiFi() {
  Serial.println("\n--- Conectando WiFi ---");
  WiFi.mode(WIFI_STA);
  WiFi.persistent(true);  // Guardar credenciales en flash
  WiFi.setAutoReconnect(true);  // Reconexión automática
  WiFi.setTxPower(WIFI_POWER_19_5dBm);  // Reducir potencia para estabilidad
  
  WiFi.begin(ssid, password);
  
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    digitalWrite(LED_PIN, !digitalRead(LED_PIN));  // Parpadeo = conectando
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n\n✓ WiFi conectado!");
    Serial.print("IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Signal: ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    
    // LED fijo = conectado
    digitalWrite(LED_PIN, HIGH);
  } else {
    Serial.println("\n\n✗ Error conectando WiFi");
    Serial.println("Reiniciando en 5 segundos...");
    delay(5000);
    ESP.restart();
  }
}

// ========================================
// SETUP
// ========================================
void setup() {
  // *** CRÍTICO: DESHABILITAR BROWNOUT DETECTOR ***
  WRITE_PERI_REG(RTC_CNTL_BROWN_OUT_REG, 0);
  
  Serial.begin(115200);
  Serial.setDebugOutput(true);
  
  // Configurar LED
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  
  Serial.println("\n\n=================================");
  Serial.println("ESP32CAM-MB ARRANQUE AUTÓNOMO");
  Serial.println("CV-JH640-750V2");
  Serial.println("=================================\n");
  
  // Delay inicial para estabilización de voltaje
  Serial.println("Estabilizando alimentación...");
  for(int i = 0; i < 5; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(200);
    digitalWrite(LED_PIN, LOW);
    delay(200);
  }

  // Configurar cámara
  Serial.println("\nConfigurando cámara...");
  setupCamera();
  
  Serial.println("Esperando estabilización de cámara...");
  delay(2000);
  
  // Probar captura
  Serial.println("Probando captura de imagen...");
  camera_fb_t * test_fb = esp_camera_fb_get();
  if (test_fb) {
    Serial.println("✓ Primera captura exitosa!");
    Serial.printf("  Tamaño: %d bytes\n", test_fb->len);
    Serial.printf("  Ancho: %d px\n", test_fb->width);
    Serial.printf("  Alto: %d px\n", test_fb->height);
    esp_camera_fb_return(test_fb);
  } else {
    Serial.println("✗ Error en captura de prueba");
    Serial.println("Reiniciando en 3 segundos...");
    delay(3000);
    ESP.restart();
  }

  // Conectar WiFi
  connectWiFi();

  // Iniciar servidor
  startCameraServer();

  Serial.println("\n=================================");
  Serial.println("✓ SISTEMA LISTO");
  Serial.println("Stream disponible en:");
  Serial.print("http://");
  Serial.print(WiFi.localIP());
  Serial.println("/stream");
  Serial.println("=================================\n");
  
  // Parpadeo de confirmación
  for(int i = 0; i < 6; i++) {
    digitalWrite(LED_PIN, HIGH);
    delay(100);
    digitalWrite(LED_PIN, LOW);
    delay(100);
  }
  digitalWrite(LED_PIN, HIGH);  // LED fijo = listo
}

// ========================================
// LOOP CON WATCHDOG
// ========================================
void loop() {
  // Verificar WiFi cada 10 segundos
  static unsigned long lastCheck = 0;
  if (millis() - lastCheck > 10000) {
    lastCheck = millis();
    
    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("WiFi desconectado, reconectando...");
      digitalWrite(LED_PIN, LOW);
      connectWiFi();
    } else {
      // Parpadeo breve cada 10s = funcionando
      digitalWrite(LED_PIN, LOW);
      delay(50);
      digitalWrite(LED_PIN, HIGH);
    }
  }
  
  delay(100);
}