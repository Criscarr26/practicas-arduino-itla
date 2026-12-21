/*
  ============================================================================
  Super Mario Bros melody, with synchronized light
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.
  Duration : about 9 seconds per pass (timed, not estimated)

  ============================================================================
  PRIOR RESEARCH
  ============================================================================

  1) STATEMENT TO TURN AN LED ON AND OFF
  --------------------------------------
  Two statements that work together:

     pinMode(pin, OUTPUT);        // declared ONCE, inside setup()
                                  // tells the board that this pin will
                                  // SUPPLY current instead of reading it

     digitalWrite(pin, HIGH);     // ON:  sets the pin to 5 V
     digitalWrite(pin, LOW);      // OFF: sets the pin to 0 V

  Important detail: digitalWrite() alone is not enough. If pinMode() is
  forgotten, the pin stays an input and the LED barely glows, because an
  input can only supply a few microamps.

  The LED ALWAYS has a series resistor (220 ohms in this build). Without it,
  too much current flows and the LED, the pin, or both burn out.

  2) STATEMENT TO PLAY A TONE WITH A DURATION AND TO SILENCE IT
  -------------------------------------------------------------
     tone(pin, frecuencia);              // sounds INDEFINITELY
     tone(pin, frecuencia, duracion);    // sounds for "duracion" milliseconds
     noTone(pin);                        // SILENCES the pin

  How it works inside: tone() does not play audio. It generates a square
  wave, that is, it switches the pin on and off thousands of times per
  second. If it does so 440 times per second, the buzzer vibrates at 440 Hz
  and we hear an A. That is why a PASSIVE BUZZER is needed: an active one
  has its own oscillator and always sounds the same; it cannot change notes.

  Three details worth knowing:

    a) tone() with a duration does NOT BLOCK. The statement returns control
       right away and the tone keeps sounding in the background, thanks to a
       microcontroller timer. That is why a delay() has to follow it if you
       want to wait for it to finish.

    b) tone() uses the ATmega328P's Timer2, the same one analogWrite() uses
       on pins 3 and 11. While a tone is playing, those two pins lose their
       PWM ability.

    c) Only ONE tone can sound at a time on the whole board. Calling tone()
       on another pin cuts off the previous one.

  ============================================================================
  WIRING
  ============================================================================
     Pin 8  ---- (+) PASSIVE buzzer (-) ---- GND
     Pin 13 ---- (+) LED (-) ---- 220 ohm resistor ---- GND

  Pin 13 on the UNO already has an LED soldered on the board, so the melody
  shows even without the external LED connected.

  ============================================================================
  HOW THE MELODY IS BUILT
  ============================================================================
  A melody is two lists walked in parallel:

     notas[]      -> the frequency of each note, in hertz (0 = rest)
     duraciones[] -> how long each note lasts, as a divisor of a whole note
                     (4 = quarter, 8 = eighth, 16 = sixteenth)

  The classic Arduino calculation is:

     duracionNota = 1000 / duraciones[i];

  that is: a quarter note (4) lasts 1000/4 = 250 ms.
  ============================================================================
*/

// ---------------------------------------------------------------------------
// Note frequencies, in hertz. Only the ones the melody uses are defined,
// so a full pitches.h file does not have to be dragged along.
// The letter S means sharp (#). The number is the octave.
// ---------------------------------------------------------------------------
#define NOTE_C4   262
#define NOTE_E4   330
#define NOTE_G4   392
#define NOTE_A4   440
#define NOTE_AS4  466
#define NOTE_B4   494
#define NOTE_C5   523
#define NOTE_D5   587
#define NOTE_E5   659
#define NOTE_F5   698
#define NOTE_G5   784
#define NOTE_A5   880
#define NOTE_AS5  932
#define NOTE_B5   988
#define NOTE_C6  1047
#define NOTE_D6  1175
#define NOTE_E6  1319
#define NOTE_F6  1397
#define NOTE_G6  1568
#define NOTE_A6  1760
#define REPOSO      0    // rest

// ---------------------------------------------------------------------------
// Pin map
// ---------------------------------------------------------------------------
const int PIN_ZUMBADOR = 8;
const int PIN_LED      = 13;

// ---------------------------------------------------------------------------
// The melody. It is the main theme of Super Mario Bros (Koji Kondo, 1985),
// transcribed note by note. With the tempo below, one pass lasts about
// 8.6 seconds; with the repeat pause, about 10.6.
// ---------------------------------------------------------------------------
const int notas[] = {
  // ---- Opening phrase: the "da-da-dum" everyone recognizes ----
  NOTE_E6, NOTE_E6, REPOSO,  NOTE_E6,
  REPOSO,  NOTE_C6, NOTE_E6, REPOSO,
  NOTE_G6, REPOSO,  REPOSO,  REPOSO,
  NOTE_G5, REPOSO,  REPOSO,  REPOSO,

  // ---- Second phrase ----
  NOTE_C6, REPOSO,  REPOSO,  NOTE_G5,
  REPOSO,  REPOSO,  NOTE_E5, REPOSO,
  REPOSO,  NOTE_A5, REPOSO,  NOTE_B5,
  REPOSO,  NOTE_AS5, NOTE_A5, REPOSO,

  // ---- Third phrase: the rising part ----
  NOTE_G5, NOTE_E6, NOTE_G6,
  NOTE_A6, REPOSO,  NOTE_F6, NOTE_G6,
  REPOSO,  NOTE_E6, REPOSO,  NOTE_C6,
  NOTE_D6, NOTE_B5, REPOSO,  REPOSO,

  // ---- Repeat of the second phrase ----
  NOTE_C6, REPOSO,  REPOSO,  NOTE_G5,
  REPOSO,  REPOSO,  NOTE_E5, REPOSO,
  REPOSO,  NOTE_A5, REPOSO,  NOTE_B5,
  REPOSO,  NOTE_AS5, NOTE_A5, REPOSO,

  // ---- Ending ----
  NOTE_G5, NOTE_E6, NOTE_G6,
  NOTE_A6, REPOSO,  NOTE_F6, NOTE_G6,
  REPOSO,  NOTE_E6, REPOSO,  NOTE_C6,
  NOTE_D6, NOTE_B5, REPOSO,  REPOSO
};

// Length of each note, as a divisor: 12 is a fast sixteenth note,
// 9 a slightly longer one. It must have EXACTLY the same number of
// elements as the notes array.
const int duraciones[] = {
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,

  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,

   9,  9,  9,
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,

  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12,

   9,  9,  9,
  12, 12, 12, 12,
  12, 12, 12, 12,
  12, 12, 12, 12
};

// The compiler works out how many notes there are. That way, if a note is
// added or removed later, no number has to be remembered and updated.
const int TOTAL_NOTAS = sizeof(notas) / sizeof(notas[0]);

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(9600);

  // Here the statement researched in point 1 is applied: declare the pin
  // as an output BEFORE trying to turn anything on.
  pinMode(PIN_LED,      OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);

  Serial.println(F("== Super Mario Bros melody =="));
  Serial.println(F("Cristian Carrera"));
  Serial.print(F("Notes in the melody: "));
  Serial.println(TOTAL_NOTAS);
  Serial.println();

  // Safety check: if the two arrays are not the same length, the
  // program would read memory that does not belong to it. Better to stop and warn.
  if (TOTAL_NOTAS != (int)(sizeof(duraciones) / sizeof(duraciones[0]))) {
    Serial.println(F("ERROR: notas[] and duraciones[] are not the same size"));
    while (true) {          // error blink, the program does not continue
      digitalWrite(PIN_LED, HIGH);
      delay(100);
      digitalWrite(PIN_LED, LOW);
      delay(100);
    }
  }
}

// ---------------------------------------------------------------------------
void loop() {
  reproducirMelodia();

  // 2 seconds of silence before repeating, so it is clear where it ends.
  noTone(PIN_ZUMBADOR);
  digitalWrite(PIN_LED, LOW);
  delay(2000);
}

// ---------------------------------------------------------------------------
// Walks the melody with a for loop: the right control structure
// when the number of repetitions is known in advance.
// ---------------------------------------------------------------------------
void reproducirMelodia() {
  Serial.println(F("Playing the Mario Bros theme..."));

  for (int i = 0; i < TOTAL_NOTAS; i++) {

    // 1000 ms divided by the note type gives the length in ms.
    int duracionNota = 1000 / duraciones[i];

    if (notas[i] == REPOSO) {
      // Rest: no sound and no light. A rest is music too.
      noTone(PIN_ZUMBADOR);
      digitalWrite(PIN_LED, LOW);
    } else {
      // Here are the two statements researched, working together:
      // the tone with its duration, and the LED on while it sounds.
      tone(PIN_ZUMBADOR, notas[i], duracionNota);
      digitalWrite(PIN_LED, HIGH);
    }

    // Since tone() does not block, we have to wait here for the note to finish.
    // An extra 30 % of silence is left between notes; without that gap the
    // notes run together and the melody becomes unrecognizable.
    int pausaEntreNotas = duracionNota * 1.30;
    delay(pausaEntreNotas);

    // Both outputs are turned off before moving to the next note.
    noTone(PIN_ZUMBADOR);
    digitalWrite(PIN_LED, LOW);
  }

  Serial.println(F("Melody finished."));
}
