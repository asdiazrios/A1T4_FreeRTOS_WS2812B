# A1T4 – Animación WS2812B con FreeRTOS en STM32 (Blue Pill)

Práctica: **ambientes de programación usando un RTOS**. Proyecto en C++ con VS Code + PlatformIO que, sobre un STM32F103C8 ("Blue Pill") con el framework STM32duino, ejecuta dos tareas de FreeRTOS: una anima un arcoíris en una tira de 30 LEDs WS2812B y otra hace parpadear el LED integrado de la placa.

## 1. Objetivo

- Crear un proyecto STM32duino en VS Code con PlatformIO.
- Instalar la librería **STM32duino FreeRTOS** y una librería para LEDs direccionables (**Adafruit NeoPixel**).
- Programar en C++ una animación para una tira WS2812B usando tareas de FreeRTOS.
- Versionar el proyecto con Git y documentar el proceso y el código.
- Simular el circuito con Wokwi, ya que no se cuenta con la placa física.

## 2. Materiales

**Software**

| Herramienta | Uso |
|---|---|
| Visual Studio Code | Editor / entorno de desarrollo |
| Extensión PlatformIO IDE | Compilación, gestión de placas y librerías |
| Plataforma `ststm32` + framework Arduino (STM32duino) | Soporte para el STM32F103C8 |
| STM32duino FreeRTOS `^10.3.3` | Sistema operativo de tiempo real |
| Adafruit NeoPixel `^1.12.0` (se instaló la 1.15.6) | Control de LEDs WS2812B |
| Extensión Wokwi Simulator (licencia gratuita) | Simulación del circuito |
| Git | Control de versiones |

**Hardware (simulado en Wokwi; necesario para el montaje real)**

| Componente | Cantidad | Nota |
|---|---|---|
| STM32F103C8T6 "Blue Pill" | 1 | Cortex-M3 a 72 MHz, 64 KB Flash, 20 KB RAM |
| Tira WS2812B | 30 LEDs | Datos en PA7 |
| Fuente de 5 V | 1 | En el montaje real: ≥ 2 A (ver sección 6) |
| Resistencia 330 Ω | 1 | En serie con la línea de datos (montaje real) |
| Capacitor 1000 µF / 10 V | 1 | Entre 5 V y GND de la tira (montaje real) |
| Programador ST-Link V2 | 1 | Para cargar el firmware en la placa real |

## 3. Instalación y creación del proyecto

### 3.1 VS Code y PlatformIO

1. Descargar e instalar VS Code desde https://code.visualstudio.com.
2. En VS Code, abrir la vista de **Extensiones** (Ctrl+Shift+X), buscar **PlatformIO IDE** e instalarla.
3. Reiniciar VS Code cuando lo solicite. Aparece el ícono de PlatformIO (cabeza de hormiga) en la barra lateral.

[CAPTURA: extensión PlatformIO IDE instalada]

### 3.2 Creación del proyecto

1. PlatformIO → **PIO Home** → **New Project**.
2. Nombre: `A1T4_FreeRTOS_WS2812B`.
3. Board: **BluePill F103C8 (Generic)** (`bluepill_f103c8`).
4. Framework: **Arduino** (en STM32, PlatformIO usa el núcleo oficial STM32duino).
5. **Finish**. La primera vez PlatformIO descarga la plataforma `ststm32` y el framework, lo cual tarda algunos minutos.

[CAPTURA: asistente "New Project" con la placa y el framework]

Estructura generada:

```
A1T4_FreeRTOS_WS2812B/
├── include/          cabeceras propias (vacía)
├── lib/              librerías privadas (vacía)
├── src/
│   ├── main.cpp      programa final (FreeRTOS + arcoíris)
│   └── diagnostico/  sketch de pruebas para el simulador
├── test/             pruebas unitarias (vacía)
├── platformio.ini    configuración del proyecto
├── diagram.json      circuito de Wokwi
└── wokwi.toml        configuración de Wokwi (qué firmware simular)
```

### 3.3 Instalación de librerías

Desde **PIO Home → Libraries** se buscó cada librería y se usó **Add to Project**. Con eso, PlatformIO agrega la dependencia en `platformio.ini`:

```ini
[env:bluepill_f103c8]
platform = ststm32
board = bluepill_f103c8
framework = arduino
lib_deps =
	stm32duino/STM32duino FreeRTOS@^10.3.3
	adafruit/Adafruit NeoPixel@^1.12.0
build_src_filter = +<*> -<diagnostico/>
```

- `lib_deps`: PlatformIO descarga las librerías en `.pio/libdeps/` al compilar.
- `^10.3.3`: acepta cualquier versión compatible 10.x.x igual o mayor.
- `build_src_filter`: excluye la carpeta de diagnóstico del programa final (ver sección 8).

[CAPTURA: platformio.ini con las librerías]

[CAPTURA: PIO Home → Libraries mostrando STM32duino FreeRTOS]

### 3.4 Compilar

Botón **✓ Build** de la barra inferior, o en la terminal de PlatformIO:

```
pio run
```

Resultado obtenido:

```
RAM:   [=         ]   8.4% (used 1728 bytes from 20480 bytes)
Flash: [===       ]  31.5% (used 20668 bytes from 65536 bytes)
[SUCCESS]
```

[CAPTURA: terminal con la compilación SUCCESS]

## 4. Explicación del código (`src/main.cpp`)

### 4.1 Librerías y configuración

```cpp
#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <Adafruit_NeoPixel.h>

#define LED_PIN        PA7
#define NUM_LEDS       30
#define BRIGHTNESS     80
#define HEARTBEAT_PIN  PC13
```

- `STM32FreeRTOS.h` incluye el kernel FreeRTOS adaptado al núcleo STM32duino (tareas, `vTaskDelay`, secciones críticas, etc.).
- `Adafruit_NeoPixel.h` genera la señal serie de 800 kHz que entienden los WS2812B.
- `BRIGHTNESS = 80` (de 255) limita la corriente de la tira (sección 6).
- `PC13` es el LED integrado de la Blue Pill; enciende con nivel **bajo**.

```cpp
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
```

Crea el objeto de la tira: 30 LEDs en PA7. `NEO_GRB` indica que el WS2812B recibe los colores en orden verde-rojo-azul, y `NEO_KHZ800` que usa el protocolo de 800 kHz.

### 4.2 Tarea `TaskRainbow` (arcoíris)

```cpp
static void TaskRainbow(void *pvParameters) {
  uint16_t firstHue = 0;
  for (;;) {
    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      uint16_t hue = firstHue + (uint16_t)((uint32_t)i * 65536UL / NUM_LEDS);
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue)));
    }
    taskENTER_CRITICAL();
    strip.show();
    taskEXIT_CRITICAL();
    firstHue += HUE_STEP;
    vTaskDelay(pdMS_TO_TICKS(RAINBOW_DELAY_MS));
  }
}
```

- **Firma de una tarea**: en FreeRTOS una tarea es una función `void f(void *)` que **nunca retorna**, por eso el `for (;;)`.
- **Rueda de color**: Adafruit NeoPixel representa el tono (*hue*) con 16 bits (0–65535 = una vuelta completa). Cada LED recibe un tono separado por `65536 / 30`, así que la tira muestra el arcoíris completo.
- **`ColorHSV(hue)`**: convierte un color HSV (tono, saturación, valor) a RGB empaquetado en 32 bits. Sin más parámetros usa saturación y brillo máximos (255).
- **`gamma32(color)`**: aplica corrección gamma a cada canal. El ojo humano no percibe el brillo de forma lineal: sin corrección, los colores intermedios se ven "lavados" y los degradados poco uniformes.
- **`firstHue += 256`**: en cada cuadro el arcoíris se desplaza. Como `firstHue` es de 16 bits, al pasar de 65535 vuelve a 0 sin saltos visibles, porque la rueda es circular.
- **`strip.show()` en sección crítica**: en STM32, la librería genera los bits por software. Reprograma el temporizador **SysTick** a un periodo de 1.25 µs y espera activamente sobre su contador. SysTick es también el *tick* de FreeRTOS (y del `HAL_GetTick`), y la librería no deshabilita interrupciones, así que la interrupción del tick podría ejecutarse en cada bit y deformar la señal, o el scheduler podría cambiar de tarea a mitad de la trama. `taskENTER_CRITICAL()` enmascara esas interrupciones durante unos 0.9 ms (30 LEDs × 24 bits × 1.25 µs). Al salir, la librería restaura la configuración original de SysTick.
- **`vTaskDelay(pdMS_TO_TICKS(20))`**: bloquea la tarea 20 ms. A diferencia de `delay()`, no consume CPU: el scheduler ejecuta otras tareas mientras tanto. `pdMS_TO_TICKS` convierte milisegundos a *ticks*; con `configTICK_RATE_HZ = 1000`, 1 tick = 1 ms. Resultado: unos 50 cuadros por segundo.

### 4.3 Tarea `TaskHeartbeat` (latido)

```cpp
static void TaskHeartbeat(void *pvParameters) {
  pinMode(HEARTBEAT_PIN, OUTPUT);
  uint32_t count = 0;
  for (;;) {
    digitalWrite(HEARTBEAT_PIN, !digitalRead(HEARTBEAT_PIN));
    if ((++count % 2) == 0) { Serial.print("Latido #"); Serial.println(count / 2); }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}
```

Invierte PC13 cada 500 ms, es decir, un parpadeo por segundo, e imprime un mensaje por segundo en el puerto serie. Sirve como indicador visible de que el scheduler sigue funcionando aunque la tira falle.

### 4.4 `setup()` y arranque del scheduler

```cpp
void setup() {
  Serial.begin(115200);
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.clear();
  strip.show();
  xTaskCreate(TaskRainbow,   "Rainbow",   256, NULL, 2, NULL);
  xTaskCreate(TaskHeartbeat, "Heartbeat", 256, NULL, 1, NULL);
  vTaskStartScheduler();
  ...
}
void loop() { }
```

- `strip.begin()` configura PA7 como salida; `clear()` + `show()` apagan los LEDs al iniciar.
- **`xTaskCreate(función, nombre, pila, parámetro, prioridad, handle)`**:
  - **Tamaño de pila**: se expresa en **palabras de 32 bits**, no en bytes. 256 palabras = 1 KB por tarea. `TaskRainbow` solo usa variables locales pequeñas. A `TaskHeartbeat` también se le dieron 256 palabras porque `Serial.print` usa más pila que un simple `digitalWrite`. Ambas caben con holgura en los 20 KB de RAM (uso total: 8.4 %).
  - **Prioridades**: en FreeRTOS un número mayor significa más prioridad. El kernel es **expropiativo** (`configUSE_PREEMPTION = 1`): si ambas tareas están listas, corre la de mayor prioridad. `TaskRainbow` (2) tiene prioridad sobre `TaskHeartbeat` (1) porque su temporización es la que se nota a simple vista. Como pasa casi todo el tiempo bloqueada en `vTaskDelay`, el latido se ejecuta sin problema.
- **`vTaskStartScheduler()`**: entrega el control a FreeRTOS y **no regresa**. Por eso `loop()` queda vacío. Si regresara, significaría que no hubo memoria para crear las tareas internas, y el programa lo reporta por Serial.

## 5. Problema con FastLED y decisión de usar Adafruit NeoPixel

Inicialmente se intentó usar **FastLED 3.10.x**, pero no compila en esta combinación por dos motivos:

1. **Conflicto con CMSIS-RTOS**: cuando FastLED detecta un RTOS, crea un *mutex* usando `osMutexDef_t` y espera que esa estructura tenga un campo `mutex`. El `cmsis_os.h` que incluye STM32duino FreeRTOS define esa estructura solo con un campo `dummy`, así que la compilación falla.
2. **Pin PA7**: en el núcleo STM32duino, los pines con función analógica se definen con macros que, en esta compilación, toman el valor `0xC7` (199), que FastLED no acepta como número de pin. Como FastLED resuelve el pin en tiempo de compilación con plantillas (`FastPin<199>`), la plantilla no existe y la compilación falla.

**Decisión**: usar **Adafruit NeoPixel**. Recibe el pin en tiempo de ejecución y lo traduce con `digitalPinToPinName()`, que sí entiende las macros analógicas. Además, no depende de CMSIS-RTOS. Las funciones `ColorHSV` y `gamma32` cubren lo necesario para la animación.

[CAPTURA: error de compilación de FastLED (opcional)]

## 6. Circuito

| Señal | Blue Pill | WS2812B (LED 1) |
|---|---|---|
| Datos | PA7 | DIN |
| Alimentación | 5V | VDD |
| Tierra | GND | VSS |
| (cadena) | — | DOUT del LED *n* → DIN del LED *n+1* |
| Serie (monitor) | PA9 (TX) / PA10 (RX) | — |

Los WS2812B forman una cadena: cada LED toma los primeros 24 bits que recibe (sus colores G, R, B), y retransmite el resto por DOUT al siguiente LED. Un nivel bajo de más de 50 µs (*reset*) indica que la trama terminó y todos los LEDs muestran su color al mismo tiempo.

**Protocolo (800 kHz)**: cada bit dura 1.25 µs. Un "0" es ~0.4 µs en alto y el resto en bajo; un "1" es ~0.8 µs en alto y el resto en bajo. Esta exigencia de tiempo (±150 ns) es la razón por la que la señal se genera con un temporizador o con un contador de ciclos.

**Consideraciones para el montaje real** (no aplican en el simulador):

- Corriente: cada LED consume hasta ~60 mA en blanco a brillo máximo, es decir hasta 1.8 A para 30 LEDs. La tira debe alimentarse con una fuente externa de 5 V y GND común con la Blue Pill, no desde el pin 5V de la placa (que viene del USB, ≤ 500 mA). El brillo de 80/255 y el arcoíris (nunca blanco) reducen bastante el consumo.
- Nivel lógico: el STM32 entrega 3.3 V y el WS2812B a 5 V espera un alto de al menos 0.7 × 5 V = 3.5 V. Suele funcionar, pero lo confiable es usar un convertidor de nivel (por ejemplo 74HCT125).
- Resistencia de 330 Ω en serie con DIN y un capacitor de 1000 µF entre 5 V y GND al inicio de la tira.

[CAPTURA: diagrama del circuito en Wokwi]

## 7. Simulación con Wokwi

1. En VS Code instalar la extensión **Wokwi Simulator**.
2. `F1` → **Wokwi: Request a New License** y activar la licencia gratuita en el navegador.
3. El archivo `wokwi.toml` indica qué firmware simular:

```toml
[wokwi]
version = 1
firmware = '.pio/build/bluepill_f103c8/firmware.bin'
elf = '.pio/build/bluepill_f103c8/firmware.elf'
```

4. `diagram.json` describe el circuito: una `board-stm32-bluepill` y 30 `wokwi-neopixel` encadenados (DOUT → DIN), con DIN del primero en `bluepill:A7`, VDD en `bluepill:5V.1` y VSS en `bluepill:GND.1`. Además, `bluepill:A9`/`A10` se conectan a `$serialMonitor` para ver la salida de `Serial` en la terminal de Wokwi.
5. Compilar con PlatformIO y luego `F1` → **Wokwi: Start Simulator**.

[CAPTURA: simulación en ejecución (reloj avanzando, PC13 parpadeando)]

[CAPTURA: terminal serie de Wokwi con los mensajes "Latido #n"]

## 8. Problema abierto: los LEDs no encienden en el simulador

### 8.1 Síntoma

En Wokwi el programa corre: el reloj de simulación avanza y PC13 parpadea desde una tarea de FreeRTOS, pero **los 30 LEDs permanecen apagados**.

### 8.2 Análisis

- La hipótesis inicial era que la temporización por ciclos (DWT) de Adafruit NeoPixel no se simulaba. Al revisar el código fuente de la librería (v1.15.6) se encontró que **en STM32 no usa DWT, sino SysTick**: pone `SysTick->LOAD` a 90 ciclos (1.25 µs a 72 MHz) y compara `SysTick->VAL` en un ciclo de espera activa, **sin deshabilitar interrupciones**. Por lo tanto, la interrupción de SysTick se dispara en cada bit enviado.
- Según la documentación de la placa Blue Pill en Wokwi (https://docs.wokwi.com/parts/board-stm32-bluepill), el simulador implementa núcleo Cortex-M3, SysTick, GPIO, timers, SPI, USART, I2C y DWT; **DMA no está implementado** y el ADC es parcial. Por eso la técnica habitual en hardware real (timer PWM + DMA) no es una opción en el simulador.
- El hecho de que el monitor serie no mostrara nada se debía a que `diagram.json` no tenía conexión a `$serialMonitor`. Ya se agregó (PA9/PA10).

### 8.3 Variantes de prueba

Para aislar la causa se creó `src/diagnostico/diag_neopixel.cpp`, un sketch **sin FreeRTOS** que pone los 30 LEDs en rojo. Después de cada envío, invierte PC13 e imprime `show() terminado #n` por Serial. Si PC13 deja de parpadear, el envío se quedó bloqueado. Cada variante es un entorno de `platformio.ini`:

| Entorno | Qué cambia | Pin en `diagram.json` |
|---|---|---|
| `diag_v1_pb12` | NeoPixel sin cambios, pin digital PB12 | `bluepill:B12` |
| `diag_v1_pa7` | NeoPixel sin cambios, pin PA7 | `bluepill:A7` |
| `diag_v2_pa7` | NeoPixel con `noInterrupts()` alrededor de `show()` | `bluepill:A7` |
| `diag_v3_pa7` | Controlador propio por *bit-banging* con el contador de ciclos `DWT->CYCCNT` e interrupciones apagadas | `bluepill:A7` |
| `diag_v4_spi_pa7` | Señal generada por **SPI1** (MOSI = PA7) a 2.25 MHz: cada bit WS2812 se codifica como 3 bits SPI (`100` = 0, `110` = 1), sin DMA | `bluepill:A7` |

Cómo ejecutar una variante:

1. Compilar: `pio run -e diag_v2_pa7` (por ejemplo).
2. En `wokwi.toml` cambiar `bluepill_f103c8` por el nombre del entorno en las dos rutas.
3. Si la variante usa otro pin, cambiarlo en la primera conexión de `diagram.json`.
4. `F1` → **Wokwi: Start Simulator** y observar los LEDs, PC13 y la terminal serie.
5. Al terminar, regresar `wokwi.toml` a `bluepill_f103c8`.

Otra variante considerada y descartada: **otra versión de Adafruit NeoPixel**. La rutina para STM32 (SysTick) es la misma en las versiones recientes, así que no cambia el mecanismo que se está probando.

### 8.4 Resultados

Las 5 variantes **compilan correctamente**. La observación en el simulador se hace manualmente en VS Code:

| # | Prueba | Compila | LEDs en Wokwi | PC13 / Serial |
|---|---|---|---|---|
| 0 | Programa final, PA7, LEDs a 5 V | Sí | No encienden | PC13 parpadea |
| 0b | Programa final, PA7, LEDs a 3.3 V | Sí | No encienden | PC13 parpadea |
| 1 | `diag_v1_pb12` | Sí | [RESULTADO] | [RESULTADO] |
| 2 | `diag_v1_pa7` | Sí | [RESULTADO] | [RESULTADO] |
| 3 | `diag_v2_pa7` | Sí | [RESULTADO] | [RESULTADO] |
| 4 | `diag_v3_pa7` | Sí | [RESULTADO] | [RESULTADO] |
| 5 | `diag_v4_spi_pa7` | Sí | [RESULTADO] | [RESULTADO] |

[CAPTURA: resultado de cada variante en Wokwi]

### 8.5 Interpretación

- Si **ninguna** variante enciende los LEDs, ni siquiera las que no dependen de SysTick (3, DWT) o del *bit-banging* (4, SPI), la causa más probable es una **limitación del soporte de STM32 en Wokwi** para el componente NeoPixel. El programa final se mantiene igual porque es correcto para el hardware real.
- Si **solo** encienden la 2 y/o la 3, el problema era la interrupción de SysTick a mitad de la trama. El programa final ya incluye esa corrección (`taskENTER_CRITICAL()` alrededor de `show()`).
- Si **solo** enciende la 4, el simulador interpreta bien la señal del periférico SPI pero no el *bit-banging*. En ese caso, se puede portar el controlador SPI al programa final.

## 9. Control de versiones (Git)

Historial de commits:

```
Crear proyecto PlatformIO para la Blue Pill (STM32F103C8, STM32duino)
Agregar librerías STM32duino FreeRTOS y Adafruit NeoPixel
Programa FreeRTOS: arcoíris en 30 LEDs WS2812B y latido en PC13
Agregar simulación en Wokwi: Blue Pill con 30 NeoPixel en cadena
Ajustes de simulación: monitor serie y variantes de diagnóstico WS2812B
Documentación: README y PDF de la práctica
```

`.gitignore` excluye `.pio/` (compilados y librerías descargadas, que se regeneran) y `.vscode/` (archivos generados con rutas absolutas de la computadora local), excepto `.vscode/extensions.json`, que recomienda instalar PlatformIO.

Para publicar en GitHub (después de crear un repositorio vacío):

```
git remote add origin https://github.com/USUARIO/A1T4_FreeRTOS_WS2812B.git
git push -u origin main
```

[CAPTURA: historial de commits (git log o vista de Git en VS Code)]

[CAPTURA: repositorio publicado en GitHub]

## 10. Conclusiones

- PlatformIO simplifica el ambiente de desarrollo para microcontroladores: con `platformio.ini` quedan fijadas la placa, el framework y las versiones de las librerías, y cualquier persona puede reproducir la compilación con `pio run`.
- FreeRTOS permite dividir el programa en tareas independientes con prioridades. `vTaskDelay` cede la CPU en lugar de bloquearla, por eso la animación y el latido conviven sin que una tarea frene a la otra.
- Los dispositivos con temporización estricta (WS2812B) interactúan con el RTOS. La librería reutiliza SysTick, el mismo temporizador del tick de FreeRTOS, así que fue necesario proteger el envío con una sección crítica corta (~0.9 ms, menos de un tick).
- Elegir una librería también implica revisar su compatibilidad con el resto del sistema. FastLED, aunque es más popular, no compiló con el CMSIS-OS de STM32duino ni con el pin PA7; Adafruit NeoPixel sí.
- El simulador es útil para validar la lógica (tareas, GPIO, puerto serie), pero su soporte de periféricos para STM32 es parcial. En este proyecto los LEDs no encendieron en Wokwi con el programa final, y las variantes de la sección 8 sirven para delimitar si se trata de una limitación del simulador. El resultado definitivo de la tira solo se puede confirmar con hardware real.
