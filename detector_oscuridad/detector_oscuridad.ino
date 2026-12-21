/*
  ============================================================================
  Darkness detector that sends S.O.S.
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.

  ============================================================================
  THE GOAL, AS WRITTEN (translated from the original Spanish assignment)
  ============================================================================
  "Light presence/absence meter: only play the S.O.S. sound when there is no
   light in the surroundings or environment where the detector is tested or
   run."

  That is all: one quantity that is measured, one condition that is checked,
  and an S.O.S. that sounds while that condition holds.

  The original brief offered four variants -A temperature, B humidity, C light,
  and D any of those plus a display- and asks for ONE. C was chosen.

  ============================================================================
  STARTING CODE ("night light" tutorial exactly as given, unmodified)
  ============================================================================
  This is the base sketch it started from. From here, the four research
  topics below were worked through, leading to the final version further
  down in this same file.

  // arduino tutorials:
  // https://www.sciencebuddies.org/science-fair-projects/references/how-to-use-an-arduino
  //
  // automatic "night light"
  // turn LED on when light levels drop too low
  //
  // const int led = 8;          // led pin
  // const int sensor_pin = A0;  // sensor pin
  // int sensor;                 // sensor reading
  // const int threshold = 500;  // threshold to turn LED on
  //
  // void setup(){  // setup code that only runs once
  //   pinMode(led, OUTPUT);  // set LED pin as output
  //   Serial.begin(9600);    // initialize serial communication
  // }
  //
  // void loop(){   // code that loops forever
  //   sensor = analogRead(sensor_pin);   // read sensor value
  //   Serial.println(sensor);           // print sensor value
  //   if(sensor<threshold){  // if sensor reading is less than threshold
  //     digitalWrite(led,HIGH);  // turn LED on
  //   }
  //   else{  // else, if sensor reading is greater than threshold
  //     digitalWrite(led,LOW);    // turn LED off
  //   }
  // }

  ============================================================================
  PRIOR RESEARCH 1: HOW LIGHT IS MEASURED WITH AN LDR
  ============================================================================
  An LDR (photoresistor) is a resistor whose value CHANGES with the light
  that reaches it:

        in the dark ..... hundreds of thousands of ohms, up to megaohms
        in light ........ a few hundred ohms

  The problem is that Arduino cannot measure resistance. Its analog inputs
  only measure VOLTAGE, from 0 to 5 V, and turn it into a number from 0 to
  1023.

  It is solved with a VOLTAGE DIVIDER: the LDR goes in series with a fixed
  10k resistor and the midpoint is read.

        5V ---- LDR ----+---- 10k ---- GND
                        |
                        A0

  When the LDR changes, the voltage split between the two changes, and that
  midpoint rises or falls. With this order:

        light  -> the LDR value drops -> A0 rises -> HIGH number
        dark   -> the LDR value rises -> A0 drops -> LOW number

  If it comes out the other way round when built -covering the LDR raises
  the number- there is no need to rewire: change OSCURO_ES_VALOR_BAJO below
  and that is it.

  ============================================================================
  PRIOR RESEARCH 2: WHY TWO THRESHOLDS AND NOT ONE
  ============================================================================
  The natural choice would be a single number: below 300, dark.

  The problem is what happens RIGHT at that point. The reading is never fully
  stable, and with a single boundary the detector starts entering and leaving
  the alarm several times per second. The S.O.S. would start and cut off
  nonstop. That is called state bouncing or chattering.

  The fix is called HYSTERESIS: TWO separate thresholds are used.

        enters the alarm when it drops below 280
        leaves the alarm when it rises above 380

  Between 280 and 380 nothing happens: it keeps whatever state it was in.
  That way a real change in light is needed to switch, not the noise in the
  reading. It is the same principle as a fridge thermostat.

  ============================================================================
  THE THRESHOLDS HAVE TO BE CALIBRATED, NOT COPIED
  ============================================================================
  The numbers that come out of the LDR depend on three things: the specific
  photoresistor model, the value of the fixed resistor, and the light in the
  place where it is tested. Any given tutorial uses 500 because that is what
  its author got in their room; there is no reason it should work here.

  That is why the program shows on the serial monitor the MINIMUM and MAXIMUM
  values it has seen since it started. Calibrating it takes thirty seconds:

     1. Upload the sketch and open the serial monitor at 9600.
     2. Leave the room at normal light for a few seconds: that is the maximum.
     3. Cover the LDR with a finger: that is the minimum.
     4. Put the two thresholds between those two values, apart from each
        other. With min=90 and max=700, for example, 280 and 380 work well.

  If covering the LDR makes the number GO UP instead of down, there is no
  need to rewire: set OSCURO_ES_VALOR_BAJO to false.

  ============================================================================
  PRIOR RESEARCH 3: THE MORSE CODE FOR S.O.S.
  ============================================================================
  S.O.S. is not the initials of any phrase. It was chosen in 1906 because its
  pattern is the simplest and most unmistakable:

        S = three dots     . . .
        O = three dashes   _ _ _
        S = three dots     . . .

  The standard sets every duration as a multiple of the basic unit, which is
  the length of a dot:

        dot ..................... 1 unit
        dash .................... 3 units
        gap between symbols ..... 1 unit
        gap between letters ..... 3 units
        gap between words ....... 7 units

  That is why the pattern is stored as a list of durations in units, not in
  milliseconds: changing UNIDAD speeds up or slows down the whole message
  without touching anything else.

  ============================================================================
  PRIOR RESEARCH 4: DOES ARDUINO SUPPORT THREADS OR TASKS?
  ============================================================================
  The UNO's ATmega328P has ONE core and no operating system: there are NO
  real threads. But there IS CONCURRENCY, which is not the same as parallelism.

     Sequential  -> one instruction after another, blocking
     Concurrent  -> several tasks MAKE PROGRESS INTERLEAVED    (yes, with millis)
     Parallel    -> several tasks run AT THE SAME TIME         (no: 1 core)
     Distributed -> tasks on different MACHINES, via messages  (yes, with a network)

  Here it is truly needed: while the S.O.S. sounds, the light must keep being
  measured, because if the lamp is turned on the alarm has to go quiet right
  away. With delay() that is impossible: the S.O.S. cycle lasts 5.1 seconds
  and for all of them the micro would be blocked, deaf and blind.

  That is why there is NOT A SINGLE delay() in this program. The S.O.S. is
  written as a STATE MACHINE: on each pass it checks the clock, and if the
  current symbol's time is up, it moves to the next one. Between symbols the
  program is free to do everything else.

  ============================================================================
  PRIOR RESEARCH 5: CONTROL STRUCTURES
  ============================================================================
    if / else if -> decides by RANGES. Here it compares the measured light
                    against the two hysteresis thresholds, and decides whether
                    each Morse symbol should sound or stay silent.
    switch       -> picks among discrete VALUES. It is NOT used here, and it
                    is worth saying why: there are only two possible states
                    -there is light or there is not- and for two cases an if
                    reads better than a switch. In the simulator version,
                    which handles several temperature and humidity states, it
                    is justified and it is used.
    for          -> repeats a KNOWN number of times. Not used here either, and
                    that is also a decision: walking the S.O.S. pattern with a
                    for would force waiting inside the loop, and then the
                    program would stop measuring light while the alarm sounds.
                    Instead, the pattern is walked with an index (pasoMorse)
                    that moves one position per pass of loop(), without blocking.
    while        -> repeats WHILE something holds. Not used, for the same
                    reason as for. The only while in the program is the one
                    inside Arduino itself, which calls loop() nonstop.

  The conclusion is the interesting part: in a program that cannot block,
  the classic loops are replaced by a state machine that advances one step
  on each pass. It is the same work, spread out over time.


  ============================================================================
  WIRING
  ============================================================================
     LDR (photoresistor)             Arduino
       one leg  ------------------>   5V
       other leg ----------------->   A0   and also
                                      A0 ---- 10k ---- GND

     The LDR has no polarity: it does not matter which leg goes where.

     Buzzer                          Arduino
       + (long leg) -------------->   pin 9
       - (short leg) ------------->   GND

  The LED on pin 13 already comes soldered on the board, with its resistor.
  Nothing needs to be connected to use it.

     External LED                    Arduino
       anode (long leg) ---------->   pin 8, through a resistor
       cathode (short leg) ------->   GND                   (220-330 ohm)

  This external LED stays STEADILY ON while the darkness lasts (it does not
  blink the S.O.S.); it is just a visual indicator separate from the buzzer
  and LED 13, which do follow the Morse pattern.

  Total: four wires and two resistors. The buzzer was already on pin 9 from
  another build, so only the LDR and the pin 8 LED are added.

  No libraries. Nothing to install.
  ============================================================================
*/

// ---------------------------------------------------------------------------
// Pin map
// ---------------------------------------------------------------------------
const int PIN_LDR          = A0;
const int PIN_ZUMBADOR     = 9;
const int PIN_LED          = 13;  // the on-board one, resistor included
const int PIN_LED_EXTERNO  = 8;   // separate LED, as in the original sketch

// ---------------------------------------------------------------------------
// QUE TIPO DE ZUMBADOR HAY CONECTADO
//
// Passive : does not sound on its own; it needs the frequency from tone().
// Active  : has its own oscillator; giving it power is enough.
//
// The one in the build is ACTIVE, checked with the Prueba_Zumbador sketch: it
// sounded in the steady 5V phase and not in the tone() one. That is why this is false.
//
// The S.O.S. is just as recognizable with either, because what identifies it is the
// RHYTHM of the symbols, not the pitch of the tone.
// ---------------------------------------------------------------------------
const bool ZUMBADOR_PASIVO = false;

// ---------------------------------------------------------------------------
// Direction of the reading.
//
// With the wiring above, dark gives LOW numbers. If testing shows the opposite
// -covering the LDR raises the number- set this to false and there is no need
// to touch a single wire.
// ---------------------------------------------------------------------------
const bool OSCURO_ES_VALOR_BAJO = true;

// ---------------------------------------------------------------------------
// The two hysteresis thresholds (see prior research 2)
// ---------------------------------------------------------------------------
const int UMBRAL_ENTRA_OSCURO = 280;   // below this, the S.O.S. starts
const int UMBRAL_SALE_OSCURO  = 380;   // above this, it goes quiet

// ---------------------------------------------------------------------------
// The S.O.S. pattern, in Morse units.
// Even positions = sound; odd = silence.
//
//    . . .        _ _ _        . . .
// ---------------------------------------------------------------------------
const int PATRON_SOS[] = {
  1,1, 1,1, 1,3,      // S: three dots, and letter gap
  3,1, 3,1, 3,3,      // O: three dashes, and letter gap
  1,1, 1,1, 1,7       // S: three dots, and word gap
};
const int PASOS_SOS = sizeof(PATRON_SOS) / sizeof(PATRON_SOS[0]);

const unsigned long UNIDAD = 150;   // ms a dot lasts
const int TONO_SOS = 1000;          // Hz; only used if the buzzer is passive

// ---------------------------------------------------------------------------
// Task rhythm. No delay() anywhere in the program.
// ---------------------------------------------------------------------------
const unsigned long PERIODO_MEDICION = 100;
const unsigned long PERIODO_REPORTE  = 500;

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------
int  lecturaLuz   = 0;
bool hayOscuridad = false;      // are we in alarm?

// Extremes seen since startup, so the thresholds can be calibrated.
int  luzMinima = 1023;
int  luzMaxima = 0;

int  pasoMorse      = 0;        // which symbol of the pattern we are on
bool morseArrancado = false;

unsigned long tMedicion = 0;
unsigned long tMorse    = 0;
unsigned long tReporte  = 0;

// ===========================================================================
void setup() {
  Serial.begin(9600);

  pinMode(PIN_ZUMBADOR,    OUTPUT);
  pinMode(PIN_LED,         OUTPUT);
  pinMode(PIN_LED_EXTERNO, OUTPUT);
  // Analog inputs do not need pinMode to be read.

  Serial.println(F("== Darkness detector =="));
  Serial.println(F("Cristian Carrera"));
  Serial.println();
  Serial.print(F("Enters the alarm below "));         Serial.println(UMBRAL_ENTRA_OSCURO);
  Serial.print(F("Leaves the alarm above "));         Serial.println(UMBRAL_SALE_OSCURO);
  Serial.println(F("Between those two values the state is kept (hysteresis)."));
  Serial.println(F("Use the [min/max] at the end of each line to calibrate them."));
  Serial.println();
}

// ---------------------------------------------------------------------------
// loop() is the scheduler: it offers each task its turn, without blocking.
// ---------------------------------------------------------------------------
void loop() {
  unsigned long ahora = millis();

  tareaMedirLuz(ahora);
  tareaAlarma(ahora);
  tareaReportar(ahora);
}

// ===========================================================================
// TASK 1 - Measure the light and decide whether it is dark
// ===========================================================================
void tareaMedirLuz(unsigned long ahora) {
  if (ahora - tMedicion < PERIODO_MEDICION) return;
  tMedicion = ahora;

  lecturaLuz = analogRead(PIN_LDR);
  int claridad = claridadNormalizada();

  if (claridad < luzMinima) luzMinima = claridad;
  if (claridad > luzMaxima) luzMaxima = claridad;

  // Here is the hysteresis: each boundary is only checked in the direction in
  // which it can be crossed. While dark, the entry threshold is not checked,
  // and while bright, the exit threshold is not checked.
  if (!hayOscuridad && claridad < UMBRAL_ENTRA_OSCURO) {
    hayOscuridad = true;
    digitalWrite(PIN_LED_EXTERNO, HIGH);  // steady while the darkness lasts
    reiniciarMorse();
  } else if (hayOscuridad && claridad > UMBRAL_SALE_OSCURO) {
    hayOscuridad = false;
    digitalWrite(PIN_LED_EXTERNO, LOW);
    callar();
    digitalWrite(PIN_LED, LOW);
  }
}

// ---------------------------------------------------------------------------
// Always returns "how much light there is", from 0 to 1023, regardless of how
// the LDR is wired. That way the rest of the program reasons in one direction.
// ---------------------------------------------------------------------------
int claridadNormalizada() {
  return OSCURO_ES_VALOR_BAJO ? lecturaLuz : (1023 - lecturaLuz);
}

// ===========================================================================
// TASK 2 - The S.O.S., as a state machine
//
// It uses no delay(): on each pass it checks whether the current symbol's time
// is up. If not, it returns and leaves the micro free. That is why the light keeps
// being measured while it sounds, and the alarm cuts off instantly when light returns.
// ===========================================================================
void tareaAlarma(unsigned long ahora) {
  if (!hayOscuridad) return;

  // On entering the alarm the first symbol has to sound RIGHT AWAY. Without this it
  // would wait for the length of step 0 before sounding, and the first dot of the
  // message would be lost.
  if (!morseArrancado) {
    morseArrancado = true;
    tMorse = ahora;
    aplicarPasoMorse();
    return;
  }

  unsigned long duracion = (unsigned long)PATRON_SOS[pasoMorse] * UNIDAD;
  if (ahora - tMorse < duracion) return;      // the current symbol still has time left

  tMorse = ahora;
  pasoMorse++;
  if (pasoMorse >= PASOS_SOS) pasoMorse = 0;  // the message repeats
  aplicarPasoMorse();
}

// ---------------------------------------------------------------------------
// The even positions of the pattern sound; the odd ones are silence.
// The LED follows the buzzer, so the S.O.S. can also be seen.
// ---------------------------------------------------------------------------
void aplicarPasoMorse() {
  bool suena = (pasoMorse % 2 == 0);
  digitalWrite(PIN_LED, suena);
  if (suena) sonar(TONO_SOS); else callar();
}

void reiniciarMorse() {
  pasoMorse = 0;
  morseArrancado = false;
}

// ---------------------------------------------------------------------------
// A single gateway for sound, valid for both buzzer types. That way
// the rest of the program says "sound" or "be quiet" without knowing which one is fitted.
// ---------------------------------------------------------------------------
void sonar(int frecuencia) {
  if (ZUMBADOR_PASIVO) {
    tone(PIN_ZUMBADOR, frecuencia);
  } else {
    digitalWrite(PIN_ZUMBADOR, HIGH);   // the active one just turns on
  }
}

void callar() {
  if (ZUMBADOR_PASIVO) {
    noTone(PIN_ZUMBADOR);
  } else {
    digitalWrite(PIN_ZUMBADOR, LOW);
  }
}

// ===========================================================================
// TASK 3 - Report on the serial monitor (9600 baud)
// ===========================================================================
void tareaReportar(unsigned long ahora) {
  if (ahora - tReporte < PERIODO_REPORTE) return;
  tReporte = ahora;

  Serial.print(F("Light: "));
  Serial.print(claridadNormalizada());
  Serial.print(F("/1023"));

  Serial.print(F("  |  Room: "));
  Serial.print(hayOscuridad ? F("DARK   ") : F("LIGHT  "));

  Serial.print(F("  |  Alarm: "));
  Serial.print(hayOscuridad ? F("S.O.S. SOUNDING") : F("silent"));

  // To calibrate: covering the LDR lowers the minimum, uncovering it raises the maximum.
  // Both thresholds must sit between these two numbers.
  Serial.print(F("   [min "));
  Serial.print(luzMinima);
  Serial.print(F(" / max "));
  Serial.print(luzMaxima);
  Serial.println(F("]"));
}
