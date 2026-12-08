/*
 * WS2812_SPI: envía datos a una tira WS2812B usando el periférico SPI1 del
 * STM32F103 (MOSI = PA7), sin DMA y sin depender de contar ciclos de CPU.
 *
 * Se creó para el simulador Wokwi, donde la rutina por software de
 * Adafruit NeoPixel no funciona en STM32 (ver README, sección 8).
 *
 * Codificación: cada bit WS2812 = 4 bits SPI a 2.25 MHz (444 ns por bit SPI)
 *   "0" -> 1000  (444 ns en alto)
 *   "1" -> 1100  (889 ns en alto)
 * Cada byte SPI lleva exactamente 2 bits WS2812 y termina en bajo, así que
 * las pausas que hace el SPI entre bytes solo alargan la parte baja del bit.
 */
#pragma once
#include <Arduino.h>

#ifndef WS2812_SPI_MAX_LEDS
#define WS2812_SPI_MAX_LEDS 60
#endif

// Configura SPI1 (PA7 = MOSI hacia DIN de la tira, PA5 = SCK sin usar).
void ws2812SpiBegin();

// Envía 'len' bytes en orden G, R, B (por ejemplo strip.getPixels()).
void ws2812SpiShow(const uint8_t *grb, size_t len);
