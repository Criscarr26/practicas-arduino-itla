/*
  ============================================================================
  S.O.S. in Morse code, with light and sound
  ============================================================================
  Author : Cristian Carrera
  Board  : Elegoo UNO R3 (Arduino UNO compatible)

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.

  ============================================================================
  PRIOR RESEARCH
  ============================================================================

  1) STATEMENT TO TURN AN LED ON AND OFF
  --------------------------------------
     pinMode(pin, OUTPUT);      // in setup(): the pin becomes an output
     digitalWrite(pin, HIGH);   // ON  (5 V)
     digitalWrite(pin, LOW);    // OFF (0 V)

  Without pinMode() the pin stays an input and the LED barely glows, because
  an input only supplies microamps. And the LED always has a series resistor
  (220 ohms here); without it the LED or the pin burns out.

  2) STATEMENT TO PLAY A TONE WITH A DURATION AND SILENCE IT
  ----------------------------------------------------------
     tone(pin, frecuencia);              // sounds until something stops it
     tone(pin, frecuencia, duracion);    // sounds for "duracion" milliseconds
     noTone(pin);                        // silences it

  tone() generates a square wave: it switches the pin on and off at the
  requested frequency. It needs a PASSIVE BUZZER (an active one has its own
  oscillator and ignores the frequency). Important: tone() with a duration
  does NOT block; it returns control right away and the tone keeps going in
  the background on a timer.

  ============================================================================
  MORSE CODE AND WHY S.O.S. LOOKS LIKE THIS
  ============================================================================
  S.O.S. is not the initials of any phrase. It was chosen in 1906 precisely
  because its Morse pattern is the simplest and most unmistakable:

        S = three dots     . . .
        O = three dashes   _ _ _
        S = three dots     . . .

  The international standard sets the proportions relative to the basic
  unit, which is the length of a dot:

        dot ..................... 1 unit
        dash .................... 3 units
        gap between symbols ..... 1 unit
        gap between letters ..... 3 units
        gap between words ....... 7 units

  In this program the unit is 200 ms, so the full message lasts a little over
  6 seconds and repeats. Changing UNIDAD speeds up or slows down the whole
  message without touching anything else: that is the advantage of writing
  the times as proportions instead of loose numbers.

  ============================================================================
  WIRING
  ============================================================================
     Pin 8  ---- (+) PASSIVE buzzer (-) ---- GND
     Pin 13 ---- (+) LED (-) ---- 220 ohm resistor ---- GND

  Pin 13 on the UNO already has an LED on the board, so the signal shows even
  without the external LED connected.
  ============================================================================
*/

// ---------------------------------------------------------------------------
// Pin map
// ---------------------------------------------------------------------------
const int PIN_ZUMBADOR = 8;
const int PIN_LED      = 13;

// ---------------------------------------------------------------------------
// Signal parameters.
// All timing is derived from UNIDAD, following the Morse standard.
// emitirSimbolo() already leaves 1 unit of silence, which is why it is subtracted here.
// ---------------------------------------------------------------------------
const int UNIDAD = 200;                  // length of a dot, in ms

const int PUNTO           = UNIDAD;      // 1 unit
const int RAYA            = UNIDAD * 3;  // 3 units
const int PAUSA_SIMBOLO   = UNIDAD;      // between the dots and dashes of a letter
const int PAUSA_LETRA     = UNIDAD * 3 - PAUSA_SIMBOLO;  // between letters: 3 in total
const int PAUSA_MENSAJE   = UNIDAD * 7 - PAUSA_SIMBOLO;  // before repeating: 7 in total

const int FRECUENCIA = 1000;             // 1000 Hz, the classic radio beep

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(9600);

  // Statement researched in point 1: declare the pins as outputs.
  pinMode(PIN_LED,      OUTPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);

  Serial.println(F("== S.O.S. in Morse code =="));
  Serial.println(F("Cristian Carrera"));
  Serial.print(F("Basic unit: "));
  Serial.print(UNIDAD);
  Serial.println(F(" ms"));
  Serial.println();
}

// ---------------------------------------------------------------------------
void loop() {
  Serial.println(F("--- Sending S.O.S. ---"));

  emitirLetraS();
  delay(PAUSA_LETRA);

  emitirLetraO();
  delay(PAUSA_LETRA);

  emitirLetraS();

  Serial.println(F("Message complete. Waiting to repeat."));
  Serial.println();
  delay(PAUSA_MENSAJE);
}

// ---------------------------------------------------------------------------
// Letter S: three dots.
// A for loop is used because the number of repetitions is known in advance.
// ---------------------------------------------------------------------------
void emitirLetraS() {
  Serial.println(F("  S  ( . . . )"));
  for (int i = 0; i < 3; i++) {
    emitirSimbolo(PUNTO);
  }
}

// ---------------------------------------------------------------------------
// Letter O: three dashes.
// ---------------------------------------------------------------------------
void emitirLetraO() {
  Serial.println(F("  O  ( _ _ _ )"));
  for (int i = 0; i < 3; i++) {
    emitirSimbolo(RAYA);
  }
}

// ---------------------------------------------------------------------------
// Emits ONE symbol: turns light and sound on together for the requested time,
// turns them off, and leaves the right pause between symbols.
//
// The whole program comes down to this function: the two statements researched,
// in sync. Since it receives the duration as a parameter, the same function
// works for the dot and the dash; the only thing that changes is the number.
// ---------------------------------------------------------------------------
void emitirSimbolo(int duracion) {
  // --- On: light and sound together ---------------------------------------
  digitalWrite(PIN_LED, HIGH);              // statement from point 1
  tone(PIN_ZUMBADOR, FRECUENCIA, duracion); // statement from point 2

  // tone() does not block, so we have to wait here for the symbol to finish.
  delay(duracion);

  // --- Off ----------------------------------------------------------------
  digitalWrite(PIN_LED, LOW);
  noTone(PIN_ZUMBADOR);                     // silence, from point 2

  // --- Gap before the next symbol ----------------------------------------
  delay(PAUSA_SIMBOLO);
}
