// CrearIso: arma una ISO (ISO 9660 + Joliet) que Windows monta con doble clic, a partir de
// una lista de carpetas y archivos. No necesita instalar nada (csc de .NET Framework 4). C# 5.
//
// Uso:  CrearIso.exe /lista:<archivo> /salida:<iso> [/etiqueta:<nombre>]
//   Cada linea de la lista:   <ruta en la ISO>|<carpeta o archivo de origen>
//   Ejemplo:                  Launcher|F:\Gears of War\Instalador\Launcher
//                             Instalar.exe|F:\gow2port\instalador\salida\Instalar.exe
//
// Los nombres largos, con espacios y tildes van en Joliet (lo que muestra Windows); en
// ISO 9660 puro van nombres cortos generados (D0001, F0001.DAT).
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

static class CrearIso
{
    const int S = 2048;

    class Nodo
    {
        public string Nombre;          // nombre Joliet
        public string Corto;           // nombre ISO 9660
        public bool Carpeta;
        public string Origen;          // archivo de origen
        public long Tamano;
        public Nodo Padre;
        public SortedDictionary<string, Nodo> Hijos = new SortedDictionary<string, Nodo>(StringComparer.OrdinalIgnoreCase);
        public List<Nodo> Orden;       // hijos ordenados (Joliet: UCS-2)
        public List<Nodo> OrdenIso;    // hijos ordenados por nombre ISO 9660 (carpetas D, luego archivos F)
        public long Lba;               // archivo: datos
        public long LbaIso, LbaJol;    // carpeta: registros de cada arbol
        public int TamIso, TamJol;     // carpeta: bytes (multiplo de S)
        public int Numero;             // numero en la tabla de rutas
    }

    static DateTime fecha = DateTime.UtcNow;

    static int Main(string[] args)
    {
        string lista = Opcion(args, "lista"), salida = Opcion(args, "salida");
        string etiqueta = Opcion(args, "etiqueta") ?? "Instalador";
        if (lista == null || salida == null)
        {
            Console.WriteLine("Uso: CrearIso.exe /lista:<archivo> /salida:<iso> [/etiqueta:<nombre>]");
            return 2;
        }
        try
        {
            Nodo raiz = new Nodo { Nombre = "", Carpeta = true };
            foreach (string l0 in File.ReadAllLines(lista, Encoding.UTF8))
            {
                string l = l0.Trim();
                if (l == "" || l.StartsWith("#"))
                    continue;
                int i = l.IndexOf('|');
                if (i < 0)
                    throw new Exception("Linea sin '|': " + l);
                string enIso = l.Substring(0, i).Trim().Trim('\\', '/'), origen = l.Substring(i + 1).Trim();
                if (Directory.Exists(origen))
                    AgregarCarpeta(Asegurar(raiz, enIso, true), origen);
                else if (File.Exists(origen))
                {
                    string dir = Path.GetDirectoryName(enIso.Replace('/', '\\')) ?? "";
                    Nodo padre = Asegurar(raiz, dir, true);
                    AgregarArchivo(padre, Path.GetFileName(enIso), origen);
                }
                else
                    throw new Exception("No existe: " + origen);
            }
            Escribir(raiz, salida, etiqueta);
            return 0;
        }
        catch (Exception ex)
        {
            Console.WriteLine("ERROR: " + ex.Message);
            return 1;
        }
    }

    static string Opcion(string[] args, string clave)
    {
        foreach (string a0 in args)
        {
            string a = a0.Trim('"');
            if (a.StartsWith("/" + clave + ":", StringComparison.OrdinalIgnoreCase))
                return a.Substring(clave.Length + 2).Trim('"');
        }
        return null;
    }

    static Nodo Asegurar(Nodo raiz, string ruta, bool carpeta)
    {
        Nodo n = raiz;
        foreach (string parte in ruta.Split(new[] { '\\', '/' }, StringSplitOptions.RemoveEmptyEntries))
        {
            Nodo h;
            if (!n.Hijos.TryGetValue(parte, out h))
            {
                h = new Nodo { Nombre = parte, Carpeta = true, Padre = n };
                n.Hijos[parte] = h;
            }
            if (!h.Carpeta)
                throw new Exception("Choca un archivo con una carpeta: " + ruta);
            n = h;
        }
        return n;
    }

    static void AgregarCarpeta(Nodo destino, string origen)
    {
        foreach (string d in Directory.GetDirectories(origen))
            AgregarCarpeta(Asegurar(destino, Path.GetFileName(d), true), d);
        foreach (string f in Directory.GetFiles(origen))
            AgregarArchivo(destino, Path.GetFileName(f), f);
    }

    static void AgregarArchivo(Nodo padre, string nombre, string origen)
    {
        long t = new FileInfo(origen).Length;
        if (t > 0xFFFFFFFFL)
            throw new Exception("Archivo de mas de 4 GB (no entra en ISO 9660): " + origen);
        padre.Hijos[nombre] = new Nodo { Nombre = nombre, Carpeta = false, Origen = origen, Tamano = t, Padre = padre };
    }

    // ------------------------------------------------------------------ disposicion

    static int TamRegistro(int largoNombre)
    {
        int n = 33 + largoNombre;
        return n + (n % 2);
    }

    static byte[] NombreJoliet(Nodo n)
    {
        string s = n.Carpeta ? n.Nombre : n.Nombre + ";1";
        return Encoding.BigEndianUnicode.GetBytes(s);
    }

    static byte[] NombreIso(Nodo n)
    {
        return Encoding.ASCII.GetBytes(n.Carpeta ? n.Corto : n.Corto + ";1");
    }

    // Bytes de una carpeta: "." y ".." mas un registro por hijo, sin cruzar sectores.
    static int TamCarpeta(Nodo d, bool joliet)
    {
        int pos = 34 + 34;
        foreach (Nodo h in joliet ? d.Orden : d.OrdenIso)
        {
            int r = TamRegistro(joliet ? NombreJoliet(h).Length : NombreIso(h).Length);
            if (pos / S != (pos + r - 1) / S)
                pos = (pos / S + 1) * S;
            pos += r;
        }
        return (pos + S - 1) / S * S;
    }

    static void Preparar(Nodo d, List<Nodo> carpetas)
    {
        d.Orden = new List<Nodo>(d.Hijos.Values);
        // Joliet: orden por UCS-2 (ordinal), con el ";1" de los archivos
        d.Orden.Sort(delegate(Nodo a, Nodo b) { return string.CompareOrdinal(a.Carpeta ? a.Nombre : a.Nombre + ";1",
            b.Carpeta ? b.Nombre : b.Nombre + ";1"); });
        // ISO 9660: nombres cortos D0001 (carpetas), F0001.DAT (archivos); ordenan igual que d.Orden
        // dentro de cada tipo, y las carpetas (D) van antes que los archivos (F).
        int nd = 0, nf = 0;
        foreach (Nodo h in d.Orden)
        {
            if (h.Carpeta)
                h.Corto = "D" + (++nd).ToString("D4");
            else
                h.Corto = "F" + (++nf).ToString("D6") + ".DAT";
            if (nd > 9999 || nf > 999999)
                throw new Exception("Demasiados elementos en una carpeta: " + d.Nombre);
            if (h.Nombre.Length > 103)
                throw new Exception("Nombre demasiado largo para Joliet: " + h.Nombre);
        }
        d.OrdenIso = new List<Nodo>(d.Orden);
        d.OrdenIso.Sort(delegate(Nodo a, Nodo b) { return string.CompareOrdinal(a.Corto, b.Corto); });
        foreach (Nodo h in d.Orden)
            if (h.Carpeta)
                Preparar(h, carpetas);
    }

    // Orden de la tabla de rutas: por nivel, luego por numero del padre, luego por nombre.
    static List<Nodo> OrdenTabla(Nodo raiz, bool joliet)
    {
        List<Nodo> r = new List<Nodo> { raiz };
        for (int i = 0; i < r.Count; i++)
        {
            List<Nodo> hijos = new List<Nodo>();
            foreach (Nodo h in r[i].Orden)
                if (h.Carpeta)
                    hijos.Add(h);
            if (!joliet)
                hijos.Sort(delegate(Nodo a, Nodo b) { return string.CompareOrdinal(a.Corto, b.Corto); });
            r.AddRange(hijos);
        }
        return r;
    }

    static int TamTabla(List<Nodo> orden, bool joliet)
    {
        int t = 0;
        foreach (Nodo d in orden)
        {
            int l = d.Padre == null ? 1 : (joliet ? NombreJoliet(d).Length : NombreIso(d).Length);
            t += 8 + l + (l % 2);
        }
        return t;
    }

    static byte[] Tabla(List<Nodo> orden, bool joliet, bool msb)
    {
        Dictionary<Nodo, int> numero = new Dictionary<Nodo, int>();
        for (int i = 0; i < orden.Count; i++)
            numero[orden[i]] = i + 1;
        MemoryStream ms = new MemoryStream();
        foreach (Nodo d in orden)
        {
            byte[] nombre = d.Padre == null ? new byte[] { 0 } : (joliet ? NombreJoliet(d) : NombreIso(d));
            ms.WriteByte((byte)nombre.Length);
            ms.WriteByte(0);
            uint lba = (uint)(joliet ? d.LbaJol : d.LbaIso);
            ushort padre = (ushort)(d.Padre == null ? 1 : numero[d.Padre]);
            if (msb)
            {
                ms.Write(BE32(lba), 0, 4);
                ms.WriteByte((byte)(padre >> 8));
                ms.WriteByte((byte)padre);
            }
            else
            {
                ms.Write(BitConverter.GetBytes(lba), 0, 4);
                ms.Write(BitConverter.GetBytes(padre), 0, 2);
            }
            ms.Write(nombre, 0, nombre.Length);
            if (nombre.Length % 2 == 1)
                ms.WriteByte(0);
        }
        return ms.ToArray();
    }

    static byte[] BE32(uint v) { return new byte[] { (byte)(v >> 24), (byte)(v >> 16), (byte)(v >> 8), (byte)v }; }

    static void Ambos32(byte[] b, int o, uint v)
    {
        b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); b[o + 2] = (byte)(v >> 16); b[o + 3] = (byte)(v >> 24);
        b[o + 4] = (byte)(v >> 24); b[o + 5] = (byte)(v >> 16); b[o + 6] = (byte)(v >> 8); b[o + 7] = (byte)v;
    }

    static void Ambos16(byte[] b, int o, ushort v)
    {
        b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); b[o + 2] = (byte)(v >> 8); b[o + 3] = (byte)v;
    }

    static byte[] Registro(uint lba, uint tam, bool carpeta, byte[] nombre)
    {
        byte[] r = new byte[TamRegistro(nombre.Length)];
        r[0] = (byte)r.Length;
        Ambos32(r, 2, lba);
        Ambos32(r, 10, tam);
        r[18] = (byte)(fecha.Year - 1900); r[19] = (byte)fecha.Month; r[20] = (byte)fecha.Day;
        r[21] = (byte)fecha.Hour; r[22] = (byte)fecha.Minute; r[23] = (byte)fecha.Second; r[24] = 0;
        r[25] = (byte)(carpeta ? 2 : 0);
        Ambos16(r, 28, 1);
        r[32] = (byte)nombre.Length;
        Array.Copy(nombre, 0, r, 33, nombre.Length);
        return r;
    }

    static byte[] Carpeta(Nodo d, bool joliet)
    {
        int tam = joliet ? d.TamJol : d.TamIso;
        byte[] b = new byte[tam];
        uint propio = (uint)(joliet ? d.LbaJol : d.LbaIso);
        Nodo p = d.Padre ?? d;
        uint lbaPadre = (uint)(joliet ? p.LbaJol : p.LbaIso);
        uint tamPadre = (uint)(joliet ? p.TamJol : p.TamIso);
        int pos = 0;
        byte[] r = Registro(propio, (uint)tam, true, new byte[] { 0 });
        Array.Copy(r, 0, b, pos, r.Length); pos += r.Length;
        r = Registro(lbaPadre, tamPadre, true, new byte[] { 1 });
        Array.Copy(r, 0, b, pos, r.Length); pos += r.Length;
        foreach (Nodo h in joliet ? d.Orden : d.OrdenIso)
        {
            byte[] nombre = joliet ? NombreJoliet(h) : NombreIso(h);
            if (h.Carpeta)
                r = Registro((uint)(joliet ? h.LbaJol : h.LbaIso), (uint)(joliet ? h.TamJol : h.TamIso), true, nombre);
            else
                r = Registro(h.Tamano == 0 ? 0 : (uint)h.Lba, (uint)h.Tamano, false, nombre);
            if (pos / S != (pos + r.Length - 1) / S)
                pos = (pos / S + 1) * S;
            Array.Copy(r, 0, b, pos, r.Length);
            pos += r.Length;
        }
        return b;
    }

    static void Texto(byte[] b, int o, int largo, string s, bool joliet)
    {
        if (joliet)
        {
            for (int i = 0; i + 1 < largo; i += 2) { b[o + i] = 0; b[o + i + 1] = 0x20; }
            byte[] t = Encoding.BigEndianUnicode.GetBytes(s);
            Array.Copy(t, 0, b, o, Math.Min(t.Length, largo & ~1));
        }
        else
        {
            for (int i = 0; i < largo; i++) b[o + i] = 0x20;
            byte[] t = Encoding.ASCII.GetBytes(s);
            Array.Copy(t, 0, b, o, Math.Min(t.Length, largo));
        }
    }

    static void FechaVolumen(byte[] b, int o, bool vacia)
    {
        string s = vacia ? "0000000000000000" : fecha.ToString("yyyyMMddHHmmss") + "00";
        Encoding.ASCII.GetBytes(s, 0, 16, b, o);
        b[o + 16] = 0;
    }

    static byte[] Descriptor(bool joliet, string etiqueta, uint sectores, int tamTabla, uint lbaL, uint lbaM, Nodo raiz)
    {
        byte[] b = new byte[S];
        b[0] = (byte)(joliet ? 2 : 1);
        Encoding.ASCII.GetBytes("CD001", 0, 5, b, 1);
        b[6] = 1;
        Texto(b, 8, 32, "WIN32", joliet);
        if (joliet)
            Texto(b, 40, 32, etiqueta.Length > 16 ? etiqueta.Substring(0, 16) : etiqueta, true);
        else
        {
            StringBuilder sb = new StringBuilder();
            foreach (char c in etiqueta.ToUpperInvariant())
                sb.Append((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ? c : '_');
            Texto(b, 40, 32, sb.Length > 32 ? sb.ToString(0, 32) : sb.ToString(), false);
        }
        Ambos32(b, 80, sectores);
        if (joliet)
        {
            b[88] = 0x25; b[89] = 0x2F; b[90] = 0x45;  // UCS-2 nivel 3
        }
        Ambos16(b, 120, 1);
        Ambos16(b, 124, 1);
        Ambos16(b, 128, S);
        Ambos32(b, 132, (uint)tamTabla);
        Array.Copy(BitConverter.GetBytes(lbaL), 0, b, 140, 4);
        Array.Copy(BE32(lbaM), 0, b, 148, 4);
        byte[] r = Registro((uint)(joliet ? raiz.LbaJol : raiz.LbaIso), (uint)(joliet ? raiz.TamJol : raiz.TamIso), true,
            new byte[] { 0 });
        Array.Copy(r, 0, b, 156, 34);
        Texto(b, 190, 128, "", joliet);
        Texto(b, 318, 128, "", joliet);
        Texto(b, 446, 128, "", joliet);
        Texto(b, 574, 128, "CREARISO", joliet);
        Texto(b, 702, 37, "", joliet);
        Texto(b, 739, 37, "", joliet);
        Texto(b, 776, 37, "", joliet);
        FechaVolumen(b, 813, false);
        FechaVolumen(b, 830, false);
        FechaVolumen(b, 847, true);
        FechaVolumen(b, 864, false);
        b[881] = 1;
        return b;
    }

    // ------------------------------------------------------------------ escritura

    static void Escribir(Nodo raiz, string salida, string etiqueta)
    {
        List<Nodo> carpetas = new List<Nodo>();
        Preparar(raiz, carpetas);
        List<Nodo> ordenIso = OrdenTabla(raiz, false), ordenJol = OrdenTabla(raiz, true);
        int tablaIso = TamTabla(ordenIso, false), tablaJol = TamTabla(ordenJol, true);
        int secTablaIso = (tablaIso + S - 1) / S, secTablaJol = (tablaJol + S - 1) / S;

        long lba = 19;  // 0-15 sistema, 16 primario, 17 Joliet, 18 terminador
        uint lIso = (uint)lba; lba += secTablaIso;
        uint mIso = (uint)lba; lba += secTablaIso;
        uint lJol = (uint)lba; lba += secTablaJol;
        uint mJol = (uint)lba; lba += secTablaJol;
        foreach (Nodo d in ordenIso)
        {
            d.TamIso = TamCarpeta(d, false);
            d.LbaIso = lba;
            lba += d.TamIso / S;
        }
        foreach (Nodo d in ordenJol)
        {
            d.TamJol = TamCarpeta(d, true);
            d.LbaJol = lba;
            lba += d.TamJol / S;
        }
        List<Nodo> archivos = new List<Nodo>();
        foreach (Nodo d in ordenJol)
            foreach (Nodo h in d.Orden)
                if (!h.Carpeta)
                    archivos.Add(h);
        long totalDatos = 0;
        foreach (Nodo f in archivos)
        {
            f.Lba = lba;
            lba += (f.Tamano + S - 1) / S;
            totalDatos += f.Tamano;
        }
        if (lba > 0xFFFFFFFFL)
            throw new Exception("La ISO es demasiado grande.");
        uint sectores = (uint)lba;
        Console.WriteLine("Carpetas: " + ordenJol.Count + "  archivos: " + archivos.Count + "  tamano: " +
            (lba * (long)S / (1024.0 * 1024 * 1024)).ToString("0.00") + " GB");

        string temporal = salida + ".parcial";
        using (FileStream o = new FileStream(temporal, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 20))
        {
            o.Write(new byte[16 * S], 0, 16 * S);
            o.Write(Descriptor(false, etiqueta, sectores, tablaIso, lIso, mIso, raiz), 0, S);
            o.Write(Descriptor(true, etiqueta, sectores, tablaJol, lJol, mJol, raiz), 0, S);
            byte[] term = new byte[S];
            term[0] = 255; Encoding.ASCII.GetBytes("CD001", 0, 5, term, 1); term[6] = 1;
            o.Write(term, 0, S);
            EscribirSectores(o, Tabla(ordenIso, false, false));
            EscribirSectores(o, Tabla(ordenIso, false, true));
            EscribirSectores(o, Tabla(ordenJol, true, false));
            EscribirSectores(o, Tabla(ordenJol, true, true));
            foreach (Nodo d in ordenIso)
                Comprobar(o, d.LbaIso).Write(Carpeta(d, false), 0, d.TamIso);
            foreach (Nodo d in ordenJol)
                Comprobar(o, d.LbaJol).Write(Carpeta(d, true), 0, d.TamJol);
            byte[] buf = new byte[4 << 20];
            long hecho = 0;
            DateTime ultimo = DateTime.MinValue, inicio = DateTime.Now;
            foreach (Nodo f in archivos)
            {
                Comprobar(o, f.Lba);
                long copiado = 0;
                using (FileStream i = new FileStream(f.Origen, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20))
                {
                    int n;
                    while ((n = i.Read(buf, 0, buf.Length)) > 0)
                    {
                        if (copiado + n > f.Tamano)
                            throw new Exception("El archivo cambio mientras se armaba la ISO: " + f.Origen);
                        o.Write(buf, 0, n);
                        copiado += n;
                        hecho += n;
                        if ((DateTime.Now - ultimo).TotalSeconds >= 1)
                        {
                            ultimo = DateTime.Now;
                            double mbs = hecho / Math.Max(1, (DateTime.Now - inicio).TotalSeconds) / (1 << 20);
                            Console.Write("\r  {0,5:0.0}%  {1:0.0} de {2:0.0} GB  ({3:0} MB/s)   ", hecho * 100.0 / Math.Max(1, totalDatos),
                                hecho / (1024.0 * 1024 * 1024), totalDatos / (1024.0 * 1024 * 1024), mbs);
                        }
                    }
                }
                if (copiado != f.Tamano)
                    throw new Exception("El archivo cambio mientras se armaba la ISO: " + f.Origen);
                int resto = (int)(f.Tamano % S);
                if (resto != 0)
                    o.Write(new byte[S - resto], 0, S - resto);
            }
            if (o.Position != lba * S)
                throw new Exception("Tamano final inesperado.");
            Console.WriteLine("\r  100.0%                                                    ");
        }
        if (File.Exists(salida))
            File.Delete(salida);
        File.Move(temporal, salida);
        Console.WriteLine("ISO lista: " + salida);
    }

    static FileStream Comprobar(FileStream o, long lba)
    {
        if (o.Position != lba * S)
            throw new Exception("Error interno de disposicion (sector " + lba + ", posicion " + o.Position + ").");
        return o;
    }

    static void EscribirSectores(FileStream o, byte[] datos)
    {
        o.Write(datos, 0, datos.Length);
        int resto = datos.Length % S;
        if (resto != 0)
            o.Write(new byte[S - resto], 0, S - resto);
    }
}
