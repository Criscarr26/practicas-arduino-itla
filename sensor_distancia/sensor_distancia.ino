/*
  ============================================================================
  Distance sensor with a proportional sound warning
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.

  ============================================================================
  THE PINS FOLLOW THE WIRING, NOT THE OTHER WAY AROUND
  ============================================================================
  The circuit is built following the parking sensor tutorial, which uses
  this connection:

        ECHO -> pin 2        TRIG -> pin 3        buzzer -> pin 9

  The program uses exactly those pins. Changing a line of code costs
  nothing; rewiring costs time and knocks loose the wires next to it. If the
  wiring ever moves, adjust the pin map below and that is it.

  ============================================================================
  WHY THIS VERSION HAS NO MOTOR
  ============================================================================
  I did not have a servo on hand, so I met the same goal with what I did
  have. What matters is the goal, not the specific part: measure the
  distance and decide when something should KEEP GOING and when it should
  STOP. Here two buzzers play that role instead of a motor.

  This sketch does NOT use the Servo library. If the IDE asks to install
  something for motors, the sketch from the sensor_distancia_servo folder is
  open, and that one is only for the simulator.

  ============================================================================
  THE BEEP GETS FASTER THE CLOSER IT GETS
  ============================================================================
  That is how a real parking sensor behaves, and it is the most useful part
  of the device: the ear notices the CHANGE OF RHYTHM long before a number
  on a screen, and without having to look.

  The rhythm does not jump in steps; it changes continuously:

        10 cm or less ...  steady tone, no breaks     (maximum urgency)
         15 cm .........  beeps every 101 ms         (very fast)
         20 cm .........  beeps every 142 ms
         30 cm .........  beeps every 224 ms
         50 cm .........  beeps every 388 ms
         75 cm .........  beeps every 594 ms
        100 cm or more ...  beeps every 800 ms       (very slow)
        no echo .......   silent

  The interval comes from a linear interpolation between those two ends,
  which is the same thing the tutorial's map() function does, but written by
  hand with decimals so short distances do not lose precision.

  WHY THE WARNING ONLY REACHES 1 METER AND NOT 4
  ----------------------------------------------
  The sensor measures up to 400 cm, but spreading the rhythm over that whole
  range is useless in practice: testing it with a hand over the table,
  between 10 and 50 cm, EVERYTHING fell into the fastest stretch of the
  scale and no difference could be heard. The ear cannot tell 56 ms from
  112 ms.

  By packing the change into the first meter, every centimeter counts where
  it is really used. The measurement still reaches 4 m and still shows on
  the serial monitor; what is narrowed is the range of the WARNING, not of
  the sensor. It is a design decision, not a hardware limitation.

  The LED on pin 13 blinks AT THE SAME RHYTHM as that buzzer. That way the
  video works even when watched without sound: you can see the blinking
  speed up as the hand gets closer, and when it stays lit it is time to stop.

  ============================================================================
  TWO BUZZERS, TWO DIFFERENT MESSAGES
  ============================================================================
  A single buzzer has to say everything with one rhythm, and that invites
  confusion: a very fast beep and a steady tone sound too much alike when
  you are paying attention to something else.

  With two, each one says just one thing:

     RHYTHM BUZZER (pin 9)       ->  HOW FAR AWAY you are
        It pulses whenever something is in front, faster the closer it is.
        It is continuous information: it guides you.

     STEADY BUZZER (pin 8)       ->  STOP
        It never pulses. It either sounds fully or stays silent. It turns on
        right when the machine goes to STOPPED, and off when it moves again.
        It is binary information: an order.

  That way the operator can tell "I am getting closer" from "stop" without
  looking at anything. It is how a real reversing alarm works: the beep
  guides you, and a different signal warns you of the limit.

  A HARDWARE LIMITATION WORTH KNOWING
  -----------------------------------
  On the UNO, the tone() function can only sound on ONE pin at a time: it
  uses a single internal timer, and calling it on a second pin silences the
  first. In other words, THE TWO BUZZERS CANNOT BOTH BE PASSIVE.

  With two ACTIVE buzzers there is no problem at all: each one is turned on
  with digitalWrite() and they sound together without interfering. If one is
  passive and the other active, that works too. Two passive ones, no.

  ============================================================================
  PRIOR RESEARCH: HOW THE HC-SR04 MEASURES DISTANCE
  ============================================================================
  The sensor has two capsules: one emits and the other listens.

    1. A 10-microsecond pulse is sent through TRIG.
    2. The sensor fires 8 bursts of ultrasound at 40 kHz.
    3. ECHO goes high and stays high the WHOLE time the sound takes to reach
       the obstacle and come back.
    4. That duration is measured with pulseIn().

  The formula:

        distancia_cm = (duracion_us / 29.1) / 2

  The 29.1 comes from the speed of sound: 343 m/s is 0.0343 cm per
  microsecond, and its inverse is 29.1 microseconds per centimeter. The
  tutorial writes it as "duration * 0.034 / 2", which is the same math:
  0.034 is the inverse of 29.1. Two ways of writing the same thing.

  The division by 2 is the most forgotten part: the sound travels the path
  TWICE, there and back. Without that /2 every measurement comes out double.

  Useful sensor range: 2 to 400 cm.

  ============================================================================
  PRIOR RESEARCH: CONTROL STRUCTURES
  ============================================================================
    if / else if -> decides by RANGES. Here it classifies the measured
                    distance and applies the hysteresis, which needs to
                    compare against two different thresholds depending on
                    the current state.
    switch       -> picks among discrete VALUES, not ranges. Here it acts on
                    the zone already computed. The split is deliberate: first
                    decide with if, because there are ranges, then act with
                    switch, because by then there is a concrete value.
    for          -> repeats a KNOWN number of times. Here it takes the three
                    sensor readings used to compute the median.
    while        -> repeats WHILE something holds, a number of times not
                    known in advance. This sketch uses none, on purpose: a
                    while inside the loop would block the board, which is
                    exactly what this program avoids. The while that does
                    exist is the one inside Arduino itself, which calls
                    loop() forever.

  ============================================================================
  ANALYSIS OF THE OVERLAPPING RANGES
  ============================================================================
  The original specification gives the four criteria as percentages of the
  sensor's range. With the 400 cm from the datasheet, in centimeters they are:

    Criterion 1   95% to 5%    ->  380 to 20 cm   motor running, steady LED
    Criterion 2   out of range                    everything off
    Criterion 3   50% to 25%   ->  200 to 100 cm  LED blinks + buzzer
    Criterion 4   26% to 4%    ->  104 to 16 cm   fast blinking + its own sound

  Written that way, the ranges OVERLAP, and by a lot:

    - Criterion 1 (380-20) fully CONTAINS criteria 3 and 4. Almost the whole
      useful span falls into two criteria at once.
    - Criteria 3 and 4 overlap each other in the 104 to 100 cm band.
    - Between 20 and 16 cm criterion 1 no longer applies, but criterion 4 does.
    - Below 16 cm no criterion is left to apply.

  RESOLUTION RULE APPLIED: the CLOSEST criterion wins. When a distance falls
  into several, the band nearest the obstacle wins, because it is the most
  urgent. It is the logic of a real alarm: something at 100 cm meets
  criteria 3 and 4 at once, and what has to happen is what criterion 4 asks
  for, since it warns of the greater danger.

  HOW IT TRANSLATES TO THIS PHYSICAL VERSION. There is no motor here, so
  "motor running" becomes the RUNNING/STOPPED state that is published and
  heard, and the "steady LED" becomes the steady-tone buzzer:

    Criterion 1  ->  FAR and MEDIUM zones: RUNNING, steady buzzer silent
    Criterion 2  ->  OUT_OF_RANGE (no echo): both silent, STOPPED
    Criterion 3  ->  MEDIUM zone (104 to 200 cm): medium rhythm, in sync
    Criterion 4  ->  NEAR zone (under 104 cm): fast rhythm and the steady
                     buzzer sounding, which is the "particular sound" asked for

  The servo version in sensor_distancia_servo implements the four criteria
  literally, with a motor and an LED. This one meets them with the parts
  available in the real build.


  ============================================================================
  THE FOUR ZONES
  ============================================================================
  The beep rhythm is continuous, but the DECISION is still discrete: the
  machine is either running or not. The zones are what decide that.

    Out of range (no echo)    ->  both silent,                    STOPPED
    Far     (over 200 cm)     ->  slow rhythm,  steady silent,    RUNNING
    Medium  (104 to 200 cm)   ->  medium rhythm, steady silent,   RUNNING
    Near    (under 104 cm)    ->  fast rhythm,  STEADY SOUNDING,  STOPPED

  ============================================================================
  WIRING
  ============================================================================
     HC-SR04          Arduino
       VCC     ----->   5V
       GND     ----->   GND
       TRIG    ----->   pin 3
       ECHO    ----->   pin 2

     RHYTHM buzzer           Arduino
       + (long) ------------>   pin 9
       - (short) ----------->   GND

     STEADY buzzer           Arduino
       + (long) ------------>   pin 8
       - (short) ----------->   GND

  No resistor is needed: the sensor does not use any, the buzzers connect
  directly, and the LED on pin 13 already comes mounted on the board with
  its own.

  The rhythm buzzer was already on pin 9; only the second one is added on 8.

  ============================================================================
  HOW IT DIFFERS FROM THE TUTORIAL
  ============================================================================
  The tutorial keeps the rhythm with delay(), so while it beeps it cannot
  measure. If you move in suddenly, it keeps the old rhythm until the current
  beep ends. Here there is no delay() inside the loop: it measures every
  60 ms no matter what, and the rhythm is recomputed on every measurement,
  so it responds instantly.

  The UNO has a single core and no operating system, so there are no real
  threads. What it does is COOPERATIVE multitasking: loop() offers each task
  its turn thousands of times per second, and each one decides whether it is
  its turn by checking millis(). That is the difference between concurrency
  and sequential execution, and it is what lets it measure and sound at the
  same time.

  The tutorial does not filter the readings either; here the median of three
  is taken, so a stray bounce does not speed up the beep for no reason.
  ============================================================================
*/

// ---------------------------------------------------------------------------
// Pin map - the ones from the real build
// ---------------------------------------------------------------------------
const int PIN_ECHO = 2;
const int PIN_TRIG = 3;

// Two buzzers, each with a different job:
const int PIN_ZUMBADOR_RITMO = 9;   // beeps faster the closer it gets
const int PIN_ZUMBADOR_FIJO  = 8;   // steady tone when it is time to STOP

const int PIN_LED = 13;             // on-board LED, with its resistor

// ---------------------------------------------------------------------------
// WHAT TYPE EACH BUZZER IS
//
// Find out with the Prueba_Zumbador sketch, by checking which phase it sounds in:
//
//     sounded in PHASE A (tone) .....  it is PASSIVE  -> set it to true
//     sounded in PHASE C (steady 5V)   it is ACTIVE   -> leave it false
//
// IMPORTANT: on the UNO, tone() can only sound on ONE pin at a time.
// It uses a single timer, and calling it on a second pin silences the
// first. That is why THE TWO BUZZERS CANNOT BOTH BE PASSIVE: one at most.
//
// If both are active there is no problem at all: each one is driven with
// digitalWrite() and they sound together without interfering.
// ---------------------------------------------------------------------------
const bool RITMO_ES_PASIVO = false;
const bool FIJO_ES_PASIVO  = true;

// ---------------------------------------------------------------------------
// Thresholds, derived from the sensor's range
// ---------------------------------------------------------------------------
const float DISTANCIA_MAXIMA = 400.0;                  // cm, datasheet
const float UMBRAL_LEJOS  = DISTANCIA_MAXIMA * 0.50;   // 200 cm
const float UMBRAL_MEDIO  = DISTANCIA_MAXIMA * 0.26;   // 104 cm
const float UMBRAL_MINIMO = 2.0;                       // the sensor does not go below 2

// ---------------------------------------------------------------------------
// The beep rhythm as a function of distance
//
// Below DISTANCIA_CONTINUO the beep stops breaking up: it stays steady.
// Between there and DISTANCIA_AVISO the interval grows linearly, from
// INTERVALO_MIN (very fast, close) to INTERVALO_MAX (very slow, far).
// Beyond DISTANCIA_AVISO it stays at the slowest rhythm.
//
// THESE ARE THE FOUR NUMBERS TO TOUCH TO TUNE THE BEHAVIOR:
//
//   steady tone starts too early?      ->  lower DISTANCIA_CONTINUO
//   rhythm change hard to notice?      ->  lower DISTANCIA_AVISO
//   everything too fast?               ->  raise INTERVALO_MIN
// ---------------------------------------------------------------------------
const float DISTANCIA_CONTINUO =  10.0;         // cm; below this, steady tone
const float DISTANCIA_AVISO    = 100.0;         // cm; useful range of the warning
const unsigned long INTERVALO_MIN =  60;        // ms, at 10 cm
const unsigned long INTERVALO_MAX = 800;        // ms, at 100 cm or more

// A 400 cm round trip is 800 cm of travel: 800 * 29.1 = 23280 us.
// Rounded up to 25000 to leave some margin.
const unsigned long TIEMPO_LIMITE_ECO = 25000UL;

// ---------------------------------------------------------------------------
// Rhythm of the other two tasks, in milliseconds
// ---------------------------------------------------------------------------
const unsigned long PERIODO_MEDICION = 60;    // the HC-SR04 needs >= 50 ms
const unsigned long PERIODO_REPORTE  = 500;

const int TONO_PITIDO = 1000;   // Hz of the rhythm buzzer
const int TONO_PARADA = 1800;   // Hz of the steady buzzer, higher-pitched to
                                // tell it apart if both are passive.
                                // Only used if the buzzer is passive.

// ---------------------------------------------------------------------------
// The four zones, named instead of 0, 1, 2, 3
// ---------------------------------------------------------------------------
enum Zona {
  FUERA_DE_RANGO,
  ZONA_LEJANA,
  ZONA_MEDIA,
  ZONA_CERCANA
};

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
float distancia  = -1.0;
Zona  zonaActual = FUERA_DE_RANGO;

bool  enMarcha   = false;     // is the "machine" running?
bool  sonando    = false;     // current phase of the intermittent beep

unsigned long intervaloActual = INTERVALO_MAX;   // ms between one beep and the next

unsigned long tMedicion = 0;
unsigned long tPitido   = 0;
unsigned long tReporte  = 0;

// ===========================================================================
void setup() {
  Serial.begin(9600);

  pinMode(PIN_TRIG,           OUTPUT);
  pinMode(PIN_ECHO,           INPUT);
  pinMode(PIN_LED,            OUTPUT);
  pinMode(PIN_ZUMBADOR_RITMO, OUTPUT);
  pinMode(PIN_ZUMBADOR_FIJO,  OUTPUT);

  digitalWrite(PIN_TRIG, LOW);

  Serial.println(F("== Distance sensor (physical version) =="));
  Serial.println(F("Cristian Carrera"));
  Serial.println();

  // The pins are printed at startup: if something ever stops responding, the
  // first thing you see is what the program expects.
  Serial.print(F("Pins -> TRIG: "));    Serial.print(PIN_TRIG);
  Serial.print(F("   ECHO: "));         Serial.print(PIN_ECHO);
  Serial.print(F("   RHYTHM: "));       Serial.print(PIN_ZUMBADOR_RITMO);
  Serial.print(F("   STEADY: "));       Serial.println(PIN_ZUMBADOR_FIJO);

  Serial.println(F("The beep gets faster the closer the obstacle is."));
  Serial.print(F("Under ")); Serial.print(DISTANCIA_CONTINUO, 0);
  Serial.println(F(" cm: steady tone."));
  Serial.println();
}

// ---------------------------------------------------------------------------
// loop() is the scheduler: it offers each task its turn, never blocking.
// ---------------------------------------------------------------------------
void loop() {
  unsigned long ahora = millis();

  tareaMedirDistancia(ahora);
  tareaLuzYSonido(ahora);
  tareaReportar(ahora);
}

// ===========================================================================
// TASK 1 - Measure, classify and recompute the rhythm
// ===========================================================================
void tareaMedirDistancia(unsigned long ahora) {
  if (ahora - tMedicion < PERIODO_MEDICION) return;
  tMedicion = ahora;

  distancia  = medirDistanciaFiltrada();
  zonaActual = clasificarZona(distancia);

  // The rhythm is recomputed on EVERY measurement, not once per zone. That is why
  // it responds right away when the hand moves in suddenly.
  intervaloActual = intervaloPorDistancia(distancia);

  // Here is the core decision: keep going or stop.
  enMarcha = (zonaActual == ZONA_LEJANA || zonaActual == ZONA_MEDIA);
}

// ---------------------------------------------------------------------------
// How many milliseconds between one beep and the next.
// Returns 0 when it is so close that the tone should no longer break up.
// ---------------------------------------------------------------------------
unsigned long intervaloPorDistancia(float d) {
  if (d < UMBRAL_MINIMO)        return INTERVALO_MAX;   // no echo: does not matter
  if (d <= DISTANCIA_CONTINUO)  return 0;               // steady
  if (d >= DISTANCIA_AVISO)     return INTERVALO_MAX;   // far: slowest rhythm

  // Linear scaling between the two ends: 0 just above the steady threshold,
  // 1 when it reaches the warning range.
  float t = (d - DISTANCIA_CONTINUO) / (DISTANCIA_AVISO - DISTANCIA_CONTINUO);
  return INTERVALO_MIN + (unsigned long)(t * (INTERVALO_MAX - INTERVALO_MIN));
}

// ---------------------------------------------------------------------------
// A single reading, in centimeters. Returns -1 if no echo came back.
// ---------------------------------------------------------------------------
float medirDistanciaCruda() {
  // 10 us trigger pulse, as the datasheet asks.
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIEMPO_LIMITE_ECO);
  if (duracion == 0) return -1.0;          // nothing in front

  return (duracion / 29.1) / 2.0;          // the /2 is for the round trip
}

// ---------------------------------------------------------------------------
// Three readings, and the MEDIAN is returned, not the average.
//
// The HC-SR04 now and then gives a wild reading. A single absurd measurement
// would ruin the average; the median is not affected, because an extreme
// value ends up at an edge when sorted and never lands in the middle.
// ---------------------------------------------------------------------------
float medirDistanciaFiltrada() {
  float m[3];
  for (int i = 0; i < 3; i++) {
    m[i] = medirDistanciaCruda();
    delayMicroseconds(500);
  }

  // Sorting three values by hand is cheaper than calling an algorithm.
  if (m[0] > m[1]) intercambiar(m[0], m[1]);
  if (m[1] > m[2]) intercambiar(m[1], m[2]);
  if (m[0] > m[1]) intercambiar(m[0], m[1]);

  return m[1];
}

void intercambiar(float &a, float &b) {
  float t = a; a = b; b = t;
}

// ---------------------------------------------------------------------------
Zona clasificarZona(float d) {
  if (d < UMBRAL_MINIMO)  return FUERA_DE_RANGO;   // -1 or too close
  if (d > UMBRAL_LEJOS)   return ZONA_LEJANA;
  if (d > UMBRAL_MEDIO)   return ZONA_MEDIA;
  return ZONA_CERCANA;
}

// ===========================================================================
// TASK 2 - The beep, with the LED blinking at the same rhythm
// ===========================================================================
void tareaLuzYSonido(unsigned long ahora) {

  // --- STEADY buzzer: the order to stop -----------------------------------
  // It never pulses. It either sounds fully or stays silent, and that makes it
  // unmistakable next to the other one. It sounds exactly when the machine is stopped.
  if (enMarcha || zonaActual == FUERA_DE_RANGO) {
    callarFijo();
  } else {
    sonarFijo();
  }

  // --- RHYTHM buzzer: how far away we are ---------------------------------

  // Nothing in front: total silence.
  if (zonaActual == FUERA_DE_RANGO) {
    digitalWrite(PIN_LED, LOW);
    callarRitmo();
    sonando = false;
    return;
  }

  // So close that the warning no longer pauses.
  if (intervaloActual == 0) {
    digitalWrite(PIN_LED, HIGH);
    sonarRitmo();
    sonando = true;
    return;
  }

  // Normal rhythm: sound and silence alternate every intervaloActual ms.
  if (ahora - tPitido >= intervaloActual) {
    tPitido = ahora;
    sonando = !sonando;
    digitalWrite(PIN_LED, sonando);
    if (sonando) sonarRitmo(); else callarRitmo();
  }
}

// ---------------------------------------------------------------------------
// A single gateway for sound. It receives WHICH buzzer and what type it is, so
// the rest of the program does not need to know about tone() or digitalWrite.
// ---------------------------------------------------------------------------
void sonarEn(int pin, bool esPasivo, int frecuencia) {
  if (esPasivo) {
    tone(pin, frecuencia);
  } else {
    digitalWrite(pin, HIGH);            // the active one just turns on
  }
}

void callarEn(int pin, bool esPasivo) {
  if (esPasivo) {
    noTone(pin);
  } else {
    digitalWrite(pin, LOW);
  }
}

// Shortcuts so the parameters are not repeated on every call.
void sonarRitmo() { sonarEn(PIN_ZUMBADOR_RITMO, RITMO_ES_PASIVO, TONO_PITIDO); }
void callarRitmo() { callarEn(PIN_ZUMBADOR_RITMO, RITMO_ES_PASIVO); }

void sonarFijo()  { sonarEn(PIN_ZUMBADOR_FIJO, FIJO_ES_PASIVO, TONO_PARADA); }
void callarFijo() { callarEn(PIN_ZUMBADOR_FIJO, FIJO_ES_PASIVO); }

// ===========================================================================
// TASK 3 - Report on the serial monitor (9600 baud)
// ===========================================================================
void tareaReportar(unsigned long ahora) {
  if (ahora - tReporte < PERIODO_REPORTE) return;
  tReporte = ahora;

  Serial.print(F("Distance: "));
  if (distancia < 0) {
    Serial.print(F("no echo"));
  } else {
    Serial.print(distancia, 1);
    Serial.print(F(" cm"));
  }

  Serial.print(F("  |  Zone: "));
  Serial.print(nombreZona(zonaActual));

  // The rhythm is shown in numbers: that way the video shows the beep does
  // not move in steps, but changes continuously with the distance.
  Serial.print(F("  |  Beep: "));
  if (zonaActual == FUERA_DE_RANGO) {
    Serial.print(F("silent"));
  } else if (intervaloActual == 0) {
    Serial.print(F("STEADY"));
  } else {
    Serial.print(F("every "));
    Serial.print(intervaloActual);
    Serial.print(F(" ms"));
  }

  Serial.print(F("  |  Machine: "));
  Serial.println(enMarcha ? F("RUNNING") : F("STOPPED"));
}

const __FlashStringHelper *nombreZona(Zona z) {
  switch (z) {
    case ZONA_LEJANA:  return F("FAR (clear path)");
    case ZONA_MEDIA:   return F("MEDIUM (caution)");
    case ZONA_CERCANA: return F("NEAR (stop)");
    default:           return F("OUT OF RANGE");
  }
}
