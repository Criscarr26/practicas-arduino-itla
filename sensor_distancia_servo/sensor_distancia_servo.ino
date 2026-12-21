/*
  ============================================================================
  Distance sensor that drives a servo  (simulator)
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.

  ============================================================================
  PRIOR RESEARCH 1: CONTROL STRUCTURES IN ARDUINO
  ============================================================================
  Arduino is C++, so it has the four classic structures. All four are used in
  this program, each one where it belongs:

  if / else if / else -> DECIDE between paths based on a condition.
      Used here to sort the distance into zones. It is the right structure
      when the conditions are RANGES and not exact values.

  switch / case ------> PICK among concrete, discrete values.
      Used here to act on the zone already computed. A switch over an enum
      reads much better than a ladder of six chained ifs, and the compiler
      warns if a case is forgotten.
      Important limitation: switch does NOT take ranges or conditions, only
      constant values. That is why it first decides with if and then acts
      with switch.

  for ----------------> REPEAT a number of times KNOWN in advance.
      Used here to take several sensor samples and keep the median.

  while --------------> REPEAT WHILE a condition holds, without knowing how
      many passes it will take. Used here when sorting the samples and,
      above all, it is worth knowing that Arduino's own loop() is, at heart,
      a "while (true)".

  ============================================================================
  PRIOR RESEARCH 2: RANGE AND OPERATION OF THE HC-SR04
  ============================================================================
  The kit's sensor is the HC-SR04. According to its datasheet:

      Range ......... 2 cm to 400 cm  (4 meters)  <- THE MAXIMUM DISTANCE
      Accuracy ...... about 3 mm
      Angle ......... a cone of about 15 degrees
      Power ......... 5 V, about 15 mA

  HOW IT WORKS (ultrasonic echo, the same principle a bat uses):

    1. A 10-microsecond pulse is sent through the TRIG pin.
    2. The sensor fires 8 bursts of ultrasound at 40 kHz from its emitter.
    3. The sound travels, bounces off the obstacle and returns to the receiver.
    4. The ECHO pin goes high for exactly the time the round trip took.
    5. That time is measured with pulseIn() and converted to distance.

  THE FORMULA AND WHERE IT COMES FROM:

      Sound travels at about 343 m/s in air at 20 degrees, which is
      0.0343 cm per microsecond, or its inverse: 29.1 us per centimeter.

      distancia_cm = (tiempo_us / 29.1) / 2

      It is divided by 2 because the measured time is the ROUND TRIP, and
      we only care about the way there.

  LIMITATIONS WORTH KNOWING:
    - Soft surfaces (fabric, foam) absorb the ultrasound and return no echo:
      the sensor "does not see" a curtain.
    - Angled surfaces bounce the echo off in another direction.
    - The speed of sound depends on temperature, so on a very hot day the
      measurement drifts a little.
    - If no echo comes back, pulseIn() waits until its timeout runs out and
      returns 0. That case has to be handled.

  ============================================================================
  PRIOR RESEARCH 3: STATEMENT TO TURN A MOTOR ON AND OFF
  ============================================================================
  It depends on the type of motor. The three usual cases:

  A) SERVO MOTOR (SG90, the one in the kit) - the one this program uses
       #include <Servo.h>
       Servo miServo;
       miServo.attach(pin);        // on: the servo starts responding
       miServo.write(angulo);      // positions it between 0 and 180 degrees
       miServo.detach();           // OFF: stops sending it pulses

     A servo is not controlled by voltage but by the width of a pulse that
     repeats every 20 ms: 1 ms means 0 degrees and 2 ms means 180 degrees.
     The Servo library generates those pulses behind the scenes.
     Here "rotor on" is shown by sweeping the servo continuously from side
     to side, and "off" with detach() plus write() to the center.

  B) DC MOTOR with an L298N or L293D driver
       digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  // spins
       analogWrite(ENA, velocidad);                      // speed 0-255
       digitalWrite(IN1, LOW);  digitalWrite(IN2, LOW);  // stops

  C) STEPPER MOTOR (28BYJ-48 with ULN2003)
       #include <Stepper.h>
       Stepper motor(2048, 8, 10, 9, 11);
       motor.setSpeed(10);
       motor.step(2048);      // one full turn (NOTE: this BLOCKS)

  NEVER connect a DC motor directly to an Arduino pin. A pin supplies 40 mA
  as an absolute maximum and a motor draws hundreds. A driver, or at least a
  transistor, is always needed.

  ============================================================================
  PRIOR RESEARCH 4: DOES ARDUINO SUPPORT THREADS AND TASKS?
  ============================================================================
  The short answer is NO, and the long one is more interesting.

  The UNO's ATmega328P has a SINGLE core, no operating system and no memory
  management unit. There are no real threads: at any instant only one
  instruction runs.

  But you CAN have CONCURRENCY, which is not the same as parallelism.
  Concurrency is organizing the program so several tasks make progress
  interleaved; parallelism is literally running them at the same time, and
  that needs several cores.

  The three real options on Arduino:

  1. COOPERATIVE MULTITASKING WITH millis()  <- the one this program uses
     No function blocks. Each task checks the clock, asks itself "is it my
     turn yet?", does its work in microseconds and hands control back.
     loop() becomes a scheduler.

  2. INTERRUPTS (attachInterrupt, timers)
     The closest thing to an operating system's preemption: an external
     event stops the main program and runs another routine.

  3. A REAL RTOS
     There is a FreeRTOS port for AVR, and boards like the ESP32 ship with
     FreeRTOS built in and TWO cores, where there is real parallelism.

  WHY THIS PROGRAM REQUIRES IT:
  The program has to do four things with different rhythms AT THE SAME
  TIME: measure the distance, move the servo, blink the LED and beep. If it
  were written with delay(), while the LED waits to blink the sensor would
  be blind and the servo frozen. That is why there is NOT A SINGLE delay()
  in the whole program.

  ============================================================================
  THE FOUR CRITERIA, AND HOW THEIR OVERLAP IS RESOLVED
  ============================================================================
  With a maximum of 400 cm, those percentages give:

      95% = 380 cm      50% = 200 cm      26% = 104 cm
       5% =  20 cm      25% = 100 cm       4% =  16 cm

  The ranges OVERLAP and an interpretation has to be chosen:

    - Criterion 3 (25%-50%) and criterion 4 (4%-26%) overlap between 100
      and 104 cm.
    - Criterion 4 goes down to 4% (16 cm), below the 5% (20 cm) that
      criterion 1 sets as the lower operating limit.

  INTERPRETATION APPLIED, and why:
  zones are checked from MOST urgent (closest) to LEAST urgent. In a
  proximity system, the closer the obstacle the more critical the alarm, so
  the nearest zone wins over the farther one. The result:

      d < 16 cm ............ ALL OFF (outside the useful range, criterion 2)
      16 <= d <= 104 cm .... motor ON + FAST LED blink + siren  (crit. 4)
      104 < d <= 200 cm .... motor ON + SLOW LED blink + beep   (crit. 3)
      200 < d <= 380 cm .... motor ON + LED steadily ON         (crit. 1)
      d > 380 cm ........... ALL OFF (out of range, criterion 2)

  ============================================================================
  WIRING
  ============================================================================
     HC-SR04:  VCC -> 5V     TRIG -> pin 9
               GND -> GND    ECHO -> pin 10
     SG90 servo: red -> 5V,  brown/black -> GND,  orange/yellow -> pin 6
     PASSIVE buzzer: (+) -> pin 8,  (-) -> GND
     LED: the built-in one on pin 13 (optionally an external one with 220 ohm)

  NOTE ON TIMERS: on the UNO the Servo library uses Timer1 and the tone()
  function uses Timer2. They are different, so the servo and the buzzer get
  along fine. Using the Tone library on the wrong pin would cause a conflict.

  POWER WARNING: the SG90 can draw 500 mA peaks when it starts. With a single
  servo, USB is usually enough, but if the board resets on its own, power the
  servo from an external 5 V supply sharing GND.
  ============================================================================
*/

#include <Servo.h>

// ---------------------------------------------------------------------------
// Pin map
// ---------------------------------------------------------------------------
const int PIN_TRIG     = 9;
const int PIN_ECHO     = 10;
const int PIN_SERVO    = 6;
const int PIN_ZUMBADOR = 8;
const int PIN_LED      = 13;

// ---------------------------------------------------------------------------
// Sensor parameters and thresholds derived from the sensor's range
// ---------------------------------------------------------------------------
const float DISTANCIA_MAXIMA = 400.0;   // cm, HC-SR04 datasheet

const float UMBRAL_95 = DISTANCIA_MAXIMA * 0.95;   // 380 cm
const float UMBRAL_50 = DISTANCIA_MAXIMA * 0.50;   // 200 cm
const float UMBRAL_26 = DISTANCIA_MAXIMA * 0.26;   // 104 cm
const float UMBRAL_04 = DISTANCIA_MAXIMA * 0.04;   //  16 cm

// pulseIn timeout. A 400 cm round trip is 800 cm of travel:
// 800 * 29.1 = 23280 us. Rounded up to 25000 to leave some margin.
const unsigned long TIEMPO_LIMITE_ECO = 25000UL;

// ---------------------------------------------------------------------------
// Rhythm of each task (in ms). No delay(): everything is compared with millis().
// ---------------------------------------------------------------------------
const unsigned long PERIODO_MEDICION   = 60;    // the sensor needs >= 50 ms
const unsigned long PERIODO_SERVO      = 15;    // one degree every 15 ms
const unsigned long PARPADEO_LENTO     = 400;   // criterion 3
const unsigned long PARPADEO_RAPIDO    = 100;   // criterion 4
const unsigned long PERIODO_REPORTE    = 500;   // serial monitor

// Buzzer frequencies
const int TONO_LENTO   = 1000;   // simple beep, medium zone
const int TONO_SIRENA_A = 1800;  // two-tone siren, near zone
const int TONO_SIRENA_B = 1200;

// ---------------------------------------------------------------------------
// The four zones, as an enumerated type.
// Naming them instead of using 0, 1, 2, 3 makes the switch readable and avoids
// silly mistakes when comparing.
// ---------------------------------------------------------------------------
enum Zona {
  FUERA_DE_RANGO,   // criterion 2: everything off
  ZONA_LEJANA,      // criterion 1: motor ON, steady LED
  ZONA_MEDIA,       // criterion 3: slow blink + beep
  ZONA_CERCANA      // criterion 4: fast blink + siren
};

// ---------------------------------------------------------------------------
// Program state
// ---------------------------------------------------------------------------
Servo rotor;

float  distancia   = 0;
Zona   zonaActual  = FUERA_DE_RANGO;
Zona   zonaAnterior = FUERA_DE_RANGO;

bool   motorEncendido = false;
int    anguloServo    = 0;
int    pasoServo      = 1;        // +1 or -1, for the back-and-forth sweep

bool   ledEncendido   = false;
bool   sirenaEnTonoA  = false;

// Timestamps of each concurrent task
unsigned long tMedicion = 0;
unsigned long tServo    = 0;
unsigned long tParpadeo = 0;
unsigned long tReporte  = 0;

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(9600);

  pinMode(PIN_TRIG,     OUTPUT);
  pinMode(PIN_ECHO,     INPUT);
  pinMode(PIN_LED,      OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);

  digitalWrite(PIN_TRIG, LOW);

  Serial.println(F("== Distance sensor with servo =="));
  Serial.println(F("Cristian Carrera"));
  Serial.println();
  Serial.println(F("Thresholds computed over a 400 cm maximum range:"));
  Serial.print(F("  95% = ")); Serial.print(UMBRAL_95); Serial.println(F(" cm"));
  Serial.print(F("  50% = ")); Serial.print(UMBRAL_50); Serial.println(F(" cm"));
  Serial.print(F("  26% = ")); Serial.print(UMBRAL_26); Serial.println(F(" cm"));
  Serial.print(F("   4% = ")); Serial.print(UMBRAL_04); Serial.println(F(" cm"));
  Serial.println();

  // The motor has to start up running as soon as the code is uploaded,
  // as long as the distance is in range. It is turned on here and the
  // first measurement decides whether it keeps going.
  encenderMotor();
}

// ---------------------------------------------------------------------------
// loop() as a cooperative SCHEDULER. It offers the CPU to each task, one after
// another, thousands of times per second. Golden rule: there cannot be a
// single delay() here.
// ---------------------------------------------------------------------------
void loop() {
  unsigned long ahora = millis();

  tareaMedirDistancia(ahora);
  tareaMoverMotor(ahora);
  tareaLuzYSonido(ahora);
  tareaReportar(ahora);
}

// ===========================================================================
// TASK 1 - Measure the distance and sort it into a zone
// ===========================================================================
void tareaMedirDistancia(unsigned long ahora) {
  if (ahora - tMedicion < PERIODO_MEDICION) return;   // not time yet
  tMedicion = ahora;

  distancia = medirDistanciaFiltrada();
  zonaActual = clasificarZona(distancia);

  // The motor only turns off if we leave the useful range (criterion 2).
  if (zonaActual == FUERA_DE_RANGO) {
    if (motorEncendido) apagarMotor();
  } else {
    if (!motorEncendido) encenderMotor();
  }
}

// ---------------------------------------------------------------------------
// A single sensor reading, in centimeters. Returns -1 if there was no echo.
// ---------------------------------------------------------------------------
float medirDistanciaCruda() {
  // Trigger pulse: 10 us high, as the datasheet asks.
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  // pulseIn measures how long ECHO stays high.
  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIEMPO_LIMITE_ECO);

  if (duracion == 0) return -1.0;      // no echo came back: nothing in front

  // The formula researched: divide by 29.1 us/cm and by 2 for the
  // round trip.
  return (duracion / 29.1) / 2.0;
}

// ---------------------------------------------------------------------------
// Takes several samples and returns the MEDIAN.
// The median is used instead of the average on purpose: the HC-SR04 gives
// wild readings now and then, and a single absurd value would ruin the
// average, while the median is not affected.
//
// Here the for loop (known number of passes) and the while loop
// (unknown number of passes, depends on the data) both appear.
// ---------------------------------------------------------------------------
float medirDistanciaFiltrada() {
  const int MUESTRAS = 5;
  float m[MUESTRAS];
  int validas = 0;

  // for: exactly how many samples will be taken is known.
  for (int i = 0; i < MUESTRAS; i++) {
    float d = medirDistanciaCruda();
    if (d > 0) {
      m[validas] = d;
      validas++;
    }
    delayMicroseconds(3000);   // the sensor needs a breather between triggers
  }

  if (validas == 0) return -1.0;

  // Insertion sort. The while loop runs WHILE the element still needs to
  // move back: how many passes that takes is not known in advance.
  for (int i = 1; i < validas; i++) {
    float clave = m[i];
    int j = i - 1;
    while (j >= 0 && m[j] > clave) {
      m[j + 1] = m[j];
      j--;
    }
    m[j + 1] = clave;
  }

  return m[validas / 2];   // the middle one
}

// ---------------------------------------------------------------------------
// Sorts the distance into a zone.
// if/else if goes here because the conditions are RANGES: switch cannot
// compare ranges, only exact values.
// The order is from CLOSEST to FARTHEST, which is the interpretation justified
// above to resolve the overlap between criteria.
// ---------------------------------------------------------------------------
Zona clasificarZona(float d) {
  if (d < 0) {
    return FUERA_DE_RANGO;              // no echo: nothing in front
  } else if (d < UMBRAL_04) {
    return FUERA_DE_RANGO;              // too close (< 4%)
  } else if (d <= UMBRAL_26) {
    return ZONA_CERCANA;                // criterion 4: 4% to 26%
  } else if (d <= UMBRAL_50) {
    return ZONA_MEDIA;                  // criterion 3: 26% to 50%
  } else if (d <= UMBRAL_95) {
    return ZONA_LEJANA;                 // criterion 1: 50% to 95%
  } else {
    return FUERA_DE_RANGO;              // beyond 95%
  }
}

// ===========================================================================
// TASK 2 - Move the motor without blocking
// The servo sweeps from 0 to 180 and back, one degree every 15 ms. That way the
// motion looks continuous but the function returns in microseconds.
// ===========================================================================
void tareaMoverMotor(unsigned long ahora) {
  if (!motorEncendido) return;
  if (ahora - tServo < PERIODO_SERVO) return;
  tServo = ahora;

  anguloServo += pasoServo;

  // On reaching an end, the sweep direction reverses.
  if (anguloServo >= 180) { anguloServo = 180; pasoServo = -1; }
  if (anguloServo <= 0)   { anguloServo = 0;   pasoServo =  1; }

  rotor.write(anguloServo);
}

void encenderMotor() {
  rotor.attach(PIN_SERVO);       // statement researched: turns the servo on
  motorEncendido = true;
  Serial.println(F(">> MOTOR ON"));
}

void apagarMotor() {
  rotor.write(90);               // left centered
  rotor.detach();                // statement researched: turns it off
  motorEncendido = false;
  Serial.println(F(">> MOTOR OFF"));
}

// ===========================================================================
// TASK 3 - Light and sound depending on the zone
// switch goes here: the zone is already computed and is a discrete value, which is
// exactly what switch is for. It reads much better than six nested ifs.
// ===========================================================================
void tareaLuzYSonido(unsigned long ahora) {

  switch (zonaActual) {

    // --- Criterion 2: outside 5%-95%, everything off -------------------
    case FUERA_DE_RANGO:
      digitalWrite(PIN_LED, LOW);
      noTone(PIN_ZUMBADOR);
      ledEncendido = false;
      break;

    // --- Criterion 1: in range, LED steadily on and no sound -----------
    case ZONA_LEJANA:
      digitalWrite(PIN_LED, HIGH);
      noTone(PIN_ZUMBADOR);
      ledEncendido = true;
      break;

    // --- Criterion 3: slow blink + beep at the same rhythm --------------
    case ZONA_MEDIA:
      if (ahora - tParpadeo >= PARPADEO_LENTO) {
        tParpadeo = ahora;
        ledEncendido = !ledEncendido;
        digitalWrite(PIN_LED, ledEncendido);

        // The sound follows the light's rhythm EXACTLY, on purpose:
        // it sounds when the LED turns on and stops when it turns off.
        if (ledEncendido) tone(PIN_ZUMBADOR, TONO_LENTO);
        else              noTone(PIN_ZUMBADOR);
      }
      break;

    // --- Criterion 4: fast blink + two-tone siren -----------------------
    case ZONA_CERCANA:
      if (ahora - tParpadeo >= PARPADEO_RAPIDO) {
        tParpadeo = ahora;
        ledEncendido = !ledEncendido;
        digitalWrite(PIN_LED, ledEncendido);

        if (ledEncendido) {
          // "Particular sound": it alternates two frequencies, which produces the
          // typical proximity-alarm siren and is clearly distinct
          // from the simple beep of the medium zone.
          sirenaEnTonoA = !sirenaEnTonoA;
          tone(PIN_ZUMBADOR, sirenaEnTonoA ? TONO_SIRENA_A : TONO_SIRENA_B);
        } else {
          noTone(PIN_ZUMBADOR);
        }
      }
      break;
  }
}

// ===========================================================================
// TASK 4 - Report on the serial monitor
// ===========================================================================
void tareaReportar(unsigned long ahora) {
  // A zone change is reported instantly, without waiting for the periodic report.
  if (zonaActual != zonaAnterior) {
    Serial.print(F("*** ZONE CHANGE -> "));
    Serial.println(nombreZona(zonaActual));
    zonaAnterior = zonaActual;
  }

  if (ahora - tReporte < PERIODO_REPORTE) return;
  tReporte = ahora;

  Serial.print(F("Distance: "));
  if (distancia < 0) {
    Serial.print(F("no echo"));
  } else {
    Serial.print(distancia, 1);
    Serial.print(F(" cm ("));
    Serial.print((distancia / DISTANCIA_MAXIMA) * 100.0, 1);
    Serial.print(F(" %)"));
  }
  Serial.print(F("  |  Zone: "));
  Serial.print(nombreZona(zonaActual));
  Serial.print(F("  |  Motor: "));
  Serial.println(motorEncendido ? F("ON") : F("OFF"));
}

// ---------------------------------------------------------------------------
// Second switch, this time to turn the enum into readable text.
// ---------------------------------------------------------------------------
const __FlashStringHelper *nombreZona(Zona z) {
  switch (z) {
    case FUERA_DE_RANGO: return F("OUT OF RANGE");
    case ZONA_LEJANA:    return F("FAR (steady LED)");
    case ZONA_MEDIA:     return F("MEDIUM (slow blink)");
    case ZONA_CERCANA:   return F("NEAR (fast blink)");
  }
  return F("?");
}
