# BabyCar: cerebro ESP32 para un carro eléctrico infantil de 12 V

Cambia la electrónica original del carrito por un ESP32 y manéjalo con un control **DualSense** (PS5): arranque suave, freno de verdad, ayuda en subidas, luces y un tablero táctil.

![Vista general](docs/poster.png)

[English](README.md) · [Русский](README.ru.md) · [Українська](README.uk.md)

> **Maneja el adulto, no el niño.** Es un proyecto casero, no un producto certificado. Lee primero [Seguridad](#seguridad).
> Proyecto de aficionados, no oficial, sin relación con Jeep, Sony ni otras marcas.

**Armarlo desde cero, paso a paso:** [English](docs/BUILD.md) · [Русский](docs/BUILD.ru.md).

![Pantalla](docs/display.png)

![Manejo desde el teléfono](docs/phone.png)

## Qué hace

- **Manejo suave:** arranque progresivo, aceleración ajustable y freno con los motores, que sostiene el carro en una pendiente hasta 10 minutos.
- **Manejo desde el teléfono, sin control:** volante a la izquierda, acelerador a la derecha, 4 modos. Máximo media potencia; si se cae el Wi-Fi, el carro frena solo.
- **Modos:** normal, piloto automático (velocidad fija), subida, bajada y SUPER (toda la fuerza, solo con el carro vacío).
- **Dirección con motor** desde la palanca izquierda, con protección del motor al llegar al tope.
- **Luces:** diurnas, emergencia, cola y freno, altas. Cada una con su brillo.
- **Seis animaciones de inicio:** las luces y la pantalla van juntas.
- **Tablero:** velocidad, batería, luces, carga del control y el nombre de tu hijo o hija.
- **Página en el teléfono** por el Wi-Fi del carro: ajustes, calibración, diagnóstico, viajes e historial.
- **Cuatro idiomas** en la pantalla y en la página: español, inglés, ruso y ucraniano.
- **Actualizaciones:** desde el teléfono o por el Wi-Fi de la casa. Siempre pregunta antes de instalar.

## Piezas

| Pieza | Cant. | Para qué |
|---|---|---|
| ESP32 DevKit de 30 pines (ESP32-WROOM) | 1 | controlador principal |
| Pantalla ESP32-2432S028R "CYD" de 2.8" | 1 | tablero y Wi-Fi |
| Driver BTS7960 (IBT-2) | 3 | rueda izquierda, rueda derecha, dirección |
| Módulo MOSFET D4184 | 4 | luces |
| Reductor MP1584, 12 V → 5 V | 2 | uno por cada ESP32 |
| Batería de 12 V (probado con AGM de 12 Ah) | 1 | alimentación |
| Control DualSense | 1 | manejo (recomendado; también sirve el teléfono) |
| Breaker o fusible principal de 25 A | 1 | protege el cableado (14 AWG) |
| Fusibles de 3 A y 1 A | 1 + 1 | luces y pantalla |
| Resistencias de 10 kΩ / 47 kΩ / 4.7 kΩ | 2 / 1 / 2 | EN a tierra, divisor de batería, cables de la pantalla |
| Tarjeta microSD (FAT32) | opcional | va en la pantalla: historial y versiones descargadas. Sin ella también se actualiza |
| Focos T10, tira LED de 12 V, conectores WAGO, cable | — | luces y cableado |

Diagrama (en ruso): [docs/WIRING.ru.md](docs/WIRING.ru.md). Cajas para imprimir: [cases/](cases/).

## Compilar y grabar

1. Instala [arduino-cli](https://arduino.github.io/arduino-cli/) y Python 3.
2. Agrega estas direcciones de placas: `https://espressif.github.io/arduino-esp32/package_esp32_index.json` y `https://raw.githubusercontent.com/ricardoquesada/esp32-arduino-lib-builder/master/bluepad32_files/package_esp32_bluepad32_index.json`.
3. Instala los núcleos `esp32:esp32` (probado con 3.3.13) y `esp32-bluepad32:esp32` (4.1.0), y la biblioteca **LovyanGFX** (1.3.1).
4. Compila desde la raíz del proyecto: `bash tools/build.sh car` y `bash tools/build.sh disp`.
5. La primera vez se graba por USB: agrega el puerto, por ejemplo `bash tools/build.sh car COM3`. Después, desde el teléfono o por el Wi-Fi de la casa.

## Primer arranque

1. **Levanta las ruedas motrices** y no las bajes hasta el último paso.
2. Toca las cruces en la pantalla para calibrar el táctil. Luego elige el idioma.
3. Enciende el Wi-Fi en la pantalla: te muestra la clave de la red **BabyCar**. En el teléfono abre `192.168.4.1`.
4. Vincula el control: Ajustes → Control → Vincular, y mantén **Create + PS**.
5. Haz la calibración de ruedas y luces. Los cables de los motores van en cualquier orden, la calibración los reconoce.
6. Pon el nombre: Servicio → Nombre y clave.
7. Prueba el **STOP** y **apaga el control en marcha**: el carro debe detenerse. Solo entonces bájalo.

## Control

| Botón | Qué hace |
|---|---|
| R2 / L2 | adelante / freno y reversa |
| Palanca izquierda | dirección |
| Options | START / STOP (en un modo: volver al manejo normal) |
| L1 | freno fuerte |
| △ | piloto automático |
| ↑ / ↓ | subida / bajada |
| ↑ mantener 5 s | SUPER, solo con el carro vacío |
| ✕ en STOP | soltar el freno |
| R1 / mantener 2 s | destello / encender altas |
| → / ← | diurnas / emergencia (← mantener 1 s: apagar todo) |

## Seguridad

- Maneja un adulto y camina al lado. Nunca dejes al niño solo en el carro.
- Si el control pierde la señal por 0.5 s, el carro frena con los motores y se detiene.
- El freno con motores **no es un freno de estacionamiento**. Necesita energía y se suelta cuando el carro duerme o se desconecta la batería. En una pendiente, calza las ruedas.
- Pon los fusibles y un cable del calibre adecuado.
- No quites la resistencia de 10 kΩ de EN a tierra: mantiene los motores apagados mientras arranca el ESP32.
- No manejes mientras carga. Después de cada cambio, prueba con las ruedas levantadas.
- Lo armas y lo usas bajo tu propio riesgo. Mira [LICENSE](LICENSE).

## Autor y licencia

Hecho por [matviipng](https://github.com/matviipng/babycar). GPL-3.0 con una condición: el nombre del autor y el enlace al proyecto deben quedar en el código, en la pantalla y en la página del carro, también en equipos que vendas. El comprador debe recibir el código fuente y esta licencia.
