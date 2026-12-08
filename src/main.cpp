/*
 * A1T4 - Práctica de ambientes de programación usando un RTOS
 * Animación arcoíris en una tira WS2812B (30 LEDs) con FreeRTOS
 * Placa: STM32F103C8 "Blue Pill" - Framework: Arduino (STM32duino)
 * Librerías: STM32duino FreeRTOS + Adafruit NeoPixel
 *
 * Tareas:
 *   TaskRainbow   (prioridad 2): calcula y envía el arcoíris cada 20 ms.
 *   TaskHeartbeat (prioridad 1): parpadea el LED de PC13 cada 500 ms.
 *
 * Este es el programa para la placa REAL. En el simulador Wokwi FreeRTOS no
 * puede arrancar tareas en STM32; para simular se usa src/simulacion/
 * (ver README, sección 8).
 */
#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <Adafruit_NeoPixel.h>

// ---------------- Configuración de hardware ----------------
#define LED_PIN        PA7    // Pin de datos (DIN) de la tira WS2812B
#define NUM_LEDS       30     // Número de LEDs de la tira
#define BRIGHTNESS     80     // Brillo global (0-255)
#define HEARTBEAT_PIN  PC13   // LED integrado de la Blue Pill (activo en bajo)

// ---------------- Parámetros de la animación ----------------
#define RAINBOW_DELAY_MS  20     // 20 ms entre cuadros = 50 cuadros/s
#define HUE_STEP          256    // Avance del tono por cuadro (rueda de 0..65535)
#define HEARTBEAT_MS      500    // Semiperiodo del parpadeo

// Objeto de la tira: 30 LEDs, pin PA7, orden de color GRB, 800 kHz.
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

// Envía los colores a la tira con las interrupciones deshabilitadas.
// En STM32, Adafruit NeoPixel genera la señal reprogramando SysTick a 1.25 us
// sin apagar interrupciones. SysTick es también el tick del HAL y de FreeRTOS
// (y antes de arrancar el scheduler tiene la prioridad más alta), así que su
// interrupción se dispararía en cada bit y deformaría la señal. El envío dura
// ~0.9 ms (30 LEDs x 24 bits x 1.25 us), menos de un tick de FreeRTOS.
static void showStrip() {
  noInterrupts();
  strip.show();
  interrupts();
}

// ---------------- Tarea 1: arcoíris ----------------
static void TaskRainbow(void *pvParameters) {
  (void)pvParameters;
  uint16_t firstHue = 0;  // Tono del primer LED; se desplaza en cada cuadro

  for (;;) {
    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      // Reparte la rueda de color completa (65536 tonos) entre los 30 LEDs.
      uint16_t hue = firstHue + (uint16_t)((uint32_t)i * 65536UL / NUM_LEDS);
      // ColorHSV: tono -> RGB (saturación y brillo al máximo).
      // gamma32: corrige el color para que se vea natural al ojo humano.
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue)));
    }

    showStrip();                                 // envía el cuadro a la tira

    firstHue += HUE_STEP;                        // desplaza el arcoíris
    vTaskDelay(pdMS_TO_TICKS(RAINBOW_DELAY_MS)); // libera la CPU 20 ms
  }
}

// ---------------- Tarea 2: latido (heartbeat) ----------------
static void TaskHeartbeat(void *pvParameters) {
  (void)pvParameters;
  pinMode(HEARTBEAT_PIN, OUTPUT);
  uint32_t count = 0;

  for (;;) {
    digitalWrite(HEARTBEAT_PIN, !digitalRead(HEARTBEAT_PIN));
    if ((++count % 2) == 0) {
      Serial.print("Latido #");
      Serial.println(count / 2);
    }
    vTaskDelay(pdMS_TO_TICKS(HEARTBEAT_MS));
  }
}

void setup() {
  Serial.begin(115200);   // USART1: TX = PA9, RX = PA10
  Serial.println("A1T4 - FreeRTOS + WS2812B (arcoiris)");

  strip.begin();               // configura el pin de datos como salida
  strip.setBrightness(BRIGHTNESS);
  strip.clear();
  showStrip();                 // apaga todos los LEDs al iniciar

  // xTaskCreate(función, nombre, pila en PALABRAS de 32 bits, parámetro,
  //             prioridad, handle)
  xTaskCreate(TaskRainbow,   "Rainbow",   256, NULL, 2, NULL);
  xTaskCreate(TaskHeartbeat, "Heartbeat", 256, NULL, 1, NULL);

  vTaskStartScheduler();  // A partir de aquí manda FreeRTOS; no regresa.

  // Solo se llega aquí si no hubo memoria para crear las tareas.
  Serial.println("Error: memoria insuficiente para el scheduler");
  while (true) {}
}

void loop() {
  // No se usa: con FreeRTOS todo el trabajo lo hacen las tareas.
}
