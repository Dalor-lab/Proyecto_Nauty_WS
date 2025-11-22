/*
 * ESP32 + ST7789 (TFT_eSPI) + LittleFS + PNGdec
 * Render de PNG en MITAD de la pantalla (320x240 en rotación 1) según estado de actuadores (Nauty).
 * Archivos en LittleFS:
 *   /Off_All.png
 *   /On_Brushless.png
 *   /On_Servo.png
 *   /On_ServosBrushless.png
 *
 * Monitor serie (pruebas):
 *   'b' -> brushless ON, 'B' -> brushless OFF
 *   's' -> servo ON,     'S' -> servo OFF
 *   'l' -> mitad izquierda, 'r' -> mitad derecha
 */

#include <Arduino.h>
#include <SPI.h>
#include <FS.h>
#include <LittleFS.h>
#include <PNGdec.h>
#include <TFT_eSPI.h>

TFT_eSPI tft = TFT_eSPI();
PNG png;

// Dimensiones lógicas con setRotation(1): 320x240
static const int16_t TFT_W = 320;
static const int16_t TFT_H = 240;

// Selección de mitad de pantalla
enum class Half { LEFT, RIGHT };
Half currentHalf = Half::LEFT;

// Estados lógicos de actuadores
volatile bool stateBrushless = false;
volatile bool stateServo     = false;

// Offsets dentro del viewport activo (mitad)
static int16_t g_offx = 0, g_offy = 0;

// Prototipos
void setViewportHalf(Half half);
void showStateImage();
void showPNG_half(const char* path, Half half, bool centerCrop = true);
void setBrushless(bool on);
void setServo(bool on);

// Callbacks requeridos por PNGdec (firmas según PNGdec.h)
void*   cbPngOpen(const char *filename, int32_t *size);
void    cbPngClose(void *handle);
int32_t cbPngRead(PNGFILE *pFile, uint8_t *pBuf, int32_t iLen);
int32_t cbPngSeek(PNGFILE *pFile, int32_t iPosition);
int     cbPngDraw(PNGDRAW *pDraw);

void setup() {
  Serial.begin(115200);
  delay(50);

  tft.init();
  tft.setRotation(1);              // paisaje 320x240
  tft.fillScreen(TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);

  if (!LittleFS.begin()) {
    tft.drawString("Error LittleFS", TFT_W/2, TFT_H/2);
    while (true) delay(10);
  }

  stateBrushless = false;
  stateServo     = false;
  currentHalf    = Half::LEFT;

  showStateImage();

  Serial.println("Comandos: b/B (Brushless ON/OFF), s/S (Servo ON/OFF), l/r (Left/Right).");
}

void loop() {
  if (Serial.available()) {
    char c = (char)Serial.read();
    switch (c) {
      case 'b': setBrushless(true);  break;
      case 'B': setBrushless(false); break;
      case 's': setServo(true);      break;
      case 'S': setServo(false);     break;
      case 'l': currentHalf = Half::LEFT;  showStateImage(); break;
      case 'r': currentHalf = Half::RIGHT; showStateImage(); break;
      default: break;
    }
  }

  // Inserte aquí su lógica real de control y, cuando cambie estados, llame a:
  //   setBrushless(true/false);
  //   setServo(true/false);
}

void setBrushless(bool on) {
  stateBrushless = on;
  // digitalWrite(PIN_BRUSHLESS_EN, on ? HIGH : LOW);
  showStateImage();
}

void setServo(bool on) {
  stateServo = on;
  // PWM/driver de servo aquí si aplica
  showStateImage();
}

void showStateImage() {
  if (stateBrushless && stateServo) {
    showPNG_half("/On_ServosBrushless.png", currentHalf, true);
  } else if (stateBrushless && !stateServo) {
    showPNG_half("/On_Brushless.png", currentHalf, true);
  } else if (!stateBrushless && stateServo) {
    showPNG_half("/On_Servo.png", currentHalf, true);
  } else {
    showPNG_half("/Off_All.png", currentHalf, true);
  }
}

void setViewportHalf(Half half) {
  int16_t vw = TFT_W / 2;               // 160
  int16_t vh = TFT_H;                   // 240
  int16_t vx = (half == Half::LEFT) ? 0 : vw;
  int16_t vy = 0;
  tft.setViewport(vx, vy, vw, vh);      // el viewport recorta automáticamente
}

void showPNG_half(const char* path, Half half, bool centerCrop) {
  setViewportHalf(half);
  int16_t vpW = tft.width();    // 160
  int16_t vpH = tft.height();   // 240

  // Apertura con callbacks de PNGdec
  int rc = png.open(path, cbPngOpen, cbPngClose, cbPngRead, cbPngSeek, cbPngDraw);
  if (rc != PNG_SUCCESS) {
    tft.fillScreen(TFT_BLACK);
    tft.setTextColor(TFT_YELLOW, TFT_BLACK);
    tft.setTextDatum(MC_DATUM);
    tft.drawString(String("No abre: ") + path, vpW/2, vpH/2);
    tft.resetViewport();
    return;
  }

  // Cálculo de offsets en la mitad activa
  int16_t imgW = png.getWidth();
  int16_t imgH = png.getHeight();
  g_offx = 0;
  g_offy = 0;

  if (centerCrop) {
    g_offx = (vpW - imgW) / 2;
    g_offy = (vpH - imgH) / 2;
    if (g_offx < 0) g_offx = 0;  // recortes los hace el viewport
    if (g_offy < 0) g_offy = 0;
  }

  tft.fillRect(0, 0, vpW, vpH, TFT_BLACK);
  tft.startWrite();
  png.decode(NULL, 0);          // invoca cbPngDraw línea a línea
  tft.endWrite();

  png.close();
  tft.resetViewport();
}

/* ======================= Callbacks PNGdec ======================= */
/* Firmas según PNGdec.h (open→void*, close→void(void*), read/seek con PNGFILE*) */

void* cbPngOpen(const char *filename, int32_t *size) {
  fs::File *f = new fs::File(LittleFS.open(filename, "r"));
  if (!f || !(*f)) {
    if (f) delete f;
    return nullptr;
  }
  if (size) *size = f->size();
  return (void*)f;              // handle opaco para PNGdec
}

void cbPngClose(void *handle) {
  fs::File *f = (fs::File*)handle;
  if (f) {
    if (*f) f->close();
    delete f;
  }
}

int32_t cbPngRead(PNGFILE *pFile, uint8_t *pBuf, int32_t iLen) {
  fs::File *f = (fs::File*)pFile->fHandle;
  if (!f) return 0;
  return f->read(pBuf, iLen);
}

int32_t cbPngSeek(PNGFILE *pFile, int32_t iPosition) {
  fs::File *f = (fs::File*)pFile->fHandle;
  if (!f) return 0;
  f->seek(iPosition, SeekSet);
  return iPosition;
}

// Debe devolver int. 1=continuar, 0=detener
int cbPngDraw(PNGDRAW *pDraw) {
  static uint16_t lineBuf[320]; // ancho máximo; viewport recorta en X
  png.getLineAsRGB565(pDraw, lineBuf, PNG_RGB565_LITTLE_ENDIAN, 0x0000);

  int16_t y = g_offy + pDraw->y;
  if (y < 0 || y >= tft.height()) return 1;

  int16_t w = pDraw->iWidth;
  tft.pushImage(g_offx, y, w, 1, lineBuf);
  return 1;
}
