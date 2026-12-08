# A1T4 – Animación WS2812B con FreeRTOS en STM32 (Blue Pill)

Práctica: **ambientes de programación usando un RTOS**. Proyecto en C++ con VS Code + PlatformIO que, sobre un STM32F103C8 ("Blue Pill") con el framework STM32duino, ejecuta dos tareas de FreeRTOS: una anima un arcoíris en una tira de 30 LEDs WS2812B y otra hace parpadear el LED integrado de la placa. Incluye además una versión de la misma animación adaptada al simulador Wokwi.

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
| Adafruit NeoPixel `^1.12.0` (se instaló la 1.15.6) | Colores (HSV, gamma) y control de LEDs WS2812B |
| Extensión Wokwi Simulator (licencia gratuita) | Simulación del circuito |
| `arm-none-eabi-gdb` (incluido en PlatformIO) | Depuración del firmware dentro de Wokwi |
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

Estructura final del proyecto:

```
A1T4_FreeRTOS_WS2812B/
├── include/              cabeceras propias (vacía)
├── lib/
│   └── WS2812_SPI/       controlador WS2812B por SPI (para Wokwi)
├── src/
│   ├── main.cpp          PROGRAMA FINAL: FreeRTOS + arcoíris (placa real)
│   ├── simulacion/       misma animación adaptada a Wokwi
│   └── diagnostico/      sketch de pruebas usado para encontrar el problema
├── test/                 pruebas unitarias (vacía)
├── docs/                 PDF de la documentación y script para generarlo
├── platformio.ini        configuración del proyecto
├── diagram.json          circuito de Wokwi
└── wokwi.toml            configuración de Wokwi (qué firmware simular)
```

### 3.3 Instalación de librerías

Desde **PIO Home → Libraries** se buscó cada librería y se usó **Add to Project**. Con eso, PlatformIO agrega la dependencia en `platformio.ini`:

```ini
[platformio]
default_envs = bluepill_f103c8, wokwi

[env:bluepill_f103c8]
platform = ststm32
board = bluepill_f103c8
framework = arduino
lib_deps =
	stm32duino/STM32duino FreeRTOS@^10.3.3
	adafruit/Adafruit NeoPixel@^1.12.0
build_src_filter = +<*> -<diagnostico/> -<simulacion/>

[env:wokwi]
platform = ststm32
board = bluepill_f103c8
framework = arduino
lib_deps = adafruit/Adafruit NeoPixel@^1.12.0
build_src_filter = -<*> +<simulacion/>
```

- `lib_deps`: PlatformIO descarga las librerías en `.pio/libdeps/` al compilar.
- `^10.3.3`: acepta cualquier versión compatible 10.x.x igual o mayor.
- Hay dos **entornos**. `bluepill_f103c8` compila el programa final para la placa real y `wokwi` compila la versión para el simulador (sección 8.5). `build_src_filter` elige qué carpetas de `src/` entran en cada uno.
- El archivo también define entornos `diag_*`, usados solo para el diagnóstico (sección 8.3).

[CAPTURA: platformio.ini con las librerías]

[CAPTURA: PIO Home → Libraries mostrando STM32duino FreeRTOS]

### 3.4 Compilar

Botón **✓ Build** de la barra inferior (compila los dos entornos), o en la terminal de PlatformIO:

```
pio run
```

Resultado obtenido:

```
bluepill_f103c8  RAM 8.4 % (1728 B)   Flash 31.5 % (20668 B)   SUCCESS
wokwi            RAM 10.6 % (2176 B)  Flash 25.0 % (16400 B)   SUCCESS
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

### 4.2 Envío a la tira: `showStrip()`

```cpp
static void showStrip() {
  noInterrupts();
  strip.show();
  interrupts();
}
```

En STM32, Adafruit NeoPixel genera los bits por software. Reprograma el temporizador **SysTick** a un periodo de 1.25 µs y espera activamente sobre su contador. SysTick es también el *tick* de FreeRTOS y del HAL de STM32, y la librería no deshabilita interrupciones. Si no se hiciera nada, la interrupción de SysTick se dispararía en cada bit y deformaría la señal. Antes de arrancar el scheduler, además, SysTick tiene la prioridad más alta del sistema. Por eso el envío se hace con las interrupciones deshabilitadas, durante unos 0.9 ms (30 LEDs × 24 bits × 1.25 µs), que es menos de un tick de FreeRTOS (1 ms). Al terminar, la librería restaura la configuración original de SysTick.

### 4.3 Tarea `TaskRainbow` (arcoíris)

```cpp
static void TaskRainbow(void *pvParameters) {
  uint16_t firstHue = 0;
  for (;;) {
    for (uint16_t i = 0; i < NUM_LEDS; i++) {
      uint16_t hue = firstHue + (uint16_t)((uint32_t)i * 65536UL / NUM_LEDS);
      strip.setPixelColor(i, strip.gamma32(strip.ColorHSV(hue)));
    }
    showStrip();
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
- **`vTaskDelay(pdMS_TO_TICKS(20))`**: bloquea la tarea 20 ms. A diferencia de `delay()`, no consume CPU: el scheduler ejecuta otras tareas mientras tanto. `pdMS_TO_TICKS` convierte milisegundos a *ticks*; con `configTICK_RATE_HZ = 1000`, 1 tick = 1 ms. Resultado: unos 50 cuadros por segundo.

### 4.4 Tarea `TaskHeartbeat` (latido)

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

### 4.5 `setup()` y arranque del scheduler

```cpp
void setup() {
  Serial.begin(115200);
  strip.begin();
  strip.setBrightness(BRIGHTNESS);
  strip.clear();
  showStrip();
  xTaskCreate(TaskRainbow,   "Rainbow",   256, NULL, 2, NULL);
  xTaskCreate(TaskHeartbeat, "Heartbeat", 256, NULL, 1, NULL);
  vTaskStartScheduler();
  ...
}
void loop() { }
```

- `strip.begin()` configura PA7 como salida; `clear()` + `showStrip()` apagan los LEDs al iniciar.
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

**Protocolo (800 kHz)**: cada bit dura 1.25 µs. Un "0" es ~0.4 µs en alto y el resto en bajo; un "1" es ~0.8 µs en alto y el resto en bajo. Esta exigencia de tiempo (±150 ns) es la razón por la que la señal se genera con un temporizador o con un periférico del microcontrolador.

**Consideraciones para el montaje real** (no aplican en el simulador):

- Corriente: cada LED consume hasta ~60 mA en blanco a brillo máximo, es decir hasta 1.8 A para 30 LEDs. La tira debe alimentarse con una fuente externa de 5 V y GND común con la Blue Pill, no desde el pin 5V de la placa (que viene del USB, ≤ 500 mA). El brillo de 80/255 y el arcoíris (nunca blanco) reducen bastante el consumo.
- Nivel lógico: el STM32 entrega 3.3 V y el WS2812B a 5 V espera un alto de al menos 0.7 × 5 V = 3.5 V. Suele funcionar, pero lo confiable es usar un convertidor de nivel (por ejemplo 74HCT125).
- Resistencia de 330 Ω en serie con DIN y un capacitor de 1000 µF entre 5 V y GND al inicio de la tira.

[CAPTURA: diagrama del circuito en Wokwi]

## 7. Simulación con Wokwi

1. En VS Code instalar la extensión **Wokwi Simulator**.
2. `F1` → **Wokwi: Request a New License** y activar la licencia gratuita en el navegador.
3. El archivo `wokwi.toml` indica qué firmware simular. Apunta al entorno `wokwi` (sección 8.5):

```toml
[wokwi]
version = 1
firmware = '.pio/build/wokwi/firmware.bin'
elf = '.pio/build/wokwi/firmware.elf'
```

4. `diagram.json` describe el circuito: una `board-stm32-bluepill` y 30 `wokwi-neopixel` encadenados (DOUT → DIN), con DIN del primero en `bluepill:A7`, VDD en `bluepill:5V.1` y VSS en `bluepill:GND.1`. Además, `bluepill:A9`/`A10` se conectan a `$serialMonitor` para ver la salida de `Serial` en la terminal de VS Code.
5. Compilar con **✓ Build** y luego `F1` → **Wokwi: Start Simulator**. Si la pestaña del simulador ya estaba abierta, cerrarla antes, para que vuelva a leer `wokwi.toml`.

Resultado: el arcoíris recorre los 30 LEDs, PC13 parpadea una vez por segundo y la terminal muestra `Latido #1`, `Latido #2`, …

[CAPTURA: simulación con el arcoíris en los 30 LEDs]

[CAPTURA: terminal serie de Wokwi con los mensajes "Latido #n"]

## 8. Problema en el simulador: diagnóstico y solución

### 8.1 Síntoma

Con el programa de FreeRTOS, en Wokwi el reloj de simulación avanzaba, pero **los 30 LEDs no encendían**, PC13 se quedaba fijo y la terminal no mostraba nada. Cambiar la alimentación de los LEDs (5 V o 3.3 V) no cambió nada.

### 8.2 Método de diagnóstico

1. **Monitor serie**: `diagram.json` no tenía conexión a `$serialMonitor`. Se conectaron PA9/PA10 y desde entonces se pudieron ver mensajes.
2. **Mensajes de rastreo**: se imprimió cada paso del arranque. Para que salieran aunque el sistema fallara, se escribieron directo al registro `USART1->DR`, sin interrupciones.
3. **Depurador GDB**: Wokwi tiene un servidor GDB (`gdbServerPort = 3333` en `wokwi.toml`). Con `arm-none-eabi-gdb`, que viene con PlatformIO, se conectó al simulador en ejecución para ver en qué instrucción estaba el CPU, los registros y las variables de FreeRTOS.
4. **Revisión del código fuente** de Adafruit NeoPixel 1.15.6, de STM32duino FreeRTOS y del núcleo STM32duino.

### 8.3 Pruebas realizadas y resultados

Para aislar las causas se creó `src/diagnostico/diag_neopixel.cpp`, un sketch **sin FreeRTOS** que pone los 30 LEDs en rojo. Después de cada envío, invierte PC13 e imprime `show() terminado #n`. Cada variante se compila con su propio entorno `diag_*` de `platformio.ini`.

| # | Prueba | Resultado en Wokwi |
|---|---|---|
| 0 | Programa FreeRTOS original, PA7, LEDs a 5 V y a 3.3 V | No encienden; no hay salida serie |
| 1 | Programa FreeRTOS con rastreo | `setup()` completo; se detiene en `vTaskStartScheduler()`; ninguna tarea imprime |
| 2 | Lectura de los bits de prioridad del NVIC (igual que FreeRTOS) | Lee `0x00` (un STM32F1 real lee `0xF0`) → falla un `configASSERT` |
| 3 | FreeRTOS con `configASSERT` desactivado | Sigue sin arrancar tareas (ver 8.4, causa 1) |
| 4 | `diag_v2_pa7`: NeoPixel con `noInterrupts()` | `show()` nunca termina; PC13 no parpadea (ver 8.4, causa 2) |
| 5 | `diag_v5_pa7`: NeoPixel apagando solo la interrupción de SysTick (`TICKINT`) | `show()` termina y PC13 parpadea, pero **los LEDs no encienden** |
| 6 | `diag_v4_spi_pa7`: SPI con 3 bits SPI por bit | **Encienden**, pero con colores equivocados que se repiten y los últimos apagados |
| 7 | `diag_v4_spi_pa7`: SPI con 4 bits SPI por bit | ✅ **Los 30 LEDs en rojo** |

Otras variantes preparadas: `diag_v1_pb12` (pin digital PB12), `diag_v1_pa7` y `diag_v3_pa7` (bit-banging con el contador de ciclos DWT). No hizo falta probarlas, porque el SPI resolvió el problema y las causas ya estaban identificadas.

[CAPTURA: variante SPI de 3 bits con colores corridos]

[CAPTURA: variante SPI de 4 bits con los 30 LEDs en rojo]

### 8.4 Causas encontradas (limitaciones del simulador para STM32)

**Causa 1 – FreeRTOS no puede arrancar tareas en Wokwi.** Para arrancar la primera tarea, FreeRTOS ejecuta `svc 0`. El manejador `SVC_Handler` carga el contexto de la tarea y termina con `bx lr`, con `lr = 0xFFFFFFFD`. En un Cortex-M3, ese valor (*EXC_RETURN*) significa "regresa a modo hilo usando la **pila de proceso (PSP)**". Con GDB se observó lo siguiente:

- `r10` y `r11` valían `0xA5A5A5A5`, el patrón con que FreeRTOS llena la pila de cada tarea nueva. Eso prueba que `SVC_Handler` sí se ejecutó.
- Aun así, el CPU regresó a la instrucción siguiente a la llamada (`prvPortStartFirstTask()` en `xPortStartScheduler()`), usando la pila principal, y terminó en `prvTaskExitError()`.
- El contador `xTickCount` avanzaba (4001 → 9367), así que SysTick funcionaba, pero ninguna tarea se ejecutaba jamás.

Conclusión: el simulador no implementa el regreso de excepción a la pila PSP, que es un mecanismo estándar de ARM. FreeRTOS depende de él y no puede funcionar así. En una Blue Pill real este mecanismo existe en el silicio.

**Causa 2 – `cpsid i` no deshabilita interrupciones en Wokwi.** Con GDB se vio que la interrupción de SysTick entraba **en medio de `Adafruit_NeoPixel::show()`**, aunque justo antes se ejecutó `cpsid i` (`noInterrupts()`). Como la librería pone SysTick a 1.25 µs, el CPU pasaba casi todo el tiempo atendiendo SysTick: el contador de ticks del HAL llegó a 2.69 millones en 10 s, cuando deberían ser unos 10,000. Por eso `show()` no terminaba.

**Causa 3 – La señal por software de Adafruit NeoPixel no es válida en Wokwi.** Aun evitando la interrupción (prueba 5), los LEDs simulados no reconocen la señal. La librería mide los tiempos con el contador de SysTick, y el simulador no reproduce esa temporización con suficiente exactitud para el WS2812B.

**Detalle del SPI de 3 bits (prueba 6):** codificar cada bit del WS2812 con 3 bits SPI hace que algunos bits queden partidos entre dos bytes. Entre byte y byte, el SPI hace una pausa con la línea en el nivel del último bit. Si ese nivel es alto, el pulso se alarga y un "0" se lee como "1". Con 4 bits SPI por bit (`1000` = 0, `1100` = 1), cada byte termina en bajo y las pausas solo alargan la parte baja del bit, que el WS2812 tolera.

### 8.5 Solución: versión para el simulador

Como la causa 1 no se puede resolver desde el código, el proyecto quedó con dos programas:

| Entorno | Archivo | Para qué | Cómo envía a la tira | Multitarea |
|---|---|---|---|---|
| `bluepill_f103c8` | `src/main.cpp` | **Entrega / placa real** | Adafruit NeoPixel (`show()`) | FreeRTOS (2 tareas) |
| `wokwi` | `src/simulacion/arcoiris_wokwi.cpp` | Demostración en Wokwi | SPI1 (`lib/WS2812_SPI`) | Cooperativa con `millis()` |

La versión de simulación hace **la misma animación** (mismos 30 LEDs, brillo 80, `ColorHSV` + `gamma32`, 20 ms por cuadro, latido de 500 ms). Sigue usando Adafruit NeoPixel para calcular los colores: el buffer `strip.getPixels()` ya está en orden GRB y con el brillo aplicado. Solo cambia el envío, que hace `ws2812SpiShow()`. Las dos "tareas" se turnan en `loop()`:

```cpp
void loop() {
  uint32_t now = millis();
  if (now - lastRainbow >= RAINBOW_DELAY_MS) { lastRainbow = now; rainbowStep(); }
  if (now - lastHeartbeat >= HEARTBEAT_MS)   { lastHeartbeat = now; heartbeatStep(); }
}
```

Controlador SPI (`lib/WS2812_SPI/src/WS2812_SPI.cpp`): SPI1 a 72 MHz / 32 = **2.25 MHz**, es decir 444 ns por bit SPI. Un "0" queda en 444 ns en alto y un "1" en 889 ns en alto, dentro de lo que pide el WS2812B. Al final se envían 32 bytes en cero (~114 µs en bajo) como señal de *reset*. Se usa SPI por *polling*, sin DMA, porque Wokwi no simula DMA en la Blue Pill.

**Resultado verificado en Wokwi:** el arcoíris recorre los 30 LEDs, PC13 parpadea y la terminal imprime los latidos.

**Lo que no se pudo verificar:** el programa con FreeRTOS (`src/main.cpp`) compila sin errores, pero no se ha probado en una placa física. Su comportamiento en hardware real queda pendiente de comprobar.

## 9. Control de versiones (Git)

Historial de commits:

```
Crear proyecto PlatformIO para la Blue Pill (STM32F103C8, STM32duino)
Agregar librerías STM32duino FreeRTOS y Adafruit NeoPixel
Programa FreeRTOS: arcoíris en 30 LEDs WS2812B y latido en PC13
Agregar simulación en Wokwi: Blue Pill con 30 NeoPixel en cadena
Ajustes de simulación: monitor serie y variantes de diagnóstico WS2812B
Documentación: README y PDF de la práctica
Enviar a la tira con interrupciones deshabilitadas
Versión para Wokwi: arcoíris sin FreeRTOS con envío por SPI
Documentación: causa del problema en Wokwi y solución por SPI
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

- PlatformIO simplifica el ambiente de desarrollo para microcontroladores: con `platformio.ini` quedan fijadas la placa, el framework, las versiones de las librerías e incluso varias variantes del mismo proyecto (entornos), y cualquier persona puede reproducir la compilación con `pio run`.
- FreeRTOS permite dividir el programa en tareas independientes con prioridades. `vTaskDelay` cede la CPU en lugar de bloquearla, por eso la animación y el latido conviven sin que una tarea frene a la otra.
- Los dispositivos con temporización estricta (WS2812B) interactúan con el RTOS. La librería reutiliza SysTick, el mismo temporizador del tick de FreeRTOS, así que fue necesario hacer el envío con las interrupciones deshabilitadas durante menos de 1 ms.
- Elegir una librería también implica revisar su compatibilidad con el resto del sistema. FastLED, aunque es más popular, no compiló con el CMSIS-OS de STM32duino ni con el pin PA7; Adafruit NeoPixel sí.
- Un simulador no es el hardware. Wokwi permitió validar la lógica, el circuito y la animación, pero su soporte de STM32 no implementa mecanismos del Cortex-M3 de los que depende FreeRTOS (regreso a la pila PSP) ni el bloqueo de interrupciones con `cpsid i`. Encontrarlo requirió un método sistemático: monitor serie, mensajes de rastreo, depurador GDB y variantes de prueba que cambiaban una sola cosa a la vez.
- Usar un periférico de hardware (SPI) en lugar de generar la señal por software hizo que la animación funcionara en el simulador, y además es una técnica común en proyectos reales con WS2812B.
