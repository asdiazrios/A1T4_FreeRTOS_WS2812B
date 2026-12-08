/*
 * A1T4 - Versión para el SIMULADOR Wokwi (entorno [env:wokwi]).
 *
 * Misma animación que src/main.cpp (arcoíris en 30 LEDs + latido en PC13),
 * con dos diferencias impuestas por limitaciones del simulador para STM32
 * (comprobadas con GDB, ver README sección 8):
 *
 *  1. Sin FreeRTOS: Wokwi no implementa el regreso de excepción a la pila de
 *     proceso (EXC_RETURN 0xFFFFFFFD), por lo que FreeRTOS nunca arranca la
 *     primera tarea. Aquí las dos "tareas" se turnan dentro de loop() usando
 *     millis() (multitarea cooperativa).
 *  2. Envío por SPI: la rutina por software de Adafruit NeoPixel no produce
 *     una señal válida en Wokwi; se usa el periférico SPI1 (lib/WS2812_SPI).
 *     Adafruit NeoPixel se sigue usando para calcular los colores
 *     (ColorHSV, gamma32, brillo).
 *
 * El programa entregable para la placa real es src/main.cpp (con FreeRTOS).
 */
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_NeoPixel.h>
#include <WS2812_SPI.h>

#define NUM_LEDS          30
#define BRIGHTNESS        80
#define HEARTBEAT_PIN     PC13
#define RAINBOW_DELAY_MS  20
#define HUE_STEP          256
#define HEARTBEAT_MS      500

// Se usa como "buffer de colores": el pin no importa porque nunca se llama
// a strip.show(); los bytes (ya en orden GRB y con brillo) se envían por SPI.
Adafruit_NeoPixel strip(NUM_LEDS, PA7, NEO_GRB + NEO_KHZ800);

static uint16_t firstHue = 0;
static uint32_t lastRainbow = 0;
static uint32_t lastHeartbeat = 0;
static uint32_t beats = 0;

// Equivalente a una vuelta de TaskRainbow.
static void rainbowStep() {
  for (uint16_t i = 0; i < NUM_LEDS; i++) {
    uint16_t hue = firstHue + (uint16_t)((uint32_t)i * 65536UL / NUM_LEDS);
    strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue)));
  }
  ws2812SpiShow(strip.getPixels(), NUM_LEDS * 3);
  firstHue += HUE_STEP;
}

// Equivalente a una vuelta de TaskHeartbeat.
static void heartbeatStep() {
  digitalWrite(HEARTBEAT_PIN, !digitalRead(HEARTBEAT_PIN));
  if ((++beats % 2) == 0) {
    Serial.print("Latido #");
    Serial.println(beats / 2);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("A1T4 - Arcoiris WS2812B (version simulador Wokwi, sin FreeRTOS)");
  pinMode(HEARTBEAT_PIN, OUTPUT);

  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.clear();
  ws2812SpiBegin();        // PA7 pasa a ser MOSI de SPI1
  ws2812SpiShow(strip.getPixels(), NUM_LEDS * 3);
}

void loop() {
  uint32_t now = millis();
  if (now - lastRainbow >= RAINBOW_DELAY_MS) {
    lastRainbow = now;
    rainbowStep();
  }
  if (now - lastHeartbeat >= HEARTBEAT_MS) {
    lastHeartbeat = now;
    heartbeatStep();
  }
}
