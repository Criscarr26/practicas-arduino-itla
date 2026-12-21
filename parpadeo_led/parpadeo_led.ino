/*
  ============================================================================
  LED blink
  ============================================================================
  Author : Cristian Carrera

  AI assistance (Claude) was used to debug and document. The wiring, the
  calibration and the tests on the board are my own.
  Environment : Wokwi simulator (Arduino UNO board)

  ============================================================================
  THE STATEMENT RESEARCHED
  ============================================================================
  Turning an LED on and off needs TWO statements that work together:

     pinMode(pin, OUTPUT);      // declared ONCE, inside setup()
                                // tells the board that this pin will
                                // SUPPLY current instead of reading it

     digitalWrite(pin, HIGH);   // ON:  sets the pin to 5 V
     digitalWrite(pin, LOW);    // OFF: sets the pin to 0 V

  THE DETAIL MOST OFTEN FORGOTTEN:
  digitalWrite() alone is not enough. If pinMode() is left out, the pin stays
  configured as an INPUT and the LED barely glows, because an input can only
  supply a few microamps. The code is not wrong: the pin is just not set up
  to supply current.

  THE RESISTOR IS NOT OPTIONAL:
  A red LED drops about 2 V and handles about 20 mA. Without a resistor,
  nothing limits the difference between the pin's 5 V and the LED's 2 V, and
  so much current flows that the LED, the pin, or both burn out.

     R = (5 V - 2 V) / 0.020 A = 150 ohms

  220 ohms is used because it is the closest standard value above that, which
  leaves the current at about 13 mA: safer, and the brightness barely changes.

  ============================================================================
  WHY delay() IS NEEDED
  ============================================================================
  The ATmega328P runs 16 million instructions per second. Without a pause,
  the LED would turn on and off so fast that the human eye would see it as a
  steady light at half brightness, not as a blink.

  The eye stops telling blinks apart above about 25 Hz. That is why the
  pause has to be at least a few tens of milliseconds.

  IMPORTANT NOTE FOR THE NEXT PROJECTS:
  delay() BLOCKS. While it lasts, the program does absolutely nothing else:
  it reads no sensors and handles no buttons. That is acceptable here because
  the program has a single task. As soon as there are two things to handle at
  once, it has to be replaced with millis(), as the sensor projects do.

  ============================================================================
  WIRING
  ============================================================================
     Pin 13 ---- (+) LED (-) ---- 220 ohm resistor ---- GND

  Pin 13 on the UNO already has an LED soldered on the board itself, so the
  blink shows even with nothing connected. The external LED is there to
  show the wiring is understood.
  ============================================================================
*/

// const int is used instead of #define so the variable has a type and the
// compiler can warn if it is misused.
const int PIN_LED = 13;

// Times in milliseconds. Since they are named, changing the blink speed
// means touching a single number.
const int TIEMPO_ENCENDIDO = 1000;
const int TIEMPO_APAGADO   = 1000;

// ---------------------------------------------------------------------------
// setup() runs ONCE, when the board powers up or reset is pressed.
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(9600);

  // The statement researched: declare the pin as an OUTPUT.
  pinMode(PIN_LED, OUTPUT);

  Serial.println(F("== LED blink =="));
  Serial.println(F("Cristian Carrera"));
  Serial.println();
}

// ---------------------------------------------------------------------------
// loop() repeats forever while the board has power.
// It is, at heart, a while(true) that Arduino writes for us.
// ---------------------------------------------------------------------------
void loop() {
  digitalWrite(PIN_LED, HIGH);       // ON: the pin goes to 5 V
  Serial.println(F("LED on"));
  delay(TIEMPO_ENCENDIDO);           // wait with the LED on

  digitalWrite(PIN_LED, LOW);        // OFF: the pin goes back to 0 V
  Serial.println(F("LED off"));
  delay(TIEMPO_APAGADO);             // wait with the LED off
}
