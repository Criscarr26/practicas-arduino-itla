/*
  ============================================================================
  Serial port telemetry  -  board firmware
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.

  Part 2 is the reader program, written in Python, in the folder next to
  this one: lector_distancia.py

  ============================================================================
  THE GOAL
  ============================================================================
  The starting idea was this: "GET OUT of Arduino... read through the port,
  from another language, what it senses".
  And instead of starting from scratch, convert one of the projects already done.

  So NOTHING new is built here. The wiring of the distance sensor project
  -with its two buzzers- is reused as is, and what is added is that the
  board, besides warning with sound, PUBLISHES every reading over the serial
  port so another program can receive it.

  Not a single wire moves.

  ============================================================================
  WHY THIS MAKES SENSE AND IS NOT A WHIM
  ============================================================================
  A microcontroller is great at measuring the physical world in real time,
  but terrible at keeping history and analyzing: the UNO has 2 KB of RAM.
  A computer is exactly the opposite.

  The natural division of labor is then:

        Arduino  ->  senses and warns   (real time, close to the hardware)
        Python   ->  receives, stores, analyzes and plots

  It is also a case of DISTRIBUTED PROGRAMMING: two programs, on two
  different machines, that share no memory and coordinate only through
  messages. It is the third step of the topic:

        Sequential  -> one instruction after another
        Concurrent  -> several tasks interleaved on one core     (the loop)
        Parallel    -> several at once on several cores          (not here)
        Distributed -> on different MACHINES, through messages   (this)

  ============================================================================
  PRIOR RESEARCH 1: HOW ARDUINO TALKS TO A COMPUTER
  ============================================================================
  The UNO R3 has no WiFi or Bluetooth. Its channel is the SERIAL PORT, the
  same USB cable used to upload the program.

  Inside the cable, the ATmega328P speaks UART: it sends bits one at a time
  over a single wire. A modern computer has no physical serial port, so the
  board has a second chip that translates UART to USB. On the original UNO it
  is an ATmega16U2; on clones and many Elegoo boards it is a CH340, which
  usually needs its own driver.

  The operating system sees the result as a COM PORT, and any language that
  can open that port can read what the board writes.

  BAUD RATE. Serial.begin(9600) sets the speed to 9600 bits per second.
  There is no automatic negotiation: both sides MUST use the same number.
  If they do not match, you do not get partial garbage: you get total garbage.

  ============================================================================
  PRIOR RESEARCH 2: WHY CSV AND NOT PRETTY TEXT
  ============================================================================
  The board could send "Distance: 45.2 cm", which reads nicely. The problem
  is that on the other side there is a program, not a person, and it would
  have to start cutting strings to get the number out.

  That is why CSV is sent: comma-separated values, one record per line.

        LECTURA,MILIS,DISTANCIA_CM,ZONA,ESTADO
        1,2431,45.2,CERCA,DETENIDA

  It is the simplest format Python understands right away, and it also opens
  as is in Excel. The first line is the HEADER: it names each column, so the
  reader does not depend on the order.

  When there is no echo, -1 is sent as the distance. An impossible value was
  chosen instead of leaving the field empty, because an empty field throws
  the commas off.

  ============================================================================
  PRIOR RESEARCH 3: THE AUTO-RESET, WHICH SURPRISES EVERYONE
  ============================================================================
  When the computer opens the port, the DTR signal RESETS the board.
  In other words, the Arduino starts from zero right when Python connects.

  That has two consequences:

    1. The reader has to wait a couple of seconds before trusting what
       arrives, or it will get lines cut in half.
    2. The reading counter always starts at 1 in each session, and millis()
       also starts at 0. That is expected, not a bug.

  ============================================================================
  PRIOR RESEARCH 4: CONTROL STRUCTURES
  ============================================================================
    if / else if -> decides by RANGES. Sorts the distance into zones and
                    decides whether it is time to send over the port.
    switch       -> picks among discrete VALUES. Acts on the zone already
                    computed and turns it into the text that travels in the CSV.
    for          -> repeats a KNOWN number of times: the three sensor
                    readings used to compute the median.
    while        -> there is none in the sketch, on purpose: it would block
                    the board. Where it does appear, and where it belongs, is
                    in the two readers on the other side: the loop that
                    listens to the port is a while in Python and another in
                    C#. That makes sense, because there nobody knows how many
                    lines will arrive, and waiting costs nothing: that machine
                    has no sensor to look after.

  ============================================================================
  PRIOR RESEARCH 5: DOES ARDUINO SUPPORT THREADS OR TASKS?
  ============================================================================
  Real threads: NO. The ATmega328P has a single core and no operating system
  or scheduler, so there is nothing to share time between threads.

  Concurrency: YES, and that is what this program does. Three things must be
  kept apart:

    Sequential  -> one instruction after another, blocking
    Concurrent  -> several tasks MAKE PROGRESS INTERLEAVED  (yes, with millis)
    Parallel    -> several tasks run AT THE SAME TIME       (no: a single core)

  Here loop() does no work: it hands out turns. Each task checks the clock
  and, if it is not its turn yet, returns control right away. That way the
  measuring, the sound and the sending over the port move forward as if they
  were independent.

  And here a fourth step shows up:

    Distributed -> tasks on different MACHINES, coordinated by messages

  Which is exactly what the board and the computer are: two programs that
  share no memory and only talk over the serial port.


  ============================================================================
  WIRING - the same as sensor_distancia, nothing changed
  ============================================================================
     HC-SR04                 Arduino
       VCC ---------------->   5V
       GND ---------------->   GND
       TRIG --------------->   pin 3
       ECHO --------------->   pin 2

     RHYTHM buzzer           Arduino
       + (long) ----------->   pin 9
       - (short) ---------->   GND

     STEADY buzzer           Arduino
       + (long) ----------->   pin 8
       - (short) ---------->   GND

  And the USB cable, which besides powering the board is how the data
  travels to Python.
  ============================================================================
*/

// ---------------------------------------------------------------------------
// Pin map - identical to sensor_distancia
// ---------------------------------------------------------------------------
const int PIN_ECHO = 2;
const int PIN_TRIG = 3;

const int PIN_ZUMBADOR_RITMO = 9;   // beeps faster the closer it gets
const int PIN_ZUMBADOR_FIJO  = 8;   // steady tone when it is time to STOP

const int PIN_LED = 13;             // on-board LED, with its resistor

// ---------------------------------------------------------------------------
// Type of each buzzer (see sensor_distancia).
// On the UNO, tone() only sounds on one pin at a time: the two cannot both
// be passive.
// ---------------------------------------------------------------------------
const bool RITMO_ES_PASIVO = false;
const bool FIJO_ES_PASIVO  = true;

// Set to false to capture data silently, if the beeping gets in the way
// when recording the video. Measuring and sending stay the same.
const bool SONIDO_ACTIVO = true;

// ---------------------------------------------------------------------------
// Thresholds, derived from the sensor's range
// ---------------------------------------------------------------------------
const float DISTANCIA_MAXIMA = 400.0;                  // cm, datasheet
const float UMBRAL_LEJOS  = DISTANCIA_MAXIMA * 0.50;   // 200 cm
const float UMBRAL_MEDIO  = DISTANCIA_MAXIMA * 0.26;   // 104 cm
const float UMBRAL_MINIMO = 2.0;                       // the sensor does not go below 2

const float DISTANCIA_CONTINUO =  10.0;
const float DISTANCIA_AVISO    = 100.0;
const unsigned long INTERVALO_MIN =  60;
const unsigned long INTERVALO_MAX = 800;

const unsigned long TIEMPO_LIMITE_ECO = 25000UL;

// ---------------------------------------------------------------------------
// Rhythms. No delay() inside the loop.
// ---------------------------------------------------------------------------
const unsigned long PERIODO_MEDICION = 60;    // the HC-SR04 needs >= 50 ms
const unsigned long PERIODO_ENVIO    = 200;   // 5 lines per second

const int TONO_PITIDO = 1000;
const int TONO_PARADA = 1800;

// ---------------------------------------------------------------------------
enum Zona { FUERA_DE_RANGO, ZONA_LEJANA, ZONA_MEDIA, ZONA_CERCANA };

// ---------------------------------------------------------------------------
float distancia  = -1.0;
Zona  zonaActual = FUERA_DE_RANGO;
bool  enMarcha   = false;
bool  sonando    = false;

unsigned long intervaloActual = INTERVALO_MAX;
unsigned long numeroLectura   = 0;

unsigned long tMedicion = 0;
unsigned long tPitido   = 0;
unsigned long tEnvio    = 0;

// ===========================================================================
void setup() {
  Serial.begin(9600);

  pinMode(PIN_TRIG,           OUTPUT);
  pinMode(PIN_ECHO,           INPUT);
  pinMode(PIN_LED,            OUTPUT);
  pinMode(PIN_ZUMBADOR_RITMO, OUTPUT);
  pinMode(PIN_ZUMBADOR_FIJO,  OUTPUT);

  digitalWrite(PIN_TRIG, LOW);

  // The HEADER goes first and only once. Python uses it to learn the name of
  // each column, instead of relying on the order.
  Serial.println(F("LECTURA,MILIS,DISTANCIA_CM,ZONA,ESTADO"));
}

// ---------------------------------------------------------------------------
void loop() {
  unsigned long ahora = millis();

  tareaMedirDistancia(ahora);
  tareaSonido(ahora);
  tareaEnviar(ahora);
}

// ===========================================================================
// TASK 1 - Measure and classify
// ===========================================================================
void tareaMedirDistancia(unsigned long ahora) {
  if (ahora - tMedicion < PERIODO_MEDICION) return;
  tMedicion = ahora;

  distancia  = medirDistanciaFiltrada();
  zonaActual = clasificarZona(distancia);
  intervaloActual = intervaloPorDistancia(distancia);

  enMarcha = (zonaActual == ZONA_LEJANA || zonaActual == ZONA_MEDIA);
}

// ---------------------------------------------------------------------------
float medirDistanciaCruda() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  unsigned long duracion = pulseIn(PIN_ECHO, HIGH, TIEMPO_LIMITE_ECO);
  if (duracion == 0) return -1.0;

  return (duracion / 29.1) / 2.0;      // the /2 is for the round trip
}

// ---------------------------------------------------------------------------
// Median of three, not the average: one wild sensor reading would ruin the
// average, but when three values are sorted the odd one ends up at an edge.
// ---------------------------------------------------------------------------
float medirDistanciaFiltrada() {
  float m[3];
  for (int i = 0; i < 3; i++) {
    m[i] = medirDistanciaCruda();
    delayMicroseconds(500);
  }
  if (m[0] > m[1]) intercambiar(m[0], m[1]);
  if (m[1] > m[2]) intercambiar(m[1], m[2]);
  if (m[0] > m[1]) intercambiar(m[0], m[1]);
  return m[1];
}

void intercambiar(float &a, float &b) { float t = a; a = b; b = t; }

// ---------------------------------------------------------------------------
Zona clasificarZona(float d) {
  if (d < UMBRAL_MINIMO)  return FUERA_DE_RANGO;
  if (d > UMBRAL_LEJOS)   return ZONA_LEJANA;
  if (d > UMBRAL_MEDIO)   return ZONA_MEDIA;
  return ZONA_CERCANA;
}

// ---------------------------------------------------------------------------
unsigned long intervaloPorDistancia(float d) {
  if (d < UMBRAL_MINIMO)        return INTERVALO_MAX;
  if (d <= DISTANCIA_CONTINUO)  return 0;
  if (d >= DISTANCIA_AVISO)     return INTERVALO_MAX;
  float t = (d - DISTANCIA_CONTINUO) / (DISTANCIA_AVISO - DISTANCIA_CONTINUO);
  return INTERVALO_MIN + (unsigned long)(t * (INTERVALO_MAX - INTERVALO_MIN));
}

// ===========================================================================
// TASK 2 - The two buzzers and the LED (same as in sensor_distancia)
// ===========================================================================
void tareaSonido(unsigned long ahora) {
  if (!SONIDO_ACTIVO) return;

  // STEADY buzzer: the order to stop. It never pulses.
  if (enMarcha || zonaActual == FUERA_DE_RANGO) callarFijo(); else sonarFijo();

  // RHYTHM buzzer: how far away we are.
  if (zonaActual == FUERA_DE_RANGO) {
    digitalWrite(PIN_LED, LOW);
    callarRitmo();
    sonando = false;
    return;
  }

  if (intervaloActual == 0) {          // so close it no longer pauses
    digitalWrite(PIN_LED, HIGH);
    sonarRitmo();
    sonando = true;
    return;
  }

  if (ahora - tPitido >= intervaloActual) {
    tPitido = ahora;
    sonando = !sonando;
    digitalWrite(PIN_LED, sonando);
    if (sonando) sonarRitmo(); else callarRitmo();
  }
}

void sonarEn(int pin, bool esPasivo, int frecuencia) {
  if (esPasivo) tone(pin, frecuencia); else digitalWrite(pin, HIGH);
}
void callarEn(int pin, bool esPasivo) {
  if (esPasivo) noTone(pin); else digitalWrite(pin, LOW);
}

void sonarRitmo()  { sonarEn(PIN_ZUMBADOR_RITMO, RITMO_ES_PASIVO, TONO_PITIDO); }
void callarRitmo() { callarEn(PIN_ZUMBADOR_RITMO, RITMO_ES_PASIVO); }
void sonarFijo()   { sonarEn(PIN_ZUMBADOR_FIJO, FIJO_ES_PASIVO, TONO_PARADA); }
void callarFijo()  { callarEn(PIN_ZUMBADOR_FIJO, FIJO_ES_PASIVO); }

// ===========================================================================
// TASK 3 - Publish the reading over the serial port
//
// This is the task that gives the exercise its point: it is what makes the data
// leave the board and become available to another language.
// ===========================================================================
void tareaEnviar(unsigned long ahora) {
  if (ahora - tEnvio < PERIODO_ENVIO) return;
  tEnvio = ahora;

  numeroLectura++;

  Serial.print(numeroLectura);   Serial.print(',');
  Serial.print(ahora);           Serial.print(',');
  Serial.print(distancia, 1);    Serial.print(',');   // -1.0 if there was no echo
  Serial.print(nombreZona(zonaActual));  Serial.print(',');
  Serial.println(enMarcha ? F("EN_MARCHA") : F("DETENIDA"));
}

// No spaces or accents: these are CSV values, not text for reading.
const __FlashStringHelper *nombreZona(Zona z) {
  switch (z) {
    case ZONA_LEJANA:  return F("LEJOS");
    case ZONA_MEDIA:   return F("MEDIA");
    case ZONA_CERCANA: return F("CERCA");
    default:           return F("SIN_ECO");
  }
}
