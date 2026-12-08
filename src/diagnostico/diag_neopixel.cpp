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
 *   4 = SPI1 (MOSI = PA7) a 2.25 MHz: cada bit WS2812 se codifica en 4 bits
 *       SPI ("1000" = 0, "1100" = 1), 2 bits WS2812 por byte, así cada byte
 *       termina en bajo. No requiere DMA (Wokwi no simula DMA).
 *   5 = Adafruit NeoPixel desactivando SOLO la interrupción de SysTick (bit
 *       TICKINT) durante show(). Wokwi no respeta cpsid i (PRIMASK), así que
 *       noInterrupts() no evita la tormenta de interrupciones de SysTick.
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

#if VARIANTE == 1 || VARIANTE == 2 || VARIANTE == 5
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
// 12 bytes SPI por LED (24 bits WS2812 x 4 bits SPI = 96 bits) + ceros de reset.
static uint8_t spiBuf[NUM_LEDS * 12 + 32];

static void ws2812Init() {
  SPI.setMOSI(PA7);
  SPI.setSCLK(PA5);
  SPI.setMISO(PA6);
  SPI.begin();
}

static void ws2812Show(const uint8_t *data, size_t n) {
  // Cada bit WS2812 = 4 bits SPI: "1000" (0) o "1100" (1). Un byte SPI lleva
  // exactamente 2 bits WS2812 y siempre termina en 0, así que las pausas que
  // hace el SPI entre bytes solo alargan la parte BAJA del bit (tolerado).
  size_t out = 0;
  for (size_t i = 0; i < n; i++) {
    for (uint8_t m = 0x80; m; m >>= 2) {
      uint8_t hi = (data[i] & m) ? 0xC : 0x8;
      uint8_t lo = (data[i] & (m >> 1)) ? 0xC : 0x8;
      spiBuf[out++] = (uint8_t)((hi << 4) | lo);
    }
  }
  while (out < sizeof(spiBuf)) spiBuf[out++] = 0;    // línea en bajo = reset
  // APB2 = 72 MHz / 32 = 2.25 MHz -> 444 ns por bit SPI:
  // "0" = 444 ns en alto, "1" = 889 ns en alto, bit completo = 1.78 us.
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

#if VARIANTE == 1 || VARIANTE == 2 || VARIANTE == 5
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
#elif VARIANTE == 5
  {
    uint32_t ctrl = SysTick->CTRL;
    SysTick->CTRL = ctrl & ~SysTick_CTRL_TICKINT_Msk;  // sin interrupción
    strip.show();
    SysTick->CTRL = ctrl;                              // la restaura
  }
#else
  ws2812Show(grb, sizeof(grb));
#endif
  digitalWrite(PC13, !digitalRead(PC13));  // si parpadea, show() terminó
  Serial.print("show() terminado #");
  Serial.println(++n);
  delay(500);
}
