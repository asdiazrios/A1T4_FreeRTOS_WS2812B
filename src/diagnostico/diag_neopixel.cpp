/*
 * Sketch de DIAGNÓSTICO (sin FreeRTOS): enciende los 30 LEDs en rojo.
 *
 * Solo se compila con los entornos [env:diag_*] de platformio.ini; el
 * entorno principal (bluepill_f103c8) lo excluye con build_src_filter.
 *
 * Variantes (se eligen con -D VARIANTE=n y -D LED_PIN=... en platformio.ini):
 *   1 = Adafruit NeoPixel tal cual (strip.show()).
 *   2 = Adafruit NeoPixel con interrupciones deshabilitadas durante show().
 *       En STM32 la librería reprograma SysTick a 1.25 us y NO apaga las
 *       interrupciones, así que la ISR de SysTick se ejecuta en cada bit.
 *   3 = Bit-banging propio con el contador de ciclos DWT->CYCCNT
 *       (Wokwi documenta DWT como implementado) e interrupciones apagadas.
 *   4 = SPI1 (MOSI = PA7) a 2.25 MHz: cada bit WS2812 se codifica en 3 bits
 *       SPI ("100" = 0, "110" = 1). No requiere DMA (Wokwi no simula DMA).
 *
 * Indicadores para saber si show() se queda colgado:
 *   - PC13 parpadea cada 500 ms DESPUÉS de cada envío a la tira.
 *   - Por Serial (PA9 -> $serialMonitor) se imprime un contador.
 */
#include <Arduino.h>

#ifndef VARIANTE
#define VARIANTE 1
#endif
#ifndef LED_PIN
#define LED_PIN PA7
#endif

static const uint16_t NUM_LEDS = 30;

#if VARIANTE == 1 || VARIANTE == 2
#include <Adafruit_NeoPixel.h>
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
#endif

#if VARIANTE == 4
#include <SPI.h>
#endif

// Buffer en orden G-R-B (lo que espera el WS2812B) para las variantes 3 y 4.
static uint8_t grb[NUM_LEDS * 3];

#if VARIANTE == 3
static GPIO_TypeDef *ledPort;
static uint32_t ledMask;

static void ws2812Init() {
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  ledPort = digitalPinToPort(LED_PIN);
  ledMask = digitalPinToBitMask(LED_PIN);
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;  // habilita el bloque DWT
  DWT->CYCCNT = 0;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;              // arranca el contador
}

static void ws2812Show(const uint8_t *data, size_t n) {
  const uint32_t T   = SystemCoreClock / 800000;   // 1.25 us por bit
  const uint32_t T0H = SystemCoreClock / 2500000;  // 0.40 us en alto = "0"
  const uint32_t T1H = SystemCoreClock / 1250000;  // 0.80 us en alto = "1"
  noInterrupts();
  uint32_t start = DWT->CYCCNT - T;  // el primer bit empieza de inmediato
  for (size_t i = 0; i < n; i++) {
    for (uint8_t m = 0x80; m; m >>= 1) {
      while (DWT->CYCCNT - start < T) {}
      start = DWT->CYCCNT;
      ledPort->BSRR = ledMask;                       // pin en alto
      const uint32_t high = (data[i] & m) ? T1H : T0H;
      while (DWT->CYCCNT - start < high) {}
      ledPort->BSRR = ledMask << 16;                 // pin en bajo
    }
  }
  while (DWT->CYCCNT - start < T) {}
  interrupts();
  delayMicroseconds(80);                             // reset (> 50 us en bajo)
}
#endif

#if VARIANTE == 4
// 9 bytes SPI por LED (24 bits WS2812 x 3 bits SPI = 72 bits) + ceros de reset.
static uint8_t spiBuf[NUM_LEDS * 9 + 32];

static void ws2812Init() {
  SPI.setMOSI(PA7);
  SPI.setSCLK(PA5);
  SPI.setMISO(PA6);
  SPI.begin();
}

static void ws2812Show(const uint8_t *data, size_t n) {
  size_t out = 0;
  uint32_t acc = 0;
  uint8_t bits = 0;
  for (size_t i = 0; i < n; i++) {
    for (uint8_t m = 0x80; m; m >>= 1) {
      acc = (acc << 3) | ((data[i] & m) ? 0b110 : 0b100);
      bits += 3;
      while (bits >= 8) {
        bits -= 8;
        spiBuf[out++] = (uint8_t)(acc >> bits);
      }
    }
  }
  while (out < sizeof(spiBuf)) spiBuf[out++] = 0;    // línea en bajo = reset
  // APB2 = 72 MHz / 32 = 2.25 MHz -> 444 ns por bit SPI.
  SPI.beginTransaction(SPISettings(2250000, MSBFIRST, SPI_MODE0));
  SPI.transfer(spiBuf, sizeof(spiBuf), true);        // solo transmitir
  SPI.endTransaction();
}
#endif

void setup() {
  Serial.begin(115200);
  pinMode(PC13, OUTPUT);
  Serial.print("Diagnostico WS2812B, variante ");
  Serial.println(VARIANTE);

  for (uint16_t i = 0; i < NUM_LEDS; i++) {          // todo en rojo
    grb[i * 3 + 0] = 0;    // G
    grb[i * 3 + 1] = 255;  // R
    grb[i * 3 + 2] = 0;    // B
  }

#if VARIANTE == 1 || VARIANTE == 2
  strip.begin();
  strip.setBrightness(255);
  for (uint16_t i = 0; i < NUM_LEDS; i++) strip.setPixelColor(i, strip.Color(255, 0, 0));
#else
  ws2812Init();
#endif
}

void loop() {
  static uint32_t n = 0;
#if VARIANTE == 1
  strip.show();
#elif VARIANTE == 2
  noInterrupts();
  strip.show();
  interrupts();
#else
  ws2812Show(grb, sizeof(grb));
#endif
  digitalWrite(PC13, !digitalRead(PC13));  // si parpadea, show() terminó
  Serial.print("show() terminado #");
  Serial.println(++n);
  delay(500);
}
