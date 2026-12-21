// =============================================================================
// Serial port telemetry  -  C# reader
// =============================================================================
// Author : Cristian Carrera
//
// AI assistance (Claude) was used to debug and document. The wiring, the
// calibration and the tests on the board are my own.
//
// It connects to the Arduino over the serial port, receives the distance sensor
// readings, shows them live, saves them to a CSV and, when it finishes, prints
// a report with statistics.
//
// Part 1 is the board's sketch, in the folder next to this one:
//     firmware_arduino/firmware_arduino.ino
//
// -----------------------------------------------------------------------------
// HOW TO RUN IT
// -----------------------------------------------------------------------------
//   From Visual Studio 2022:  open LectorDistancia.csproj and press F5.
//   From the terminal:        dotnet run
//                             dotnet run COM3      (if there are several ports)
//                             dotnet run 30        (captures 30 s and stops)
//                             dotnet run COM3 30
//
//   Without a number, it runs until Ctrl+C is pressed. With a number, it stops
//   on its own after that many seconds: handy for recording, because it leaves
//   both hands free to move the object in front of the sensor.
//
// IMPORTANT: the Arduino IDE's Serial Monitor must be CLOSED. The port only
// accepts one program at a time.
//
// -----------------------------------------------------------------------------
// WHY A SEPARATE PACKAGE IS NEEDED FOR THE SERIAL PORT
// -----------------------------------------------------------------------------
// In the old .NET Framework, System.IO.Ports was built in. In modern .NET
// -which is cross-platform- it was moved to a separate NuGet package, because
// the serial port is implemented differently on Windows and Linux. That is why
// the project references System.IO.Ports; without it, SerialPort does not exist.
//
// -----------------------------------------------------------------------------
// WHAT THIS PROGRAM ADDS THAT THE ARDUINO CANNOT DO
// -----------------------------------------------------------------------------
// The UNO has 2 KB of RAM: it cannot keep a history or analyze it. What it can
// do is measure the physical world in real time. This computer is exactly the
// opposite: it does not touch the physical world, but it has plenty of memory
// and disk.
//
//     Arduino  ->  senses and warns
//     C#       ->  receives, stores and analyzes
//
// The idea comes from the example of a sewing machine: put a sensor on it and
// measure "how much it stops, how fast it goes". That is what the final report
// computes.
//
// It is also DISTRIBUTED PROGRAMMING: two programs, on two machines, that share
// no memory and coordinate only through messages.
// =============================================================================

using System.Globalization;
using System.IO.Ports;
using System.Text;

namespace LectorDistancia;

/// <summary>A reading already interpreted, exactly as it arrived from the board.</summary>
record Lectura(int Numero, long Milis, double DistanciaCm, string Zona, string Estado);

static class Program
{
    const int Baudios = 9600;          // must match Serial.begin()
    const double SinEco = -1.0;        // what the board sends when it sees nothing
    const int PeriodoEnvioMs = 200;    // how often the sketch sends

    // The board sends its header ONLY ONCE, at startup. If it is never seen,
    // these names are used and it carries on.
    static readonly string[] ColumnasPorDefecto =
        { "LECTURA", "MILIS", "DISTANCIA_CM", "ZONA", "ESTADO" };

    static readonly List<Lectura> Lecturas = new();
    static volatile bool _seguir = true;

    static int Main(string[] args)
    {
        // The board sends decimals with a dot. If the machine is set to Spanish,
        // the default separator is a comma and double.Parse would fail. That is
        // why the invariant culture is forced for every conversion.
        CultureInfo.DefaultThreadCurrentCulture = CultureInfo.InvariantCulture;
        Console.OutputEncoding = Encoding.UTF8;

        Console.WriteLine(new string('=', 66));
        Console.WriteLine("Serial port telemetry - C# reader");
        Console.WriteLine("Cristian Carrera");
        Console.WriteLine(new string('=', 66));
        Console.WriteLine();

        // The arguments can come in any order: whatever starts with COM is the
        // port, and whatever is a number is the seconds to capture.
        string? puerto = args.FirstOrDefault(a => a.StartsWith("COM",
                                    StringComparison.OrdinalIgnoreCase));
        int segundosLimite = 0;
        foreach (var a in args)
            if (int.TryParse(a, out int n) && n > 0) segundosLimite = n;

        puerto ??= DetectarPuerto();
        if (puerto is null) return 1;

        using var arduino = new SerialPort(puerto, Baudios)
        {
            ReadTimeout = 2000,
            // pyserial raises DTR on its own; SerialPort does not. Without this the
            // board does not reset and the numbering starts where the last session left it.
            DtrEnable = true,
            NewLine = "\n"
        };

        try
        {
            arduino.Open();
        }
        catch (Exception e)
        {
            Console.WriteLine($"\nCould not open {puerto}: {e.Message}");
            Console.WriteLine("Most common causes:");
            Console.WriteLine("  - The Arduino IDE's Serial Monitor is open. Close it.");
            Console.WriteLine("  - That is not the right port.");
            return 1;
        }

        // Opening the port makes the DTR signal RESET the board: it starts from
        // zero right when this program connects.
        //
        // The order of these two lines matters and is easy to get wrong: discard
        // whatever is there NOW -leftovers from startup- and wait AFTERWARDS.
        // The other way round would erase the header, which has already arrived
        // by then, and since the board does not send it again the program would
        // be stuck waiting for a line that will never come back.
        arduino.DiscardInBuffer();
        Console.WriteLine("Waiting for the board to start (DTR auto-reset)...");
        Thread.Sleep(2500);

        // Ctrl+C must not kill the process outright: the data has to be saved first.
        Console.CancelKeyPress += (_, e) => { e.Cancel = true; _seguir = false; };

        Console.WriteLine("\nReading. Move your hand in front of the sensor.");
        if (segundosLimite > 0)
            Console.WriteLine($"It will stop on its own in {segundosLimite} s.\n");
        else
            Console.WriteLine("Ctrl+C to finish and see the report.\n");

        var reloj = System.Diagnostics.Stopwatch.StartNew();
        Console.WriteLine($"{"#",5}  {"time",8}  {"distance",10}  {"zone",-9}  state");
        Console.WriteLine(new string('-', 60));

        string[]? columnas = null;
        int descartadas = 0;

        while (_seguir)
        {
            if (segundosLimite > 0 && reloj.Elapsed.TotalSeconds >= segundosLimite)
                break;

            string cruda;
            try
            {
                cruda = arduino.ReadLine().Trim();
            }
            catch (TimeoutException)
            {
                continue;               // nothing arrived in 2 s; look again
            }
            catch (Exception)
            {
                break;                  // port closed or disconnected
            }

            if (cruda.Length == 0) continue;

            if (columnas is null)
            {
                if (cruda.StartsWith("LECTURA"))
                {
                    columnas = cruda.Split(',').Select(x => x.Trim()).ToArray();
                    Console.WriteLine($"(header received: {string.Join(", ", columnas)})\n");
                    continue;
                }

                // It is not the header. If it still looks like a complete data line,
                // carry on with the known names instead of waiting forever.
                if (Parsear(cruda, ColumnasPorDefecto) is not null)
                {
                    columnas = ColumnasPorDefecto;
                    Console.WriteLine("(header not seen; using the known names)\n");
                }
                else
                {
                    continue;
                }
            }

            var lectura = Parsear(cruda, columnas);
            if (lectura is null) { descartadas++; continue; }

            Lecturas.Add(lectura);

            string textoDistancia = lectura.DistanciaCm == SinEco
                ? "no echo"
                : $"{lectura.DistanciaCm:F1} cm";

            Console.WriteLine($"{lectura.Numero,5}  {lectura.Milis / 1000.0,7:F1}s  " +
                              $"{textoDistancia,10}  {lectura.Zona,-9}  {lectura.Estado}");
        }

        arduino.Close();
        Console.WriteLine("\n\nStopped.");

        if (descartadas > 0)
            Console.WriteLine($"({descartadas} incomplete lines discarded, normal at startup)");

        if (Lecturas.Count == 0)
        {
            Console.WriteLine("No valid data arrived. Check that you uploaded the");
            Console.WriteLine("firmware_arduino sketch to the board.");
            return 1;
        }

        GuardarCsv();
        Informe();
        return 0;
    }

    // =========================================================================
    // 1. Find the board
    // =========================================================================
    static string? DetectarPuerto()
    {
        string[] puertos = SerialPort.GetPortNames();

        if (puertos.Length == 0)
        {
            Console.WriteLine("No serial port was detected.");
            Console.WriteLine("Check that the board is connected over USB.");
            Console.WriteLine("Clone boards are often missing the CH340 driver.");
            return null;
        }

        Console.WriteLine("Available ports:");
        foreach (var p in puertos) Console.WriteLine($"   {p}");

        if (puertos.Length == 1)
        {
            Console.WriteLine($"\nThere is only one port; using {puertos[0]}");
            return puertos[0];
        }

        Console.WriteLine("\nThere are several ports. Say which one, for example:");
        Console.WriteLine("   dotnet run COM3");
        return null;
    }

    // =========================================================================
    // 2. Interpret a line
    // =========================================================================
    /// <summary>
    /// Turns a CSV line into a Lectura. Returns null if it is unusable.
    /// The number of fields is checked BEFORE converting anything: that way a
    /// line cut in half is dropped instead of crashing the program.
    /// </summary>
    static Lectura? Parsear(string linea, string[] columnas)
    {
        string[] partes = linea.Split(',');
        if (partes.Length != columnas.Length) return null;

        for (int i = 0; i < partes.Length; i++) partes[i] = partes[i].Trim();

        // Each field is found BY NAME, not by position: if the board ever
        // changes the column order, this keeps working.
        int Indice(string nombre) => Array.IndexOf(columnas, nombre);

        int iNum = Indice("LECTURA"), iMs = Indice("MILIS"),
            iDist = Indice("DISTANCIA_CM"), iZona = Indice("ZONA"),
            iEst = Indice("ESTADO");

        if (iNum < 0 || iMs < 0 || iDist < 0 || iZona < 0 || iEst < 0) return null;

        if (!int.TryParse(partes[iNum], out int numero)) return null;
        if (!long.TryParse(partes[iMs], out long milis)) return null;
        if (!double.TryParse(partes[iDist], NumberStyles.Float,
                             CultureInfo.InvariantCulture, out double dist)) return null;

        return new Lectura(numero, milis, dist, partes[iZona], partes[iEst]);
    }

    // =========================================================================
    // 3. Save
    // =========================================================================
    /// <summary>
    /// Visual Studio does not run from the project folder but from the build
    /// folder, so the CSV would end up buried in there. It walks up the tree
    /// until it finds the folder that holds the .csproj.
    /// </summary>
    static string CarpetaDelProyecto()
    {
        var dir = new DirectoryInfo(AppContext.BaseDirectory);
        while (dir is not null)
        {
            if (dir.GetFiles("*.csproj").Length > 0) return dir.FullName;
            dir = dir.Parent;
        }
        return Directory.GetCurrentDirectory();
    }

    static void GuardarCsv()
    {
        string nombre = $"datos_distancia_{DateTime.Now:yyyyMMdd_HHmmss}.csv";
        nombre = Path.Combine(CarpetaDelProyecto(), nombre);
        using var w = new StreamWriter(nombre, false, Encoding.UTF8);
        w.WriteLine("LECTURA,MILIS,DISTANCIA_CM,ZONA,ESTADO");
        foreach (var l in Lecturas)
            w.WriteLine($"{l.Numero},{l.Milis}," +
                        $"{l.DistanciaCm.ToString("F1", CultureInfo.InvariantCulture)}," +
                        $"{l.Zona},{l.Estado}");

        Console.WriteLine($"\n{Lecturas.Count} readings saved to  {Path.GetFileName(nombre)}");
        Console.WriteLine($"   ({Path.GetDirectoryName(nombre)})");
    }

    // =========================================================================
    // 4. The report: what can be learned from the data
    // =========================================================================
    static void Informe()
    {
        int total = Lecturas.Count;
        double segundos = total * PeriodoEnvioMs / 1000.0;

        // The real distances, without the -1 values meaning "I saw nothing".
        var validas = Lecturas.Where(l => l.DistanciaCm != SinEco)
                              .Select(l => l.DistanciaCm).ToList();

        Console.WriteLine("\n" + new string('=', 66));
        Console.WriteLine("SESSION REPORT");
        Console.WriteLine(new string('=', 66));
        Console.WriteLine($"  Readings received ........ {total}");
        Console.WriteLine($"  Duration ................. {segundos:F1} s");

        if (validas.Count > 0)
        {
            Console.WriteLine($"  Minimum distance ......... {validas.Min():F1} cm");
            Console.WriteLine($"  Maximum distance ......... {validas.Max():F1} cm");
            Console.WriteLine($"  Average distance ......... {validas.Average():F1} cm");
        }
        int sinEco = total - validas.Count;
        Console.WriteLine($"  Readings with no echo .... {sinEco}  ({sinEco * 100.0 / total:F0} %)");

        // --- Time in each zone ----------------------------------------------
        Console.WriteLine("\n  Time in each zone:");
        foreach (var g in Lecturas.GroupBy(l => l.Zona).OrderByDescending(g => g.Count()))
        {
            double seg = g.Count() * PeriodoEnvioMs / 1000.0;
            double pct = g.Count() * 100.0 / total;
            string barra = new string('#', (int)Math.Round(g.Count() * 34.0 / total));
            Console.WriteLine($"     {g.Key,-9} {seg,6:F1} s  {pct,5:F1} %  {barra}");
        }

        // --- The machine: running or stopped --------------------------------
        // This is the sewing machine example: measure how much it works and
        // how much it stops.
        int enMarcha = Lecturas.Count(l => l.Estado == "EN_MARCHA");
        int detenida = total - enMarcha;

        Console.WriteLine("\n  Machine state:");
        Console.WriteLine($"     RUNNING   {enMarcha * PeriodoEnvioMs / 1000.0,6:F1} s  " +
                          $"({enMarcha * 100.0 / total:F0} %)");
        Console.WriteLine($"     STOPPED   {detenida * PeriodoEnvioMs / 1000.0,6:F1} s  " +
                          $"({detenida * 100.0 / total:F0} %)");

        // --- How many times it had to stop ----------------------------------
        // TRANSITIONS are counted, not readings: going from EN_MARCHA to
        // DETENIDA is ONE stop, even if it lasts twenty readings in a row.
        int paradas = 0, racha = 0, rachaLarga = 0;
        string? anterior = null;
        foreach (var l in Lecturas)
        {
            if (l.Estado == "DETENIDA")
            {
                if (anterior != "DETENIDA") { paradas++; racha = 0; }
                racha++;
                rachaLarga = Math.Max(rachaLarga, racha);
            }
            anterior = l.Estado;
        }

        Console.WriteLine($"\n     Times it stopped ...... {paradas}");
        if (paradas > 0)
            Console.WriteLine($"     Longest stop .......... {rachaLarga * PeriodoEnvioMs / 1000.0:F1} s");
        Console.WriteLine(new string('=', 66));
    }
}
