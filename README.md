# Arduino projects

Eight projects on an **Arduino UNO R3**, from a blinking LED to a telemetry system in which the board
publishes its readings over the serial port and a separate program, on another machine and in another
language, receives and analyzes them.

Each sketch documents, in its header, why it is solved that way: what was researched, what was tried and
what failed. Comments, serial messages and reports are in English; variable, function and file names, and the CSV column and value names the board sends, stay in Spanish.

## The projects

| Folder | What it does |
|---|---|
| [`telemetria_serie/`](telemetria_serie) | The board publishes CSV over serial; it is read from **Python and C#** |
| [`estacion_ambiental/`](estacion_ambiental) | DHT11 + LDR + RGB LED + 16x2 LCD (simulator) |
| [`detector_oscuridad/`](detector_oscuridad) | Photoresistor with hysteresis that emits S.O.S. while there is no light |
| [`sensor_distancia/`](sensor_distancia) | HC-SR04 with two buzzers: one pulses faster as you approach, the other sounds continuously when you stop |
| [`sensor_distancia_servo/`](sensor_distancia_servo) | The same idea driving a servo (simulator) |
| [`sos_morse/`](sos_morse) | S.O.S. in Morse code, LED and buzzer in sync |
| [`melodia_mario/`](melodia_mario) | A melody with the LED following each note |
| [`parpadeo_led/`](parpadeo_led) | Blink an LED: the starting point |

Folders marked as simulator include a `diagram.json` ready to paste into [wokwi.com](https://wokwi.com);
the others run on the real board.

## Engineering notes

### Telemetry: same problem, two languages

It reuses the circuit of `sensor_distancia/` without changes: what is new is that the board also publishes what it
measures. It is a small distributed system: two programs on two machines that share no memory and coordinate only
through messages.

The board measures, sounds an alert and **publishes every reading as CSV over the serial port**. On the
other side, two programs do the same job, one in Python and one in C#. Writing the second reader did not
require touching a single line of firmware: the board publishes and moves on, without knowing who listens.

Two serial-port details that tutorials tend to skip:

- **.NET's `SerialPort` does not raise the DTR signal on its own; pyserial does.** Without
  `DtrEnable = true` the board does not reset on connect, and the reading counter continues from the
  previous session.
- **Flush the buffer *before* waiting for start-up, not after.** Otherwise the header line, which the
  board sends only once, is lost.

Both readers save the CSV and print the same report: time in each zone, time moving and time stopped, how many times
the machine had to stop and which stop was the longest. Both run until **Ctrl+C**.

### Hysteresis: two thresholds instead of one

With a single threshold, a noisy reading near the limit makes the detector enter and leave the alarm
several times per second. `detector_oscuridad/` enters the alarm at 280 and leaves it at 380. The
thresholds were calibrated on the actual circuit: the sketch prints the minimum and maximum it has seen.

### Concurrency without threads

The ATmega328P has one core and no operating system. Still, light must be measured while the S.O.S. plays,
so the alarm stops the moment a lamp turns on. With `delay()` the board would be blocked for about five
seconds per cycle, so **none of the sensor projects call `delay()`**: `loop()` is a scheduler that offers
a turn to each task, and the S.O.S. is a state machine that advances one symbol per pass.

> To be precise: in the HC-SR04 projects `pulseIn()` **does block** while waiting for the echo, up to
> 25 ms per attempt, and the filtered measurement calls it three times. `detector_oscuridad/` is free of blocking:
> `analogRead()` takes about 100 µs and waits for nothing.

### Two versions of some projects

- **Distance:** `sensor_distancia_servo/` is the version with a servo motor and runs in the simulator.
  `sensor_distancia/` is the one that runs on the board, with two buzzers instead of the motor. The goal is the same:
  measure the distance and decide when something must go on or stop.
- **Environment:** `detector_oscuridad/` needs only a photoresistor with a voltage divider and no library.
  `estacion_ambiental/` measures temperature, humidity and light at once and shows them on a display, in the simulator.

## Running

**In the simulator, without hardware:** create an *Arduino UNO* project in [wokwi.com](https://wokwi.com), paste the
`.ino` into the sketch tab and the `diagram.json` into the tab with the same name (the circuit appears already
wired), and press **Start simulation**.

**On the board:** open the `.ino` in the Arduino IDE, select *Arduino UNO* and the port, and upload. For
`telemetria_serie/`, then run on the computer:

```bash
python -m pip install -r telemetria_serie/requirements.txt
python telemetria_serie/lector_distancia.py
```

or the C# version, from `telemetria_serie/LectorDistancia/` with `dotnet run` or by opening `LectorDistancia.sln` in
Visual Studio 2022. Both detect the port, or accept it as an argument (`COM4`). The C# reader also accepts a number of
seconds after which it stops on its own: `dotnet run COM4 30`.

The serial port accepts one program at a time. If the Serial Monitor of the IDE or the other reader is open, the
second one fails with *access denied*.

| Project | Libraries |
|---|---|
| `sensor_distancia_servo` | `Servo` |
| `estacion_ambiental` | `DHT sensor library`, `Adafruit Unified Sensor` |
| `telemetria_serie` | Python: `pyserial`. C#: `System.IO.Ports` (already in the `.csproj`) |
| the rest | none |

`Servo` has to be added from the Library Manager. If compiling the board version asks for a motor library, the open
sketch is the simulator one.

## Tests

The serial parser has offline tests for valid firmware rows, truncated data, non-finite and out-of-range values, and inconsistent state labels. Its test rows are synthetic; no physical sensor capture is included.

```bash
python -m pip install -r telemetria_serie/requirements-dev.txt
python -m pytest -q telemetria_serie/tests
```

The eight sketches compile for the Arduino Uno with Arduino CLI 1.6.1 and the `arduino:avr` 1.8.8 core:

```bash
arduino-cli lib install "DHT sensor library" "Adafruit Unified Sensor" LiquidCrystal Servo Stepper
arduino-cli compile -b arduino:avr:uno sos_morse     # any other sketch folder works the same way
```

The compiled `sos_morse` firmware was also run on the [avr8js](https://github.com/wokwi/avr8js) simulator. It
showed that the gap between letters lasted 4 units instead of the 3 of the Morse standard, and the gap between
messages 8 instead of 7. Both are corrected.

## Hardware notes

- `tone()` uses Timer2, the same timer that drives PWM on pins 3 and 11. That is why the RGB LED in
  `estacion_ambiental` uses pins 5, 6 and 9.
- On the UNO, `tone()` can sound on only one pin at a time, so `sensor_distancia` combines one active and
  one passive buzzer.
- The UNO R3 has no connectivity, so it does not work with Arduino IoT Cloud. It does work with the Cloud Editor to
  compile and upload from the browser.
- The LCD1602 in the kit is parallel, not I2C: it uses `LiquidCrystal` and needs a 10k potentiometer for
  contrast. Without it the screen looks blank and the code seems broken.

## Use of AI

AI assistance (Claude) was used for debugging and documentation. The wiring, threshold calibration and
tests on the board are mine.

## License

MIT. See [LICENSE](LICENSE). Tutorials that some sketches started from are credited in each header.
