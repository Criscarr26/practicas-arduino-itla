"""
================================================================================
Serial port telemetry  -  Python reader
================================================================================
Author : Cristian Carrera

AI assistance (Claude) was used to debug and document. The wiring, the
calibration and the tests on the board are my own.

It connects to the Arduino over the serial port, receives the distance sensor
readings, shows them live, saves them to a CSV and, when it finishes, prints a
report with statistics and a chart.

Part 1 is the board's sketch, in the folder next to this one:
    firmware_arduino/firmware_arduino.ino

--------------------------------------------------------------------------------
HOW TO USE IT
--------------------------------------------------------------------------------
    pip install pyserial matplotlib

    python lector_distancia.py            <- finds the board on its own
    python lector_distancia.py COM3       <- or you tell it the port

    Ctrl+C to finish: that is when it saves, computes and prints the report.

IMPORTANT: the Arduino IDE's Serial Monitor must be CLOSED. The port only
accepts one program at a time; if the IDE has it open, this program cannot
get in.

--------------------------------------------------------------------------------
WHAT PYTHON ADDS THAT THE ARDUINO CANNOT DO
--------------------------------------------------------------------------------
This is the reason the project exists. The UNO has 2 KB of RAM: it cannot keep
a history or draw anything. What it can do is measure the physical world in
real time, and do it well.

On the other side, this computer has no way to touch the physical world, but
it has plenty of memory and disk.

    Arduino  ->  senses and warns
    Python   ->  receives, stores, analyzes and plots

The idea comes from the example of a sewing machine: put a sensor on it and
measure "how much it stops, how fast it goes". That is exactly what the final
report computes: how long the machine was running, how long it was stopped,
and how many times it had to stop.

--------------------------------------------------------------------------------
THE THREE PROBLEMS TO SOLVE
--------------------------------------------------------------------------------
1. THE AUTO-RESET. Opening the port makes the DTR signal reset the board: it
   starts from zero right when Python connects. That is why it waits a few
   seconds before trusting what arrives.

2. BROKEN LINES. The port delivers bytes, not lines. A reading can arrive cut
   in half, especially the first one. That is why every line is validated
   before it is accepted, and bad ones are dropped without breaking anything.

3. DATA THAT IS NOT DATA. When there is no echo, the board sends -1. That is
   not a distance: it means "I saw nothing". It is still saved, but left out
   of the averages, because otherwise it skews the statistics.
================================================================================
"""

import csv
import math
import sys
import time
from datetime import datetime

try:
    import serial
    import serial.tools.list_ports
except ImportError:
    print("pyserial is missing. Install it with:")
    print("    pip install pyserial")
    sys.exit(1)


BAUDIOS = 9600                  # must match Serial.begin()
SIN_ECO = -1.0                  # what the board sends when it sees nothing

# The sketch sends one line every 200 ms. It is stored here so the real time
# each reading represents can be computed.
PERIODO_ENVIO_MS = 200

# The board sends its header ONLY ONCE, at startup. If for some reason it is
# never seen -because the program came in when it was already sending, or
# because it got lost at startup- these names are used and it carries on.
COLUMNAS_POR_DEFECTO = ["LECTURA", "MILIS", "DISTANCIA_CM", "ZONA", "ESTADO"]
ZONAS_VALIDAS = {"LEJOS", "MEDIA", "CERCA", "SIN_ECO"}
ESTADOS_VALIDOS = {"EN_MARCHA", "DETENIDA"}


# =============================================================================
# 1. Find the board
# =============================================================================
def detectar_puerto():
    """Looks for a port that looks like an Arduino.

    It relies on the name of the USB-serial converter chip. The original UNO
    uses an ATmega16U2, and clones -and many Elegoo boards- use a CH340.
    """
    puertos = list(serial.tools.list_ports.comports())

    if not puertos:
        print("No serial port was detected.")
        print("Check that the board is connected over USB.")
        print("Clone boards are often missing the CH340 driver.")
        return None

    print("Available ports:")
    for p in puertos:
        print(f"   {p.device:10}  {p.description}")

    pistas = ("arduino", "ch340", "ch341", "usb-serial", "usb serial", "wch")
    for p in puertos:
        if any(x in p.description.lower() for x in pistas):
            print(f"\nBoard detected on {p.device}")
            return p.device

    # With a single port, it is most likely that one.
    if len(puertos) == 1:
        print(f"\nThere is only one port; using {puertos[0].device}")
        return puertos[0].device

    print("\nThe board was not recognized. Give the port by hand:")
    print("   python lector_distancia.py COM3")
    return None


# =============================================================================
# 2. Interpret a line
# =============================================================================
def parsear(linea, columnas):
    """Turns a CSV line into a dictionary. Returns None if it is unusable.

    The number of fields is checked BEFORE converting anything: that way a
    line cut in half is dropped instead of crashing the program.
    """
    partes = [p.strip() for p in linea.split(",")]
    if len(partes) != len(columnas):
        return None

    fila = dict(zip(columnas, partes))
    try:
        fila["LECTURA"] = int(fila["LECTURA"])
        fila["MILIS"] = int(fila["MILIS"])
        fila["DISTANCIA_CM"] = float(fila["DISTANCIA_CM"])
    except (ValueError, KeyError):
        return None

    distancia = fila["DISTANCIA_CM"]
    zona = fila["ZONA"]
    estado = fila["ESTADO"]
    if fila["LECTURA"] < 0 or fila["MILIS"] < 0:
        return None
    if not math.isfinite(distancia):
        return None
    if distancia != SIN_ECO and not 2.0 <= distancia <= 400.0:
        return None
    if zona not in ZONAS_VALIDAS or estado not in ESTADOS_VALIDOS:
        return None
    if (distancia == SIN_ECO) != (zona == "SIN_ECO"):
        return None
    if (estado == "EN_MARCHA") != (zona in {"LEJOS", "MEDIA"}):
        return None

    return fila


# =============================================================================
# 3. The report: what can be learned from the data
# =============================================================================
def informe(filas):
    """Session statistics.

    Each reading represents PERIODO_ENVIO_MS of real time, so counting
    readings per state is the same as measuring time in each state.
    """
    if not filas:
        print("No valid reading was received.")
        return

    total = len(filas)
    segundos = total * PERIODO_ENVIO_MS / 1000

    # The real distances, without the -1 values meaning "I saw nothing".
    validas = [f["DISTANCIA_CM"] for f in filas if f["DISTANCIA_CM"] != SIN_ECO]

    print("\n" + "=" * 66)
    print("SESSION REPORT")
    print("=" * 66)
    print(f"  Readings received ........ {total}")
    print(f"  Duration ................. {segundos:.1f} s")

    if validas:
        print(f"  Minimum distance ......... {min(validas):.1f} cm")
        print(f"  Maximum distance ......... {max(validas):.1f} cm")
        print(f"  Average distance ......... {sum(validas)/len(validas):.1f} cm")
    sin_eco = total - len(validas)
    print(f"  Readings with no echo .... {sin_eco}  ({sin_eco/total*100:.0f} %)")

    # --- Time in each zone --------------------------------------------------
    print("\n  Time in each zone:")
    zonas = {}
    for f in filas:
        zonas[f["ZONA"]] = zonas.get(f["ZONA"], 0) + 1
    for zona, n in sorted(zonas.items(), key=lambda x: -x[1]):
        seg = n * PERIODO_ENVIO_MS / 1000
        barra = "#" * int(round(n / total * 34))
        print(f"     {zona:<9} {seg:6.1f} s  {n/total*100:5.1f} %  {barra}")

    # --- The machine: running or stopped ------------------------------------
    # This is the sewing machine example:
    # measure how much it works and how much it stops.
    en_marcha = sum(1 for f in filas if f["ESTADO"] == "EN_MARCHA")
    detenida = total - en_marcha

    print("\n  Machine state:")
    print(f"     RUNNING   {en_marcha * PERIODO_ENVIO_MS/1000:6.1f} s  "
          f"({en_marcha/total*100:.0f} %)")
    print(f"     STOPPED   {detenida * PERIODO_ENVIO_MS/1000:6.1f} s  "
          f"({detenida/total*100:.0f} %)")

    # --- How many times it had to stop --------------------------------------
    # TRANSITIONS are counted, not readings: going from EN_MARCHA to
    # DETENIDA is one stop, even if it lasts twenty readings in a row.
    paradas = 0
    racha = 0
    racha_larga = 0
    anterior = None
    for f in filas:
        actual = f["ESTADO"]
        if actual == "DETENIDA":
            if anterior != "DETENIDA":
                paradas += 1
                racha = 0
            racha += 1
            racha_larga = max(racha_larga, racha)
        anterior = actual

    print(f"\n     Times it stopped ...... {paradas}")
    if paradas:
        print(f"     Longest stop .......... "
              f"{racha_larga * PERIODO_ENVIO_MS/1000:.1f} s")
    print("=" * 66)


# =============================================================================
# 4. The chart
# =============================================================================
def graficar(filas):
    """Plots distance over time, marking when the machine stopped."""
    try:
        import matplotlib.pyplot as plt
    except ImportError:
        print("\n(No chart: matplotlib is missing. Install it with "
              "'pip install matplotlib')")
        return

    # The -1 values become None so the line breaks there instead of dropping
    # to -1 and distorting the whole scale.
    t = [f["MILIS"] / 1000 for f in filas]
    d = [f["DISTANCIA_CM"] if f["DISTANCIA_CM"] != SIN_ECO else None
         for f in filas]

    fig, ax = plt.subplots(figsize=(11, 5))
    ax.plot(t, d, linewidth=1.6, color="#0C6E70", label="Distance")

    # The background is shaded where the machine was stopped.
    inicio = None
    for i, f in enumerate(filas):
        parado = f["ESTADO"] == "DETENIDA"
        if parado and inicio is None:
            inicio = t[i]
        elif not parado and inicio is not None:
            ax.axvspan(inicio, t[i], color="#C4392C", alpha=0.13)
            inicio = None
    if inicio is not None:
        ax.axvspan(inicio, t[-1], color="#C4392C", alpha=0.13)

    ax.set_xlabel("Time (s)")
    ax.set_ylabel("Distance (cm)")
    ax.set_title("Distance read from Python\n"
                 "The red bands are the stretches with the machine stopped",
                 fontsize=11)
    ax.grid(alpha=0.25)
    ax.legend(loc="upper right")
    fig.tight_layout()

    nombre = f"grafica_distancia_{datetime.now():%Y%m%d_%H%M%S}.png"
    fig.savefig(nombre, dpi=130)
    print(f"\nChart saved to  {nombre}")
    plt.show()


# =============================================================================
# 5. Main program
# =============================================================================
def main():
    print("=" * 66)
    print("Serial port telemetry - Python reader")
    print("Cristian Carrera")
    print("=" * 66 + "\n")

    puerto = sys.argv[1] if len(sys.argv) > 1 else detectar_puerto()
    if not puerto:
        sys.exit(1)

    try:
        arduino = serial.Serial(puerto, BAUDIOS, timeout=2)
    except serial.SerialException as e:
        print(f"\nCould not open {puerto}: {e}")
        print("Most common causes:")
        print("  - The Arduino IDE's Serial Monitor is open. Close it.")
        print("  - That is not the port; run without arguments to see the list.")
        sys.exit(1)

    # Opening the port makes DTR reset the board. Whatever is in the buffer is
    # cleared NOW -loose leftovers from startup- and only then does it wait.
    #
    # The order matters and is easy to get wrong: clearing AFTER the wait
    # erases the header, which has already arrived by then. And since the
    # board only sends it once, the program would be stuck waiting for a line
    # that will never come back, discarding all the data.
    arduino.reset_input_buffer()
    print("Waiting for the board to start (DTR auto-reset)...")
    time.sleep(2.5)

    columnas = None
    filas = []
    descartadas = 0

    print("\nReading. Move your hand in front of the sensor.")
    print("Ctrl+C to finish and see the report.\n")
    print(f"{'#':>5}  {'time':>8}  {'distance':>10}  {'zone':<9}  state")
    print("-" * 60)

    try:
        while True:
            cruda = arduino.readline().decode("utf-8", errors="ignore").strip()
            if not cruda:
                continue

            # The first useful line is the header: it gives the column names.
            if columnas is None:
                if cruda.startswith("LECTURA"):
                    columnas = [c.strip() for c in cruda.split(",")]
                    print(f"(header received: {', '.join(columnas)})\n")
                    continue

                # It is not the header. If it still looks like a complete data
                # line, carry on with the known names instead of waiting
                # forever: the board sends the header ONLY ONCE and, if it was
                # missed, it will not repeat it.
                if parsear(cruda, COLUMNAS_POR_DEFECTO) is not None:
                    columnas = COLUMNAS_POR_DEFECTO
                    print("(header not seen; using the known names)\n")
                else:
                    continue

            fila = parsear(cruda, columnas)
            if fila is None:
                descartadas += 1
                continue

            filas.append(fila)

            d = fila["DISTANCIA_CM"]
            texto_d = "no echo" if d == SIN_ECO else f"{d:.1f} cm"
            print(f"{fila['LECTURA']:>5}  {fila['MILIS']/1000:>7.1f}s  "
                  f"{texto_d:>10}  {fila['ZONA']:<9}  {fila['ESTADO']}")

    except KeyboardInterrupt:
        print("\n\nStopped.")
    finally:
        arduino.close()

    if descartadas:
        print(f"({descartadas} incomplete lines discarded, normal at "
              f"startup)")

    if not filas:
        print("No valid data arrived. Check that you uploaded the "
              "firmware_arduino sketch to the board.")
        return

    # --- Save ---------------------------------------------------------------
    nombre = f"datos_distancia_{datetime.now():%Y%m%d_%H%M%S}.csv"
    with open(nombre, "w", newline="", encoding="utf-8") as f:
        escritor = csv.DictWriter(f, fieldnames=columnas)
        escritor.writeheader()
        escritor.writerows(filas)
    print(f"\n{len(filas)} readings saved to  {nombre}")

    informe(filas)
    graficar(filas)


if __name__ == "__main__":
    main()
