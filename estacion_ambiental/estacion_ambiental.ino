/*
  ============================================================================
  Environmental station: temperature, humidity, light and display (simulator)
               All four variants: A + B + C + D
  ============================================================================
  Author : Cristian Carrera

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.
  Environment : Wokwi simulator (Arduino Cloud has NO simulator; see the .md)

  ============================================================================
  WHAT IT COVERS (all four options at once)
  ============================================================================
    A) Temperature -> green/red LED, steady buzz, S.O.S. when critical
    B) Humidity    -> same three-state logic, with its own thresholds
    C) Light       -> S.O.S. when there is NO light in the room
    D) Display     -> 16x2 LCD showing values and state, updated on its own

  ============================================================================
  PRIOR RESEARCH 1: CONTROL STRUCTURES
  ============================================================================
    if / else if -> decides by RANGES. Classifies temperature and humidity.
    switch       -> picks among discrete VALUES. Acts on the state already
                    computed and turns the state into text for the display.
                    NOTE: switch does not take ranges, only constants. That
                    is why it first decides with if and then acts with switch.
    for          -> repeats a KNOWN number of times. Walks through the three
                    channels of the RGB LED and the steps of the S.O.S. pattern.
    while        -> repeats WHILE something holds. Arduino's own loop() is,
                    at heart, a while(true).

  ============================================================================
  PRIOR RESEARCH 2: TEMPERATURE AND HUMIDITY SENSOR (DHT)
  ============================================================================
  A single component measures both quantities.

     DHT11: temperature 0 to 50 C (+/-2 C), humidity 20-90 % (+/-5 %)
     DHT22: temperature -40 to 80 C (+/-0.5 C), humidity 0-100 % (+/-2 %)

  Inside it has two sensors in the same capsule: for humidity, a substrate
  between two electrodes whose CAPACITANCE changes as it absorbs water vapor;
  for temperature, an NTC thermistor, a resistor whose value drops as it
  heats up.

  It talks over ONE SINGLE WIRE with its own protocol (it is not I2C or SPI):
  the micro pulls the line low for about 18 ms, releases it, and the sensor
  answers with 40 bits. Each bit is encoded by the LENGTH of the high pulse:
  ~26 us is a 0 and ~70 us is a 1. That is why a library is used.

  IMPORTANT LIMIT: it does not allow more than one reading per second.
  Querying it faster returns NaN.

  ============================================================================
  PRIOR RESEARCH 3: DARKNESS DETECTOR (LDR)
  ============================================================================
  A photoresistor (LDR) is a resistor whose value CHANGES with the light it
  receives: in the dark it rises to megaohms and in light it drops to a few
  hundred ohms.

  Since Arduino only measures VOLTAGE and not resistance, a VOLTAGE DIVIDER
  is built: the LDR in series with a fixed 10k resistor. The midpoint goes to
  an analog input. When the LDR changes, the voltage split changes and
  analogRead() picks it up.

  The simulator module already has the divider built in and delivers the
  signal ready on its AO pin. It returns 0-1023: LOW values mean darkness.

  ============================================================================
  PRIOR RESEARCH 4: THE 1602 LCD SCREEN
  ============================================================================
  1602 = 16 columns x 2 rows, with an HD44780 controller, a standard since
  the eighties. It is used in 4-BIT MODE: each byte is sent in two halves,
  using 4 data pins instead of 8.

  Control pins:
     RS -> says whether what is sent is a COMMAND (0) or a CHARACTER (1)
     E  -> enable pulse; the data is read on its edge

  CONTRAST IS THE PROBLEM: the V0 pin needs an in-between voltage. With
  nothing connected there the screen looks all white and the code seems to
  be failing; it is the number one mistake with this display.

  The usual fix is a potentiometer, which also lets you adjust it. Without a
  potentiometer, a fixed resistor between V0 and GND works: 1k to start,
  2.2k if it looks pale, 470 if it looks too dark. It stays fixed, but it is
  readable.

  And if neither is available, set USAR_LCD to false and hand in variants
  A, B and C, which is already more than required.

  ============================================================================
  PRIOR RESEARCH 5: DOES ARDUINO SUPPORT THREADS AND TASKS?
  ============================================================================
  The UNO's ATmega328P has ONE core and no operating system: there are NO
  real threads. But there IS CONCURRENCY, which is not the same as parallelism.

     Sequential  -> one instruction after another, blocking
     Concurrent  -> several tasks MAKE PROGRESS INTERLEAVED    (yes, with millis)
     Parallel    -> several tasks run AT THE SAME TIME         (no: 1 core)
     Distributed -> tasks on different MACHINES, via messages  (yes, with a network)

  This program REQUIRES it: it has to read the DHT every 2 s, read the light
  every 200 ms, refresh the screen every 500 ms and sound an S.O.S. whose
  symbols last 150 or 450 ms. All at once. With delay() the screen would
  freeze while the alarm sounds.

  That is why there is NOT A SINGLE delay() INSIDE loop(), and even the
  S.O.S. is written as a state machine that advances step by step.

  ============================================================================
  THRESHOLDS: WHERE THEY COME FROM (they are not made up)
  ============================================================================
  BODY TEMPERATURE - commonly used clinical ranges:
     < 36.0 C ........ HYPOTHERMIA
     36.0 - 37.2 C ... NORMAL      (the accepted mean is 36.5-37.0)
     37.3 - 38.9 C ... FEVER       (caution)
     >= 39.0 C ....... CRITICAL    (high fever)

  INDOOR RELATIVE HUMIDITY - the US EPA and the ASHRAE 55 standard recommend
  keeping indoor air between 30 % and 60 % to limit mold and dust mites;
  below 20 % respiratory irritation appears:
     30 - 60 % ....... NORMAL
     20-30 % / 60-70 % CAUTION
     < 20 % or > 70 %  CRITICAL

  HONEST WARNING: the DHT11 is an AMBIENT sensor, not a clinical thermometer.
  Its +/-2 C accuracy is huge for measuring fever, where one degree decides.
  Here it is used to DEMONSTRATE the threshold logic. A real product would
  need an MLX90614 infrared sensor or a DS18B20.

  ============================================================================
  ALARM PRIORITY (three subsystems want the same buzzer)
  ============================================================================
  There is only one buzzer and three options may want to use it. It is
  resolved with an explicit hierarchy, from most to least serious:

     1. CRITICAL temperature .... S.O.S.
     2. CRITICAL humidity ....... S.O.S.
     3. Darkness (option C) ..... S.O.S.
     4. Temperature or humidity at CAUTION ... steady buzz
     5. All normal .............. silence

  ============================================================================
  WIRING (checked in Wokwi: 7 parts, 0 errors)
  ============================================================================
     DHT      DATA -> D2      VCC -> 5V    GND -> GND
     Buzzer   (+)  -> D8      (-)  -> GND
     RGB LED  R -> D5   G -> D6   B -> D9   COM -> GND
     LDR      AO   -> A0      VCC -> 5V    GND -> GND
     LCD1602  RS -> D12   E -> D11   D4 -> D7   D5 -> D4   D6 -> D3   D7 -> D10
              VSS/RW/K -> GND    VDD/A -> 5V    V0 -> 10k potentiometer

  WHY THOSE PINS: the RGB needs real PWM, so 5, 6 and 9 are reserved for it.
  Pins 3 and 11 are avoided for PWM because tone() uses Timer2, which is the
  same timer as the PWM on those two pins: the color would change on its own
  when the alarm sounds. The LCD can go on 3 and 11 because it only uses
  digitalWrite.

  ============================================================================
  LIBRARIES
  ============================================================================
     Adafruit's "DHT sensor library" + "Adafruit Unified Sensor"
     LiquidCrystal comes bundled with the IDE.
  ============================================================================
*/

#include <LiquidCrystal.h>
#include <DHT.h>

// ---------------------------------------------------------------------------
// Hardware
// ---------------------------------------------------------------------------
#define PIN_DHT   2
#define TIPO_DHT  DHT11        // the one in the Elegoo kit is the DHT11, the blue part.
                               // In Wokwi the part is a DHT22: there you have to
                               // change this line, and only this one.

const int PIN_ZUMBADOR = 8;

// ---------------------------------------------------------------------------
// WHAT TYPE OF BUZZER IS CONNECTED
//
// Passive : does not sound on its own; it needs the frequency from tone().
// Active  : has its own oscillator; giving it power is enough.
//
// The one in the build is ACTIVE, checked with the Prueba_Zumbador sketch: it
// sounded in the steady 5V phase and not in the tone() one. That is why this is false.
//
// An active buzzer cannot play different tones, but the two alarms can
// still be told apart just as well, because what sets them apart is the
// RHYTHM: the buzz is steady and the S.O.S. is the Morse pattern.
// ---------------------------------------------------------------------------
const bool ZUMBADOR_PASIVO = false;

// ---------------------------------------------------------------------------
// IS A SCREEN CONNECTED?  (the display variant)
//
// The LCD needs a potentiometer for contrast: the V0 pin needs an
// in-between voltage, and without it the screen looks all white. Without a potentiometer
// there are two ways out:
//
//   a) Leave this false. Options A, B and C keep working in full,
//      and just one of the four was enough, so it is more than covered.
//
//   b) Replace the potentiometer with a fixed resistor between V0 and GND
//      (start with 1k; if it looks too pale try 2.2k, if too dark 470).
//      It cannot be adjusted afterwards, but it is readable. Then set this to true.
//
// With this false the program does not even touch the six LCD pins, so
// they stay free in case they are needed for something else.
// ---------------------------------------------------------------------------
const bool USAR_LCD = false;
const int PIN_ROJO     = 5;    // PWM
const int PIN_VERDE    = 6;    // PWM
const int PIN_AZUL     = 9;    // PWM
const int PIN_LDR      = A0;

const bool CATODO_COMUN = true;   // false if the RGB is common anode

// LiquidCrystal(RS, E, D4, D5, D6, D7)
LiquidCrystal lcd(12, 11, 7, 4, 3, 10);
DHT dht(PIN_DHT, TIPO_DHT);

// ---------------------------------------------------------------------------
// Thresholds justified above
// ---------------------------------------------------------------------------
const float T_HIPOTERMIA = 36.0;
const float T_NORMAL_MAX = 37.2;
const float T_FIEBRE_MAX = 38.9;

const float H_CRITICA_BAJA = 20.0;
const float H_NORMAL_MIN   = 30.0;
const float H_NORMAL_MAX   = 60.0;
const float H_CRITICA_ALTA = 70.0;

// analogRead: below this, there is considered to be NO light
const int UMBRAL_OSCURIDAD = 300;

// ---------------------------------------------------------------------------
// Rhythms of the concurrent tasks (ms). No delay() inside loop().
// ---------------------------------------------------------------------------
const unsigned long PERIODO_DHT      = 2000;   // the DHT does not allow faster
const unsigned long PERIODO_LUZ      = 200;
const unsigned long PERIODO_PANTALLA = 500;
const unsigned long PERIODO_SERIE    = 2000;
const unsigned long UNIDAD_MORSE     = 150;

// ---------------------------------------------------------------------------
// States
// ---------------------------------------------------------------------------
enum Nivel { SIN_LECTURA, NORMAL, PRECAUCION, CRITICO };

// Which alarm is sounding right now
enum Alarma { SIN_ALARMA, ZUMBIDO, SOS };

float temperatura = 0, humedad = 0;
int   luz = 0;
bool  hayLuz = true;
bool  lecturaOk = false;

Nivel nivelTemp = SIN_LECTURA;
Nivel nivelHum  = SIN_LECTURA;
Alarma alarmaActual = SIN_ALARMA, alarmaAnterior = SIN_ALARMA;

unsigned long tDht = 0, tLuz = 0, tPantalla = 0, tSerie = 0, tMorse = 0;
bool alternaPantalla = false;

// ---------------------------------------------------------------------------
// S.O.S. pattern in Morse, in units. The EVEN indexes sound and the
// ODD ones are silent, because the pattern always alternates: storing only the
// durations saves half the table.
//    S = . . .    O = _ _ _    S = . . .
// ---------------------------------------------------------------------------
const uint8_t PATRON_SOS[] = {
  1, 1, 1, 1, 1, 3,     // S and letter gap
  3, 1, 3, 1, 3, 3,     // O and letter gap
  1, 1, 1, 1, 1, 7      // S and message gap
};
const int PASOS_SOS = sizeof(PATRON_SOS) / sizeof(PATRON_SOS[0]);
int  pasoMorse = 0;
bool morseArrancado = false;

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(9600);

  // for: walks through the three RGB channels. Known number of passes.
  const int canales[] = { PIN_ROJO, PIN_VERDE, PIN_AZUL };
  for (int i = 0; i < 3; i++) pinMode(canales[i], OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);

  if (USAR_LCD) {
    lcd.begin(16, 2);
    lcd.print(F("Env. station"));
    lcd.setCursor(0, 1);
    lcd.print(F("ITLA"));
  }

  dht.begin();

  Serial.println(F("== Environmental station =="));
  Serial.println(F("Cristian Carrera"));
  Serial.println(F("Temperature + humidity + light + display"));
  Serial.println();

  // Three-color test: checks the RGB wiring at a glance.
  ponerColor(255, 0, 0); delay(300);
  ponerColor(0, 255, 0); delay(300);
  ponerColor(0, 0, 255); delay(300);
  ponerColor(0, 0, 0);

  if (USAR_LCD) lcd.clear();
}

// ---------------------------------------------------------------------------
// loop() = cooperative scheduler. Not a single delay().
// (The three delay(300) calls in setup are the initial color test, before
//  there is anything to block: at that point the program measures nothing yet.)
// ---------------------------------------------------------------------------
void loop() {
  unsigned long ahora = millis();

  tareaLeerDHT(ahora);        // options A and B
  tareaLeerLuz(ahora);        // option C
  tareaDecidirAlarma();       // hierarchy among the three
  tareaLuzYSonido(ahora);
  tareaPantalla(ahora);       // option D
  tareaSerie(ahora);
}

// ===========================================================================
// TASK 1 - Temperature and humidity (options A and B)
// ===========================================================================
void tareaLeerDHT(unsigned long ahora) {
  if (ahora - tDht < PERIODO_DHT) return;
  tDht = ahora;

  float h = dht.readHumidity();
  float t = dht.readTemperature();

  // isnan detects a failed reading: loose wire or a query that came too fast.
  // It must ALWAYS be checked.
  if (isnan(h) || isnan(t)) {
    lecturaOk = false;
    nivelTemp = nivelHum = SIN_LECTURA;
    Serial.println(F("ERROR: could not read the DHT sensor"));
    return;
  }

  lecturaOk   = true;
  temperatura = t;
  humedad     = h;
  nivelTemp   = clasificarTemperatura(t);
  nivelHum    = clasificarHumedad(h);
}

// if/else if because the conditions are RANGES.
Nivel clasificarTemperatura(float t) {
  if (t < T_HIPOTERMIA)      return PRECAUCION;   // hypothermia also warns
  else if (t <= T_NORMAL_MAX) return NORMAL;
  else if (t <= T_FIEBRE_MAX) return PRECAUCION;
  else                        return CRITICO;
}

Nivel clasificarHumedad(float h) {
  if (h < H_CRITICA_BAJA)      return CRITICO;
  else if (h < H_NORMAL_MIN)   return PRECAUCION;
  else if (h <= H_NORMAL_MAX)  return NORMAL;
  else if (h <= H_CRITICA_ALTA) return PRECAUCION;
  else                          return CRITICO;
}

// ===========================================================================
// TASK 2 - Darkness detector (option C)
// ===========================================================================
void tareaLeerLuz(unsigned long ahora) {
  if (ahora - tLuz < PERIODO_LUZ) return;
  tLuz = ahora;

  luz    = analogRead(PIN_LDR);
  hayLuz = (luz >= UMBRAL_OSCURIDAD);
}

// ===========================================================================
// TASK 3 - Alarm hierarchy
// One buzzer and three subsystems that want it. It is decided here, in a
// single place, instead of each task writing on its own and stepping on each other.
// ===========================================================================
void tareaDecidirAlarma() {
  if (nivelTemp == CRITICO || nivelHum == CRITICO) {
    alarmaActual = SOS;                       // 1 and 2: the most serious
  } else if (!hayLuz) {
    alarmaActual = SOS;                       // 3: darkness (option C)
  } else if (nivelTemp == PRECAUCION || nivelHum == PRECAUCION) {
    alarmaActual = ZUMBIDO;                   // 4: caution
  } else {
    alarmaActual = SIN_ALARMA;                // 5
  }

  // When the alarm changes, the S.O.S. restarts so it begins at the
  // first dot and not in the middle of the message.
  if (alarmaActual != alarmaAnterior) {
    pasoMorse = 0;
    morseArrancado = false;
    callar();
    alarmaAnterior = alarmaActual;
  }
}

// ===========================================================================
// TASK 4 - LED color and sound
// switch because the alarm is already a discrete value.
// ===========================================================================
void tareaLuzYSonido(unsigned long ahora) {

  // --- Color: the more serious level of temperature and humidity wins ----
  Nivel peor = (nivelTemp > nivelHum) ? nivelTemp : nivelHum;

  if (!hayLuz && peor == NORMAL) {
    ponerColor(0, 0, 120);              // dim blue: darkness, no fever
  } else {
    switch (peor) {
      case SIN_LECTURA: ponerColor(60, 60, 60); break;   // dim white
      case NORMAL:      ponerColor(0, 255, 0);  break;   // GREEN
      case PRECAUCION:  ponerColor(255, 90, 0); break;   // ORANGE
      case CRITICO:     ponerColor(255, 0, 0);  break;   // RED
    }
  }

  // --- Sound ------------------------------------------------------------
  switch (alarmaActual) {
    case SIN_ALARMA:
      callar();
      break;

    case ZUMBIDO:
      // STEADY tone for as long as the state lasts.
      // Calling tone() repeatedly with the same frequency does not reset
      // anything, so it is safe to do it on every pass.
      sonar(800);
      break;

    case SOS:
      alarmaSOS(ahora);
      break;
  }
}

// ---------------------------------------------------------------------------
// S.O.S. as a STATE MACHINE: it cannot use delay() because the screen and
// the sensors must keep working while it sounds.
// ---------------------------------------------------------------------------
void alarmaSOS(unsigned long ahora) {
  // On entry the first symbol has to sound RIGHT AWAY. Without this
  // check it would wait for the length of step 0 before emitting anything
  // and the first dot would be lost.
  if (!morseArrancado) {
    morseArrancado = true;
    tMorse = ahora;
    aplicarPasoMorse();
    return;
  }

  unsigned long duracion = (unsigned long)PATRON_SOS[pasoMorse] * UNIDAD_MORSE;
  if (ahora - tMorse < duracion) return;
  tMorse = ahora;

  pasoMorse++;
  if (pasoMorse >= PASOS_SOS) pasoMorse = 0;
  aplicarPasoMorse();
}

void aplicarPasoMorse() {
  if (pasoMorse % 2 == 0) sonar(1000);
  else                    callar();
}

// ---------------------------------------------------------------------------
// A single gateway for sound, valid for both buzzer types. That way
// the rest of the program says "sound" or "be quiet" without knowing which
// one is connected; if the part changes, one line is touched and nothing else.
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
// TASK 5 - Display (option D)
// The LCD is slow, so it has its own task and its own rhythm.
// It alternates two screens to fit in 16x2 without cutting information.
// ===========================================================================
void tareaPantalla(unsigned long ahora) {
  if (!USAR_LCD) return;                 // no screen, nothing to do
  if (ahora - tPantalla < PERIODO_PANTALLA) return;
  tPantalla = ahora;

  // Every two refreshes it switches screen (1 second per screen)
  static uint8_t contador = 0;
  if (++contador >= 2) { contador = 0; alternaPantalla = !alternaPantalla; }

  lcd.setCursor(0, 0);
  if (!lecturaOk) {
    lcd.print(F("Sensor: no data "));
  } else if (!alternaPantalla) {
    lcd.print(F("T:"));
    lcd.print(temperatura, 1);
    lcd.print(F("C H:"));
    lcd.print(humedad, 0);
    lcd.print(F("% "));
  } else {
    lcd.print(F("LDR:"));
    lcd.print(luz);
    lcd.print(hayLuz ? F(" BRIGHT ") : F(" DARK   "));
    lcd.print(F("   "));
  }

  lcd.setCursor(0, 1);
  lcd.print(textoEstado());
}

// ---------------------------------------------------------------------------
// Text of exactly 16 characters. Padding with spaces avoids calling
// lcd.clear(), which makes the screen flicker annoyingly.
// ---------------------------------------------------------------------------
const __FlashStringHelper *textoEstado() {
  if (!lecturaOk) return F("Waiting...      ");

  switch (alarmaActual) {
    case SOS:
      if (nivelTemp == CRITICO) return F("TEMP CRIT. - SOS");
      if (nivelHum  == CRITICO) return F("HUM. CRIT. - SOS");
      return F("NO LIGHT -S.O.S.");
    case ZUMBIDO:
      if (nivelTemp == PRECAUCION) return F("CAUTION: TEMP   ");
      return F("CAUTION: HUM.   ");
    case SIN_ALARMA:
      return F("NORMAL - ALL OK ");
  }
  return F("                ");
}

// ===========================================================================
// TASK 6 - Serial monitor
// ===========================================================================
void tareaSerie(unsigned long ahora) {
  if (ahora - tSerie < PERIODO_SERIE) return;
  tSerie = ahora;
  if (!lecturaOk) return;

  Serial.print(F("T: "));   Serial.print(temperatura, 1);
  Serial.print(F(" C | H: ")); Serial.print(humedad, 0);
  Serial.print(F(" % | Light: ")); Serial.print(luz);
  Serial.print(hayLuz ? F(" (bright)") : F(" (DARK)"));
  Serial.print(F(" | State: "));
  Serial.println(textoEstado());
}

// ---------------------------------------------------------------------------
// Writes a color to the RGB LED. If it is common anode the values must be
// inverted, because in that variant the color lights up with LESS voltage.
// ---------------------------------------------------------------------------
void ponerColor(int r, int g, int b) {
  if (!CATODO_COMUN) { r = 255 - r; g = 255 - g; b = 255 - b; }
  analogWrite(PIN_ROJO,  r);
  analogWrite(PIN_VERDE, g);
  analogWrite(PIN_AZUL,  b);
}
