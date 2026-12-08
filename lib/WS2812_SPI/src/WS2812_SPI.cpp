#include "WS2812_SPI.h"
#include <SPI.h>

// 12 bytes SPI por LED (24 bits x 4) + 32 bytes en cero (~114 us en bajo = reset).
static uint8_t spiBuf[WS2812_SPI_MAX_LEDS * 12 + 32];

void ws2812SpiBegin() {
  SPI.setMOSI(PA7);
  SPI.setSCLK(PA5);
  SPI.setMISO(PA6);
  SPI.begin();
}

void ws2812SpiShow(const uint8_t *grb, size_t len) {
  if (len > WS2812_SPI_MAX_LEDS * 3) len = WS2812_SPI_MAX_LEDS * 3;

  size_t out = 0;
  for (size_t i = 0; i < len; i++) {
    for (uint8_t m = 0x80; m; m >>= 2) {           // 2 bits WS2812 por byte SPI
      uint8_t hi = (grb[i] & m) ? 0xC : 0x8;          // 1100 o 1000
      uint8_t lo = (grb[i] & (m >> 1)) ? 0xC : 0x8;
      spiBuf[out++] = (uint8_t)((hi << 4) | lo);
    }
  }
  for (int k = 0; k < 32; k++) spiBuf[out++] = 0;    // reset: línea en bajo

  // SPI1 cuelga de APB2 (72 MHz): 72 MHz / 32 = 2.25 MHz.
  SPI.beginTransaction(SPISettings(2250000, MSBFIRST, SPI_MODE0));
  SPI.transfer(spiBuf, out, true);                    // solo transmitir
  SPI.endTransaction();
}
