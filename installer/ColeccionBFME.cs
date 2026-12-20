// Coleccion BFME: instalador y launcher de La Batalla por la Tierra Media 1, 2 y El Resurgir del Rey Brujo.
// Cada juego se instala por separado, con su parche ya incluido (BFME1 2.22, BFME2 1.06, RotWK 2.02) y con las
// mejoras propias (bfme_paquetes). Escribe el registro que buscan los juegos, el modo de compatibilidad, las reglas
// del firewall, los accesos directos y Options.ini con la resolucion de la pantalla.
//
// El mismo .exe funciona desde la ISO (instala) y desde <base>\Coleccion (launcher: jugar, cambiar mejoras,
// desinstalar). Compilar con csc de .NET Framework 4 (C# 5): ver armar_iso_bfme.ps1.
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Text;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;

class Juego
{
    public string Id, Nombre, Exe, Parche, ClaveEA, Leaf, Requiere, Resumen, Instalador; // Instalador: trae el suyo (AotR)
    public string[] Firewall;
    public string Ver { get { return Idi.T(Nombre); } }  // Nombre queda fijo: es el de los accesos directos
}

// Idioma de la ventana (no el de los juegos): espanol o ingles. Se guarda por usuario.
static class Idi
{
    public static bool En;
    const string Clave = @"Software\ColeccionBFME";
    public static void Leer()
    {
        string v = Environment.GetEnvironmentVariable("BFME_IDIOMA");
        try { if (v == null) using (RegistryKey k = Registry.CurrentUser.OpenSubKey(Clave)) v = k == null ? null : k.GetValue("Idioma") as string; } catch { }
        En = v == "en";
    }
    public static void Guardar(bool en) { En = en; try { using (RegistryKey k = Registry.CurrentUser.CreateSubKey(Clave)) k.SetValue("Idioma", en ? "en" : "es"); } catch { } }
    public static string T(string s) { string r; return En && s != null && D.TryGetValue(s, out r) ? r : s; }
    static readonly Dictionary<string, string> D = new Dictionary<string, string> {
        { "La Batalla por la Tierra Media", "The Battle for Middle-earth" },
        { "La Batalla por la Tierra Media II", "The Battle for Middle-earth II" },
        { "El Resurgir del Rey Brujo", "The Rise of the Witch-king" },
        { "Colección La Batalla por la Tierra Media", "The Battle for Middle-earth Collection" },
        { "La Batalla por\nla Tierra Media", "The Battle for\nMiddle-earth" },
        { "Idioma: Español", "Language: English" },
        { "Idioma: ", "Language: " },
        { "Idioma:", "Language:" },
        { "Idioma", "Language" },
        { "Español", "Spanish" },
        { "Inglés", "English" },
        { "Carpeta de instalación", "Install folder" },
        { "Accesos en el escritorio", "Desktop shortcuts" },
        { "Pantalla", "Display" },
        { "Cada juego va en su subcarpeta.", "Each game goes in its own subfolder." },
        { "Automática usa la resolución del monitor. Vale para los cuatro juegos.", "Automatic uses the monitor resolution. Applies to all four games." },
        { "Automática (", "Automatic (" },
        { "Carpeta donde van los juegos (cada uno en su subcarpeta)", "Folder for the games (each one in its own subfolder)" },
        { "Para uso personal: este disco trae los archivos de los juegos.", "For personal use: this disc includes the game files." },
        { "Cuadros por segundo:", "Frames per second:" },
        { "Cámara:", "Camera:" },
        { "Velocidad:", "Speed:" },
        { "Mejorada (WASD, Q/E y zoom)", "Improved (WASD, Q/E, zoom)" },
        { "Solo zoom más lejos", "Farther zoom only" },
        { "De fábrica", "Original" },
        { "Invertir giro de Q y E", "Invert Q/E rotation" },
        { "Instalar", "Install" },
        { "Reinstalar", "Reinstall" },
        { "Aplicar mejoras", "Apply changes" },
        { "Jugar", "Play" },
        { "Launcher del mod", "Mod launcher" },
        { "Actualizar a ", "Update to " },
        { "Abrir carpeta", "Open folder" },
        { "Ajustes avanzados", "Advanced settings" },
        { "Desinstalar", "Uninstall" },
        { "Instalado", "Installed" },
        { "No instalado", "Not installed" },
        { "Instalado en ", "Installed in " },
        { " (de otro programa: solo mejoras)", " (by another program: improvements only)" },
        { "No instalado: va a ", "Not installed: goes to " },
        { "No instalado (este disco no trae el juego)", "Not installed (not included on this disc)" },
        { "Versión ", "Version " },
        { "  (hay una nueva: ", "  (new version available: " },
        { "  (al día)", "  (up to date)" },
        { "  (solo se puede quitar)", "  (can only be removed)" },
        { "Sobre el juego", "About this game" },
        { "Idioma del juego", "Game language" },
        { "Textos:", "Text:" },
        { "Voces:", "Voices:" },
        { "Las voces están solo en español, porque es lo que trae este disco.", "Voices are only available in Spanish, which is what this disc includes." },
        { "Las voces del mod solo existen en inglés.", "The mod only has English voices." },
        { "Cada juego guarda lo suyo. Se pueden combinar, por ejemplo voces en inglés con textos en español.", "Each game keeps its own choice. You can mix them, for example English voices with Spanish text." },
        { ", voces en inglés", ", English voices" },
        { ", voces en español", ", Spanish voices" },
        { "Faltan los archivos de voces.", "The voice files are missing." },
        { "Ya viene con: ", "Already included: " },
        { ", compatibilidad con Windows y permiso en el firewall para jugar en red.", ", Windows compatibility and firewall access for network play." },
        { "Jugar abre el juego directo. Si hay una versión nueva del mod aparece el botón Actualizar, y las mejoras se ponen de nuevo solas.", "Play starts the game directly. When the mod has a new version an Update button appears, and the improvements are put back automatically." },
        { "En este disco solo está en español.", "Only Spanish is available on this disc." },
        { "Cambia los textos. Las voces quedan en español, porque es lo que trae este disco.", "Changes the text. Voices stay in Spanish, which is what this disc includes." },
        { "Cambia los textos. Las voces del mod solo existen en inglés.", "Changes the text. The mod only has English voices." },
        { "Cambia textos y voces. La Batalla por la Tierra Media II y El Resurgir del Rey Brujo comparten archivos, así que el cambio vale para los dos.", "Changes text and voices. The Battle for Middle-earth II and The Rise of the Witch-king share files, so the change applies to both." },
        { "Cerrá el juego antes de cambiarle el idioma.", "Close the game before changing its language." },
        { "El cambio de idioma", "The language change" },
        { "Faltan los textos en español en la carpeta del launcher.", "The Spanish texts are missing from the launcher folder." },
        { "Idioma cambiado: vale desde la próxima vez que abras el juego.", "Language changed: it applies the next time you start the game." },
        { "Faltan los archivos en inglés de ", "Missing English files for " },
        { "Parche 2.22 (v7.0.22) de la comunidad", "Community patch 2.22 (v7.0.22)" },
        { "Versión 1.06 original", "Original version 1.06" },
        { "Parche 2.02 con el HD Edition", "Patch 2.02 with the HD Edition" },
        { "Versión 10 independiente", "Standalone version 10" },
        { "Viene con el parche 2.22 de la comunidad: balance, correcciones, mapas nuevos y sus propios 60 fps.", "Includes the community patch 2.22: balance, fixes, new maps and its own 60 fps." },
        { "Versión 1.06 sin cambios de balance (la que soporta SAGE-Unlocked para 60 fps). Queda separada del Rey Brujo: instalar uno no cambia la versión del otro.", "Version 1.06 with no balance changes (the one SAGE-Unlocked supports for 60 fps). Kept apart from the Witch-king: installing one does not change the other's version." },
        { "Expansión con el parche 2.02 de la comunidad y el pack HD Edition. Necesita La Batalla por la Tierra Media II instalado, porque usa sus archivos.", "Expansion with the community patch 2.02 and the HD Edition pack. Needs The Battle for Middle-earth II installed, because it uses its files." },
        { "Trae sus propias copias de los juegos que necesita, con sus opciones y partidas aparte: no usa ni cambia los otros tres.", "Comes with its own copies of the games it needs, with separate options and saves: it does not use or change the other three." },
        { "Pantalla ancha (menús sin estirar)", "Widescreen (no stretched menus)" },
        { "Pantalla ancha y cámara", "Widescreen and camera" },
        { "Pantallas de carga 21:9", "21:9 loading screens" },
        { "Texturas HD", "HD textures" },
        { "Texturas HD (complemento del HD Edition)", "HD textures (HD Edition add-on)" },
        { "Menús, partida y mouse con su forma real en monitores 16:9, 21:9 o 32:9, sin estirar. La cámara se aleja más y se mueve con WASD.", "Menus, game and mouse in their real shape on 16:9, 21:9 or 32:9 monitors, with no stretching. The camera zooms out farther and moves with WASD." },
        { "Texturas del juego original que el mod sigue usando (terreno, árboles, edificios, objetos), agrandadas con IA. Las propias del mod no se tocan.", "Original game textures the mod still uses (terrain, trees, buildings, objects), upscaled with AI. The mod's own textures are untouched." },
        { "Personajes, edificios, suelo, efectos, mapas, retratos y menús con más detalle, agrandados con IA y con su color original.", "Characters, buildings, terrain, effects, maps, portraits and menus with more detail, upscaled with AI and keeping their original colour." },
        { "1852 texturas con más detalle, agrandadas con IA y con su color original. No toca la interfaz.", "1852 textures with more detail, upscaled with AI and keeping their original colour. The interface is untouched." },
        { "421 texturas que el pack HD Edition no cubre, agrandadas con IA y con su color original. No toca la interfaz.", "421 textures the HD Edition pack does not cover, upscaled with AI and keeping their original colour. The interface is untouched." },
        { "Pantallas de carga y de título en español, sin estirar, para monitores 21:9.", "Loading and title screens in Spanish, not stretched, for 21:9 monitors." },
        { "El juego se dibuja a 60 cuadros por segundo o más en vez de 30, sin acelerar la partida. (SAGE-Unlocked, de TheeHorse, licencia GPL-3.)", "The game runs at 60 frames per second or more instead of 30, without speeding up the match. (SAGE-Unlocked, by TheeHorse, GPL-3 licence.)" },
        { "W A S D mueven la cámara  ·  Q y E la giran  ·  Ctrl+A atacar al avanzar  ·  Ctrl+S detener  ·  Ctrl+Q elegir todas las unidades  ·  ", "W A S D move the camera  ·  Q and E rotate it  ·  Ctrl+A attack-move  ·  Ctrl+S stop  ·  Ctrl+Q select all units  ·  " },
        { "Ctrl+E elegir las del mismo tipo", "Ctrl+E select the same type" },
        { "W A S D mueven la cámara  ·  Q y E la giran  ·  Para usar el atajo de una de esas letras (un botón o una orden), apretá Ctrl y la letra", "W A S D move the camera  ·  Q and E rotate it  ·  To use a game shortcut on one of those letters, press Ctrl and the letter" },
        { "Este disco no trae ", "This disc does not include " },
        { ". Si lo tenés instalado con otro programa, abrí esta ventana de nuevo después de instalarlo para agregarle las mejoras.", ". If you install it with another program, open this window again afterwards to add the improvements." },
        { "Cámara guardada: vale desde la próxima vez que abras el juego.", "Camera saved: it applies the next time you start the game." },
        { "No se pudo guardar la cámara: ", "Could not save the camera: " },
        { " no terminó:\n\n", " did not finish:\n\n" },
        { "Elegí una carpeta de instalación válida.", "Choose a valid install folder." },
        { " necesita ", " needs " },
        { " instalado (usa sus archivos). Instalá ese primero.", " installed (it uses its files). Install that one first." },
        { " ya está instalado en ", " is already installed in " },
        { " por otro programa.\n\nSi seguís, se instala de nuevo en ", " by another program.\n\nIf you continue, it will be installed again in " },
        { " y el juego pasa a usar esa carpeta (la otra no se toca; conviene desinstalarla con su programa).\n\n¿Seguir?", " and the game will use that folder (the other one is left alone; uninstall it with its own program).\n\nContinue?" },
        { "La carpeta ", "The folder " },
        { " ya tiene archivos. Se van a reemplazar los del juego.\n\n¿Seguir?", " already has files. The game files will be replaced.\n\nContinue?" },
        { "La instalación", "The installation" },
        { "Copiando ", "Copying " },
        { "Registro, accesos y configuración...", "Registry, shortcuts and settings..." },
        { " instalado en ", " installed in " },
        { "Seguí los pasos del instalador de ", "Follow the steps of the installer for " },
        { "El instalador se cerró sin terminar (código ", "The installer closed before finishing (code " },
        { "El instalador terminó pero no encuentro ", "The installer finished but I can't find " },
        { "Guardando mejoras para el launcher", "Saving improvements for the launcher" },
        { "Mejora ", "Improvement " },
        { "Textos de ", "Text for " },
        { "Mejoras de ", "Improvements for " },
        { " aplicadas: ", " applied: " },
        { "ninguna", "none" },
        { "Pantalla en ", "Display set to " },
        { ": vale desde la próxima vez que abras un juego.", ": it applies the next time you start a game." },
        { "No se pudo cambiar la pantalla: ", "Could not change the display: " },
        { "No se pudo abrir el juego: ", "Could not start the game: " },
        { "Las mejoras de Age of the Ring se pusieron de nuevo.", "The Age of the Ring improvements were put back." },
        { "No se pudieron reponer las mejoras: ", "Could not put the improvements back: " },
        { "El launcher del mod", "The mod launcher" },
        { "Launcher de Age of the Ring abierto. Cuando termines, cerralo: las mejoras se ponen de nuevo solas.", "Age of the Ring launcher open. Close it when you finish: the improvements are put back automatically." },
        { "Listo.", "Done." },
        { "No encuentro el desinstalador de ", "I can't find the uninstaller for " },
        { ". Se puede quitar desde Aplicaciones instaladas de Windows.", ". You can remove it from Windows Installed apps." },
        { "La desinstalación", "The uninstall" },
        { "Seguí los pasos del desinstalador de ", "Follow the steps of the uninstaller for " },
        { " sigue instalado.", " is still installed." },
        { " desinstalado.", " uninstalled." },
        { "Se borra ", "This deletes " },
        { " con todo lo que tiene, sus claves de registro y sus accesos.\n\nLas partidas guardadas, mapas y opciones (", " with everything in it, its registry keys and its shortcuts.\n\nSaved games, maps and options (" },
        { ") quedan.", ") are kept." },
        { "Esta instalación no la hizo la colección: solo se le sacan las mejoras. El juego queda instalado.", "This game was not installed by the collection: only the improvements are removed. The game stays installed." },
        { "\n\nOJO: ", "\n\nWARNING: " },
        { " usa los archivos de este juego y va a dejar de andar.", " uses this game's files and will stop working." },
        { "\n\n¿Desinstalar ", "\n\nUninstall " },
        { "Mejoras quitadas de ", "Improvements removed from " },
        { "Borrando ", "Deleting " },
        { " No quedan juegos de la colección: la carpeta del launcher se puede borrar a mano.", " No games from the collection are left: the launcher folder can be deleted by hand." },
        { "Aplicar los cambios", "Apply changes" }
    };
}

static class Datos
{
    public const string ClaveNuestra = @"SOFTWARE\BFME Coleccion";
    public const string ClaveEA = @"SOFTWARE\Electronic Arts\";
    public const string Desinstalar = @"SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\ColeccionBFME";
    public const string Manifiesto = "_coleccion_mejoras.txt";
    public const string NombreColeccion = "Colección La Batalla por la Tierra Media";

    public static Juego[] Juegos = new Juego[] {
        new Juego { Id = "BFME1", Nombre = "La Batalla por la Tierra Media", Exe = "lotrbfme.exe",
            Parche = "Parche 2.22 (v7.0.22) de la comunidad",
            ClaveEA = @"EA Games\The Battle for Middle-earth", Leaf = "My Battle for Middle-earth Files",
            Firewall = new[] { "lotrbfme.exe" },
            Resumen = "Viene con el parche 2.22 de la comunidad: balance, correcciones, mapas nuevos y sus propios 60 fps." },
        new Juego { Id = "BFME2", Nombre = "La Batalla por la Tierra Media II", Exe = "lotrbfme2.exe",
            Parche = "Versión 1.06 original",
            ClaveEA = @"Electronic Arts\The Battle for Middle-earth II", Leaf = "My Battle for Middle-earth II Files",
            Firewall = new[] { "lotrbfme2.exe", "game.dat" },
            Resumen = "Versión 1.06 sin cambios de balance (la que soporta SAGE-Unlocked para 60 fps). Queda separada del Rey Brujo: instalar uno no cambia la versión del otro." },
        new Juego { Id = "RotWK", Nombre = "El Resurgir del Rey Brujo", Exe = "lotrbfme2ep1.exe",
            Parche = "Parche 2.02 con el HD Edition", Requiere = "BFME2",
            ClaveEA = @"Electronic Arts\The Lord of the Rings, The Rise of the Witch-king", Leaf = "My Rise of the Witch-king Files",
            Firewall = new[] { "lotrbfme2ep1.exe", "game.dat" },
            Resumen = "Expansión con el parche 2.02 de la comunidad y el pack HD Edition. Necesita La Batalla por la Tierra Media II instalado, porque usa sus archivos." },
        // Version Standalone: trae sus propias copias del 2 y del Rey Brujo, su registro (SOFTWARE\AotR) y su carpeta en AppData.
        // Se instala con su instalador original (en Juegos\AotR) y se abre con su launcher.
        new Juego { Id = "AotR", Nombre = "Age of the Ring", Exe = "AotR_Launcher.exe", Instalador = "AotR_Standalone_10.0.0_Installer.exe",
            Parche = "Versión 10 independiente", Leaf = "Age of the Ring", Firewall = new string[0],
            Resumen = "Trae sus propias copias de los juegos que necesita, con sus opciones y partidas aparte: no usa ni cambia los otros tres." },
    };

    public static Juego Buscar(string id)
    {
        foreach (Juego j in Juegos) if (j.Id == id) return j;
        return null;
    }

    // Carpeta con game.dat (donde van d3d9.dll, bfme_fix.ini y SAGEUnlocked.ini): Age of the Ring lo tiene en rotwk.
    public static string Motor(Juego j, string carpeta) { return j.Id == "AotR" ? Path.Combine(carpeta, "rotwk") : carpeta; }
    // Tope de la rueda del mouse segun lo que traen los mapas de cada juego.
    public static int Altura(Juego j) { return j.Id == "BFME1" ? 850 : j.Id == "BFME2" ? 560 : 750; }

    // Las carpetas van sin tildes; en la ventana, con.
    public static string Mostrar(string mejora) { return Idi.T(mejora.Replace("menus", "menús").Replace("espanol", "español").Replace("21x9", "21:9").Replace("camara", "cámara")); }

    // Comentario de cada mejora (segun el nombre de su carpeta en bfme_paquetes).
    public static string Describir(Juego j, string mejora)
    {
        string m = mejora.ToLowerInvariant();
        if (m.StartsWith("pantalla ancha"))
            return "Menús, partida y mouse con su forma real en monitores 16:9, 21:9 o 32:9, sin estirar. La cámara se aleja más y se mueve con WASD.";
        if (m.StartsWith("texturas hd"))
            return j.Id == "AotR" ? "Texturas del juego original que el mod sigue usando (terreno, árboles, edificios, objetos), agrandadas con IA. Las propias del mod no se tocan." :
                   j.Id == "BFME1" ? "Personajes, edificios, suelo, efectos, mapas, retratos y menús con más detalle, agrandados con IA y con su color original." :
                   j.Id == "BFME2" ? "1852 texturas con más detalle, agrandadas con IA y con su color original. No toca la interfaz." :
                   "421 texturas que el pack HD Edition no cubre, agrandadas con IA y con su color original. No toca la interfaz.";
        if (m.StartsWith("textos en espa") && j.Id == "AotR")
            return "Menús, unidades, poderes, misiones y subtítulos en español. Lo que ya existía sale de los otros juegos; lo propio del mod es traducción automática. Las voces siguen en inglés.";
        if (m.StartsWith("textos en espa"))
            return "El parche 2.22 viene en inglés: esto devuelve la traducción original. Lo nuevo que agregó el parche queda en inglés.";
        if (m.StartsWith("pantallas de carga"))
            return "Pantallas de carga y de título en español, sin estirar, para monitores 21:9.";
        if (m.StartsWith("60 fps"))
            return "El juego se dibuja a 60 cuadros por segundo o más en vez de 30, sin acelerar la partida. (SAGE-Unlocked, de TheeHorse, licencia GPL-3.)";
        return "Mejora adicional (archivos de la carpeta \"" + mejora + "\").";
    }
}

static class Sistema
{
    public static RegistryKey Reg32(bool escribir, string ruta)
    {
        RegistryKey baseK = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry32);
        return escribir ? baseK.CreateSubKey(ruta) : baseK.OpenSubKey(ruta);
    }

    public static string Leer32(string ruta, string valor)
    {
        using (RegistryKey k = Reg32(false, ruta))
        {
            if (k == null) return null;
            object o = k.GetValue(valor);
            return o == null ? null : o.ToString();
        }
    }

    public static string Base()
    {
        string b = Leer32(Datos.ClaveNuestra, "Base");
        return string.IsNullOrEmpty(b) ? @"C:\BFME" : b;
    }

    // Carpeta donde esta instalado el juego (la que el juego va a usar: la del registro de EA), o null.
    public static string Carpeta(Juego j)
    {
        string c = j.Instalador != null ? Leer32(@"SOFTWARE\AotR", "StandalonePath") : Leer32(Datos.ClaveEA + j.ClaveEA, "InstallPath");
        if (string.IsNullOrEmpty(c)) return null;
        c = c.TrimEnd('\\');
        return File.Exists(Path.Combine(c, j.Exe)) ? c : null;
    }

    // true si la instalacion la hizo la coleccion (desinstalar borra la carpeta); false si solo le pusimos mejoras.
    public static bool EsPropia(Juego j)
    {
        if (j.Instalador != null) return Carpeta(j) != null;
        string c = Leer32(Datos.ClaveNuestra + "\\" + j.Id, "Carpeta");
        string actual = Carpeta(j);
        return c != null && actual != null && string.Equals(c.TrimEnd('\\'), actual, StringComparison.OrdinalIgnoreCase);
    }

    public static Dictionary<string, List<string>> LeerManifiesto(string carpeta)
    {
        var d = new Dictionary<string, List<string>>(StringComparer.OrdinalIgnoreCase);
        string f = Path.Combine(carpeta, Datos.Manifiesto);
        if (!File.Exists(f)) return d;
        foreach (string l in File.ReadAllLines(f, Encoding.UTF8))
        {
            int i = l.IndexOf('|');
            if (i <= 0) continue;
            string m = l.Substring(0, i);
            if (!d.ContainsKey(m)) d[m] = new List<string>();
            if (i + 1 < l.Length) d[m].Add(l.Substring(i + 1));
        }
        return d;
    }

    public static void EscribirManifiesto(string carpeta, Dictionary<string, List<string>> d)
    {
        var sb = new StringBuilder();
        foreach (var kv in d)
        {
            sb.AppendLine(kv.Key + "|");
            foreach (string a in kv.Value) sb.AppendLine(kv.Key + "|" + a);
        }
        File.WriteAllText(Path.Combine(carpeta, Datos.Manifiesto), sb.ToString(), Encoding.UTF8);
    }

    public static void Acceso(string lnk, string destino, string dir, string desc, string icono, string orden = "")
    {
        Directory.CreateDirectory(Path.GetDirectoryName(lnk));
        Type t = Type.GetTypeFromProgID("WScript.Shell");
        object sh = Activator.CreateInstance(t);
        object sc = t.InvokeMember("CreateShortcut", BindingFlags.InvokeMethod, null, sh, new object[] { lnk });
        Type st = sc.GetType();
        st.InvokeMember("TargetPath", BindingFlags.SetProperty, null, sc, new object[] { destino });
        st.InvokeMember("Arguments", BindingFlags.SetProperty, null, sc, new object[] { orden });
        st.InvokeMember("WorkingDirectory", BindingFlags.SetProperty, null, sc, new object[] { dir });
        st.InvokeMember("Description", BindingFlags.SetProperty, null, sc, new object[] { desc });
        st.InvokeMember("IconLocation", BindingFlags.SetProperty, null, sc, new object[] { icono + ",0" });
        st.InvokeMember("Save", BindingFlags.InvokeMethod, null, sc, null);
    }

    public static string Escritorio() { return Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory); }
    public static string MenuInicio()
    {
        return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonPrograms), "Colección BFME");
    }

    public static void Netsh(string args)
    {
        try
        {
            var psi = new ProcessStartInfo("netsh.exe", args) { CreateNoWindow = true, UseShellExecute = false };
            using (Process p = Process.Start(psi)) p.WaitForExit(15000);
        }
        catch { }
    }

    public static void BorrarCarpeta(string c)
    {
        if (!Directory.Exists(c)) return;
        foreach (string f in Directory.GetFiles(c, "*", SearchOption.AllDirectories))
            File.SetAttributes(f, FileAttributes.Normal);
        Directory.Delete(c, true);
    }

    public static string Claves(string raiz, string id)
    {
        string f = Path.Combine(raiz, "Datos", "claves.txt");
        if (!File.Exists(f)) return null;
        foreach (string l in File.ReadAllLines(f))
            if (l.StartsWith(id + "=")) return l.Substring(id.Length + 1).Trim();
        return null;
    }
}

// Colores de la ventana segun el juego elegido (pedido de Santiago, 07/12): rojo/naranja, verde y azul.
static class Tema
{
    public static Color Acento, Claro, Oscuro, Negro, Elegido;
    public static PrivateFontCollection Letras = new PrivateFontCollection();
    public static void Poner(string id)
    {
        if (id == "BFME2") { Acento = Color.FromArgb(150, 190, 96); Claro = Color.FromArgb(206, 232, 150); Oscuro = Color.FromArgb(70, 106, 40); Negro = Color.FromArgb(6, 10, 5); Elegido = Color.FromArgb(34, 52, 22); }
        else if (id == "RotWK") { Acento = Color.FromArgb(116, 172, 224); Claro = Color.FromArgb(184, 220, 250); Oscuro = Color.FromArgb(44, 86, 134); Negro = Color.FromArgb(4, 8, 14); Elegido = Color.FromArgb(20, 40, 64); }
        else if (id == "AotR") { Acento = Color.FromArgb(214, 176, 98); Claro = Color.FromArgb(246, 220, 150); Oscuro = Color.FromArgb(122, 88, 30); Negro = Color.FromArgb(11, 9, 5); Elegido = Color.FromArgb(58, 44, 18); }
        else { Acento = Color.FromArgb(230, 134, 58); Claro = Color.FromArgb(255, 196, 112); Oscuro = Color.FromArgb(158, 50, 20); Negro = Color.FromArgb(13, 5, 3); Elegido = Color.FromArgb(74, 24, 10); }
    }
    public static Color A(int alfa) { return Color.FromArgb(alfa, Acento); }
    public static Color N(int alfa) { return Color.FromArgb(alfa, Negro); }
    // letra de los titulos del juego (Datos\arte\titulos.ttf, sale de data.big); sin el archivo, Palatino
    public static Font Letra(float px)
    {
        return Letras.Families.Length > 0 ? new Font(Letras.Families[0], px, FontStyle.Regular, GraphicsUnit.Pixel) : new Font("Palatino Linotype", px * 0.95f, FontStyle.Bold, GraphicsUnit.Pixel);
    }
}

class Ventana : Form
{
    static readonly Color Fondo = Color.FromArgb(24, 22, 20);
    static readonly Color Panel2 = Color.FromArgb(36, 33, 29);
    static readonly Color Oro = Color.FromArgb(214, 176, 98);
    static readonly Color Texto = Color.FromArgb(232, 226, 214);
    static readonly Color Gris = Color.FromArgb(160, 152, 140);

    // Raiz con Juegos\, Mejoras\ y Datos\ (la de la ISO o la del launcher). BFME_RAIZ la cambia para probar.
    readonly string raiz = string.IsNullOrEmpty(Environment.GetEnvironmentVariable("BFME_RAIZ"))
        ? Path.GetDirectoryName(Application.ExecutablePath) : Environment.GetEnvironmentVariable("BFME_RAIZ");
    Juego actual;
    readonly List<Button> botonesJuego = new List<Button>();
    Label estado, lEstado, lFps, lCam;
    FlowLayoutPanel panelMejoras;
    readonly List<CheckBox> casillas = new List<CheckBox>();
    ComboBox fps, camara, velocidad;
    CheckBox invertir;
    Label lVel, lIdi, tDet;
    ComboBox idioma, voces;
    Label lVoz;
    TituloOro lDet;
    Button bIdioma;
    CasillaOro filaIdioma;
    string elegidaFila = "";   // "" = sobre el juego, "idioma" o la carpeta de la mejora
    bool leyendoIdioma;
    readonly ToolTip pista = new ToolTip();
    public static bool Otra;   // cerrar y abrir de nuevo (cambio de idioma del launcher)
    static string ultimoJuego, ultimaBase;
    static string T(string s) { return Idi.T(s); }
    string DirIdiomas { get { return Path.Combine(raiz, "Idiomas"); } }
    bool leyendoCamara;
    CheckBox accesos;
    Button bMod, bInstalar, bMejoras, bDesinstalar, bJugar, bCarpeta, bConfig, bBase;
    TextBox tBase;
    BarraOro barra;
    bool ocupado;

    string DirJuegos { get { return Path.Combine(raiz, "Juegos"); } }
    string DirMejoras { get { return Path.Combine(raiz, "Mejoras"); } }

    // ------------------------------------------------------------------ aspecto
    // El arte (fondos, cursor, icono) se lee de Datos\arte: lo arma armar_iso_bfme.ps1 desde los archivos de los juegos
    // (pantallas de carga anchas, data\cursors). Si no esta, la ventana queda con colores lisos.
    Rectangle RBanner, RIzq, RMejoras;  // los calcula Acomodar segun el tamanio de la ventana
    readonly Dictionary<string, Image> fondos = new Dictionary<string, Image>(), fuentes = new Dictionary<string, Image>();
    Label lUso, lTeclas;
    TituloOro lTitulo, lBase, lPantalla;
    bool hayFps;
    ComboBox pantalla;
    readonly System.Windows.Forms.Timer tFondo = new System.Windows.Forms.Timer { Interval = 70 };
    bool armada, capturando;
    const string ClaveUsuario = @"Software\ColeccionBFME";
    [System.Runtime.InteropServices.DllImport("user32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
    static extern IntPtr LoadCursorFromFile(string f);

    string Arte(string nombre) { return Path.Combine(raiz, "Datos", "arte", nombre); }

    Image Fuente(Juego j)
    {
        Image i;
        if (fuentes.TryGetValue(j.Id, out i)) return i;
        foreach (string n in new[] { "banner_", "fondo_" })
            try { string a = Arte(n + j.Id + ".jpg"); if (i == null && File.Exists(a)) i = Image.FromStream(new MemoryStream(File.ReadAllBytes(a))); } catch { }
        fuentes[j.Id] = i;
        return i;
    }

    Image Fondo_(Juego j)
    {
        Image ya;
        if (fondos.TryGetValue(j.Id, out ya)) return ya;
        var b = new Bitmap(Math.Max(1, ClientSize.Width), Math.Max(1, ClientSize.Height), System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
        using (Graphics g = Graphics.FromImage(b))
        {
            g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAlias;
            g.Clear(Tema.Negro);
            Image src = Fuente(j);
            if (src != null)
            {
                // Toda la ventana: la imagen cubriendo, bien oscurecida.
                float k = Math.Max((float)b.Width / src.Width, (float)b.Height / src.Height);
                float w = src.Width * k, h = src.Height * k;
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.Low;
                g.DrawImage(src, (b.Width - w) / 2, (b.Height - h) / 2, w, h);
                using (var sb = new SolidBrush(Tema.N(218))) g.FillRectangle(sb, 0, 0, b.Width, b.Height);
                // Cartel: la franja de la imagen con lo importante, a todo el ancho.
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                float sw = src.Width, sh = sw * RBanner.Height / RBanner.Width;
                if (sh > src.Height) { sh = src.Height; sw = sh * RBanner.Width / RBanner.Height; }
                float sy = Math.Max(0, Math.Min(src.Height - sh, src.Height * Centro(j) - sh / 2));
                g.DrawImage(src, RBanner, new RectangleF((src.Width - sw) / 2, sy, sw, sh), GraphicsUnit.Pixel);
                Desvanecer(g, RBanner);
            }
            // Nombre del juego sobre el cartel, abajo a la izquierda (el boton Jugar va a la derecha)
            float tam = U(50), lugar = bJugar.Left - RBanner.X - U(72);
            using (Font p = Tema.Letra(tam)) tam *= Math.Min(1f, lugar / g.MeasureString(j.Ver, p).Width);
            using (Font f = Tema.Letra(tam))
            {
                SizeF m = g.MeasureString(j.Ver, f);
                var rs = new Rectangle(RBanner.X, RBanner.Bottom - U(120), RBanner.Width, U(120));
                using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(rs.X, rs.Y - 1, rs.Width, rs.Height + 2), Tema.N(0), Tema.N(235), 90f)) g.FillRectangle(lb, rs);
                float x = RBanner.X + U(56), y = RBanner.Bottom - m.Height - U(16);
                using (var sb = new SolidBrush(Color.FromArgb(220, 0, 0, 0))) { g.DrawString(j.Ver, f, sb, x + 3, y + 3); g.DrawString(j.Ver, f, sb, x - 1, y + 1); }
                using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x, y, m.Width + 1, m.Height + 1), Color.FromArgb(255, 246, 214), Tema.Acento, 90f)) g.DrawString(j.Ver, f, lb, x, y);
            }
            using (var p = new System.Drawing.Drawing2D.LinearGradientBrush(RIzq, Color.FromArgb(150, Tema.Elegido), Tema.N(215), 90f)) g.FillRectangle(p, RIzq);
            using (var p = new SolidBrush(Tema.N(200))) g.FillRectangle(p, RMejoras);
            Adorno.Marco(g, RIzq, K, 0.5f);
            Adorno.Marco(g, RBanner, K, 1f);
            Adorno.Marco(g, RMejoras, K, 0.5f);
            using (var p = new Pen(Tema.A(90), Math.Max(1f, K))) g.DrawLine(p, XDet - U(16), RMejoras.Y + U(22), XDet - U(16), RMejoras.Bottom - U(22));
            Adorno.Anillo(g, new RectangleF(RIzq.X + U(27), RIzq.Y + U(30), U(54), U(44)), K);
            Adorno.Filete(g, RIzq.X + U(20), RIzq.Y + U(102), RIzq.Width - U(40), K);
        }
        fondos[j.Id] = b;
        return b;
    }

    int XDet { get { return RMejoras.X + U(14) + Math.Min(U(400), (int)(RMejoras.Width * 0.42f)) + U(32); } }

    static float Centro(Juego j) { return j.Id == "BFME1" ? 0.40f : j.Id == "BFME2" ? 0.60f : j.Id == "AotR" ? 0.50f : 0.27f; }

    // Pedazo de la imagen del juego para su boton de la izquierda.
    Image Mini(Juego j)
    {
        Image src = Fuente(j);
        if (src == null) return null;
        var b = new Bitmap(520, 128, System.Drawing.Imaging.PixelFormat.Format32bppPArgb);
        float sw = src.Width * 0.62f, sh = sw * b.Height / b.Width, cx = src.Width * 0.5f;
        using (Graphics g = Graphics.FromImage(b))
        {
            g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
            g.DrawImage(src, new Rectangle(0, 0, b.Width, b.Height), new RectangleF(cx - sw * 0.62f, Math.Max(0, Math.Min(src.Height - sh, src.Height * Centro(j) - sh / 2)), sw, sh), GraphicsUnit.Pixel);
        }
        return b;
    }

    // Todo crece con la ventana: K = 1 a 1180 x 800 (Santiago la usa maximizada en 3440x1440 y la letra quedaba chica, 07/12).
    float K = 1f;
    int U(float n) { return (int)Math.Round(n * K); }
    Font fTexto, fChica, fNegra;
    static Font Libro(float px, FontStyle e = FontStyle.Regular) { return new Font("Palatino Linotype", px, e, GraphicsUnit.Pixel); }

    // Pone controles en una fila, cada uno con el ancho de su texto (los desplegables, con el de su Tag).
    int Fila(int x, int y, int alto, params Control[] cs)
    {
        foreach (Control c in cs)
        {
            int w = c is ComboBox ? U((int)c.Tag) : TextRenderer.MeasureText(c.Text, c.Font).Width + (c is CheckBox ? U(36) : U(4));
            c.SetBounds(x, y + (c is ComboBox ? (alto - c.Height) / 2 : 0), w, alto);
            x += w + (c is Label ? U(6) : U(22));
        }
        return x;
    }

    void Acomodar()
    {
        if (!armada || ClientSize.Width < 200 || ClientSize.Height < 200) return;
        int W = ClientSize.Width, H = ClientSize.Height;
        float k = Math.Max(0.9f, Math.Min(1.35f, Math.Min(W / 1180f, H / 800f)));
        SuspendLayout();
        if (fTexto == null || Math.Abs(k - K) > 0.005f)
        {
            K = k;
            fTexto = Libro(U(16)); fChica = Libro(U(14)); fNegra = Libro(U(16.5f));
            Adorno.K = K;
            foreach (Control c in Controls)
                if (c is ComboOro) { c.Font = fTexto; ((ComboOro)c).ItemHeight = U(25); }
                else if (c is TextBox || c is CheckBox) c.Font = fTexto;
                else if (c is Label) c.Font = c == lUso || c == lTeclas || c == estado || c == lEstado ? fChica : fTexto;
        }
        int m = U(14), L = m + U(18), LW = U(292);
        RIzq = new Rectangle(m, m, U(328), H - 2 * m);
        lTitulo.SetBounds(L + U(76), m + U(20), LW - U(76), U(66));
        int y = m + U(114);
        foreach (Button b in botonesJuego) { b.SetBounds(L, y, LW, U(80)); y += U(84); }
        y += U(8);
        lBase.SetBounds(L, y, LW, U(30)); y += U(33);
        tBase.SetBounds(L, y, LW - U(54), tBase.Height);
        bBase.SetBounds(L + LW - U(50), y - U(2), U(50), tBase.Height + U(4)); y += tBase.Height + U(8);
        accesos.SetBounds(L, y, LW, U(30)); y += U(38);
        lPantalla.SetBounds(L, y, LW, U(30)); y += U(33);
        pantalla.SetBounds(L, y, LW, pantalla.Height); y += pantalla.Height + U(8);
        lUso.SetBounds(L, H - m - U(54), LW, U(42));
        lUso.Visible = y < lUso.Top;

        int x = RIzq.Right + m, w = W - x - m;
        RBanner = new Rectangle(x, m, w, Math.Max(U(170), Math.Min((int)(w * 0.27), (int)(H * 0.33))));
        bJugar.SetBounds(RBanner.Right - U(296), RBanner.Bottom - U(96), U(244), U(74));
        bIdioma.SetBounds(RBanner.Right - U(232), RBanner.Y + U(18), U(178), U(36));
        y = RBanner.Bottom + U(8);
        estado.SetBounds(x + U(4), y, w, U(22)); y += U(30);
        int yb = H - m - U(96);
        RMejoras = new Rectangle(x, y, w, yb - U(12) - y);
        AcomodarMejoras();
        AcomodarDetalle();

        // botones: ancho segun el texto; si no entran, se angostan parejo
        var bs = new[] { bInstalar, bMejoras, bCarpeta, bDesinstalar };
        if (hayMod) bs = new[] { bInstalar, bMejoras, bMod, bCarpeta, bDesinstalar };
        int[] an;
        using (Font f = Tema.Letra(U(18))) an = bs.Select(b => (int)Medir(b.Text, f) + U(52)).ToArray();
        float q = Math.Min(1f, (w - U(8) * (bs.Length - 1)) / (float)an.Sum());
        int bx = x;
        for (int i = 0; i < bs.Length; i++) { int a = (int)(an[i] * q); bs[i].SetBounds(bx, yb, a, U(50)); bx += a + U(8); }
        barra.SetBounds(x, H - m - U(40), w, U(12));
        lEstado.SetBounds(x + U(4), H - m - U(25), w, U(25));
        ResumeLayout(false);
    }

    static float Medir(string t, Font f) { using (var b = new Bitmap(1, 1)) using (Graphics g = Graphics.FromImage(b)) return g.MeasureString(t, f).Width; }

    // Lista a la izquierda (una fila por mejora) y, a la derecha, la explicacion y los ajustes de la fila elegida
    // (pedido de Santiago, 08/12: menos texto a la vista).
    void AcomodarMejoras()
    {
        var r = new Rectangle(RMejoras.X + U(14), RMejoras.Y + U(16), XDet - U(32) - RMejoras.X - U(14), RMejoras.Height - U(30));
        if (r.Width < 50 || r.Height < 20 || fTexto == null) return;
        panelMejoras.SuspendLayout();
        panelMejoras.Bounds = r;
        panelMejoras.BackColor = Tema.Negro;
        int alto = U(38), n = panelMejoras.Controls.Count, util = r.Width - (n * alto > r.Height ? SystemInformation.VerticalScrollBarWidth + 2 : 0);
        foreach (Control f in panelMejoras.Controls) { f.Font = fNegra; f.Margin = new Padding(0); f.Size = new Size(util, alto); }
        panelMejoras.ResumeLayout();
    }

    void AcomodarDetalle()
    {
        if (fTexto == null || actual == null) return;
        bool idi = elegidaFila == "idioma", cam = hayCam && elegidaFila.StartsWith("Pantalla ancha"), cuadros = hayFps && elegidaFila.StartsWith("60 fps");
        lIdi.Visible = idioma.Visible = lVoz.Visible = voces.Visible = idi;
        lFps.Visible = fps.Visible = cuadros;
        lCam.Visible = camara.Visible = lVel.Visible = velocidad.Visible = invertir.Visible = lTeclas.Visible = cam;
        int x = XDet, w = Math.Min(U(860), RMejoras.Right - U(24) - x), y = RMejoras.Y + U(18);
        lDet.SetBounds(x, y, w, U(32)); y += U(40);
        int h = TextRenderer.MeasureText(tDet.Text, fTexto, new Size(w - U(8), 0), TextFormatFlags.WordBreak).Height + U(6);
        tDet.SetBounds(x, y, w, h); y += h + U(10);
        bConfig.Visible = false;
        if (idi) { Fila(x, y, U(34), lIdi, idioma); Fila(x, y + U(42), U(34), lVoz, voces); }
        if (cuadros) Fila(x, y, U(34), lFps, fps);
        if (!cam) return;
        Fila(x, y, U(34), lCam, camara); y += U(38);
        Fila(x, y, U(34), lVel, velocidad, invertir); y += U(42);
        h = TextRenderer.MeasureText(lTeclas.Text, fChica, new Size(w - U(8), 0), TextFormatFlags.WordBreak).Height + U(4);
        lTeclas.SetBounds(x, y, w, h); y += h + U(8);
        bConfig.SetBounds(x, y, U(210), U(38));
        bConfig.Visible = Sistema.Carpeta(actual) != null && y + U(38) < RMejoras.Bottom - U(10);
    }

    CasillaOro FilaMejora(string id, string texto, bool casilla)
    {
        var f = new CasillaOro { Text = texto, Tag = id, SinCasilla = !casilla, EnLista = true, Elegida = id == elegidaFila, ForeColor = Color.FromArgb(236, 226, 206) };
        f.AlElegir = delegate
        {
            elegidaFila = id;
            foreach (CasillaOro o in panelMejoras.Controls) { o.Elegida = o == f; o.Invalidate(); }
            Detallar();
        };
        panelMejoras.Controls.Add(f);
        return f;
    }

    void Detallar()
    {
        Juego j = actual;
        if (elegidaFila == "")
        {
            lDet.Text = T("Sobre el juego");
            tDet.Text = T(j.Resumen) + "\n\n" + (j.Instalador != null
                ? T("Jugar abre el juego directo. Si hay una versión nueva del mod aparece el botón Actualizar, y las mejoras se ponen de nuevo solas.")
                : T("Ya viene con: ") + T(j.Parche) + T(", compatibilidad con Windows y permiso en el firewall para jugar en red."));
        }
        else if (elegidaFila == "idioma")
        {
            lDet.Text = T("Idioma del juego");
            tDet.Text = j.Id == "BFME1" ? T("Las voces están solo en español, porque es lo que trae este disco.") :
                j.Id == "AotR" ? T("Las voces del mod solo existen en inglés.") :
                T("Cada juego guarda lo suyo. Se pueden combinar, por ejemplo voces en inglés con textos en español.");
        }
        else { lDet.Text = Datos.Mostrar(elegidaFila); tDet.Text = T(Datos.Describir(j, elegidaFila)); }
        AcomodarDetalle();
        lDet.Invalidate();
    }

    void RehacerFondo()
    {
        tFondo.Stop();
        if (!armada || actual == null || WindowState == FormWindowState.Minimized) return;
        BackgroundImage = null;
        foreach (Image i in fondos.Values) i.Dispose();
        fondos.Clear();
        BackgroundImage = Fondo_(actual);
        Invalidate(true);
    }

    protected override void OnResize(EventArgs e)
    {
        base.OnResize(e);
        if (!armada || WindowState == FormWindowState.Minimized) return;
        Acomodar();
        tFondo.Stop(); tFondo.Start();  // el fondo se redibuja cuando se deja de mover
    }

    protected override void OnFormClosing(FormClosingEventArgs e)
    {
        base.OnFormClosing(e);
        if (capturando) return;
        try
        {
            Size t = WindowState == FormWindowState.Normal ? Size : RestoreBounds.Size;
            using (RegistryKey k = Registry.CurrentUser.CreateSubKey(ClaveUsuario)) k.SetValue("Ventana", t.Width + "x" + t.Height + (WindowState == FormWindowState.Maximized ? "xM" : ""));
        }
        catch { }
    }

    // Borde del cartel fundido con el fondo.
    static void Desvanecer(Graphics g, Rectangle r)
    {
        int n = 36;
        Color o = Tema.N(218), t = Tema.N(0);
        using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(r.X - 1, r.Y, n + 2, r.Height), o, t, 0f)) g.FillRectangle(lb, r.X, r.Y, n, r.Height);
        using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(r.Right - n - 1, r.Y, n + 2, r.Height), t, o, 0f)) g.FillRectangle(lb, r.Right - n, r.Y, n, r.Height);
        using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(r.X, r.Bottom - n - 1, r.Width, n + 2), t, o, 90f)) g.FillRectangle(lb, r.X, r.Bottom - n, r.Width, n);
    }

    // Cursor del juego (.ico de data\cursors convertido a .cur en memoria).
    Cursor CursorDelJuego()
    {
        try
        {
            string f = Arte("cursor.ico");
            if (!File.Exists(f)) return null;
            byte[] d = File.ReadAllBytes(f);
            d[2] = 2;                                   // tipo: cursor
            d[10] = 0; d[11] = 0; d[12] = 0; d[13] = 0; // punto activo arriba a la izquierda
            // new Cursor(stream) de .NET lo pasa a blanco y negro (se veia negro, 07/12): lo carga Windows desde un archivo
            string t = Path.Combine(Path.GetTempPath(), "coleccion_bfme.cur");
            try { File.WriteAllBytes(t, d); } catch { }
            IntPtr h = LoadCursorFromFile(t);
            return h == IntPtr.Zero ? null : new Cursor(h);
        }
        catch { return null; }
    }

    Label Etiqueta(string t, Color c)
    {
        var l = new Label { Text = t, ForeColor = c, BackColor = Color.Transparent };
        Controls.Add(l);
        return l;
    }

    TituloOro Titulo(string t, float px, bool filete)
    {
        var l = new TituloOro { Text = t, Px = px, Filete = filete };
        Controls.Add(l);
        return l;
    }

    ComboOro Lista(int ancho)
    {
        var c = new ComboOro { Tag = ancho, DropDownStyle = ComboBoxStyle.DropDownList, BackColor = Color.FromArgb(28, 23, 17), ForeColor = Texto, FlatStyle = FlatStyle.Flat };
        Controls.Add(c);
        return c;
    }

    [System.Runtime.InteropServices.DllImport("dwmapi.dll")]
    static extern int DwmSetWindowAttribute(IntPtr h, int a, ref int v, int n);
    [System.Runtime.InteropServices.DllImport("uxtheme.dll", EntryPoint = "#135")]
    static extern int ModoOscuro(int modo);
    [System.Runtime.InteropServices.DllImport("uxtheme.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode)]
    static extern int SetWindowTheme(IntPtr h, string app, string id);

    // Barra de titulo y de desplazamiento oscuras (Windows 10 1903 en adelante; en otros quedan las comunes).
    protected override void OnHandleCreated(EventArgs e)
    {
        base.OnHandleCreated(e);
        if (Environment.OSVersion.Version.Build < 18362) return;
        try { int si = 1; DwmSetWindowAttribute(Handle, 20, ref si, 4); ModoOscuro(2); } catch { }
    }

    public Ventana()
    {
        Idi.Leer();
        Text = T(Datos.NombreColeccion);
        try { Icon = File.Exists(Arte("anillo.ico")) ? new Icon(Arte("anillo.ico")) : Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
        AutoScaleMode = AutoScaleMode.None;  // las letras van en pixeles y las agranda Acomodar
        try { if (File.Exists(Arte("titulos.ttf"))) Tema.Letras.AddFontFile(Arte("titulos.ttf")); } catch { }
        Tema.Poner("BFME1");
        StartPosition = FormStartPosition.CenterScreen;
        Rectangle area = Screen.PrimaryScreen.WorkingArea;
        ClientSize = new Size(1100, 730);
        MinimumSize = new Size(Math.Min(Size.Width, area.Width), Math.Min(Size.Height, area.Height));
        int alto = Math.Max(730, (int)(area.Height * 0.88) - 40);
        ClientSize = new Size(Math.Max(1100, Math.Min((int)(area.Width * 0.94), (int)(alto * 1.65))), alto);
        try
        {
            using (RegistryKey k = Registry.CurrentUser.OpenSubKey(ClaveUsuario))
            {
                string[] v = ((k == null ? null : k.GetValue("Ventana") as string) ?? "").Split('x');
                if (v.Length >= 2) Size = new Size(Math.Min(int.Parse(v[0]), area.Width), Math.Min(int.Parse(v[1]), area.Height));
                if (v.Length == 3) WindowState = FormWindowState.Maximized;
            }
        }
        catch { }
        BackColor = Fondo;
        BackgroundImageLayout = ImageLayout.None;
        DoubleBuffered = true;
        ForeColor = Texto;
        Font = Libro(17);
        Cursor cur = CursorDelJuego();
        if (cur != null) Cursor = cur;
        SuspendLayout();

        lTitulo = Titulo(T("La Batalla por\nla Tierra Media"), 25, false);
        foreach (Juego j in Datos.Juegos)
        {
            Juego jj = j;
            var b = new BotonOro { Tag = j, Izquierda = true, Mini = Mini(j) };
            b.Click += delegate { Elegir(jj); };
            Controls.Add(b);
            botonesJuego.Add(b);
        }

        lBase = Titulo(T("Carpeta de instalación"), 20, true);
        tBase = new TextBox { BackColor = Color.FromArgb(28, 23, 17), ForeColor = Texto, BorderStyle = BorderStyle.FixedSingle, Text = Sistema.Base() };
        Controls.Add(tBase);
        bBase = Boton("…");
        bBase.Click += delegate
        {
            using (var d = new FolderBrowserDialog { SelectedPath = tBase.Text, Description = T("Carpeta donde van los juegos (cada uno en su subcarpeta)") })
                if (d.ShowDialog(this) == DialogResult.OK) { tBase.Text = d.SelectedPath; Refrescar(); }
        };
        pista.SetToolTip(tBase, T("Cada juego va en su subcarpeta."));
        if (ultimaBase != null) tBase.Text = ultimaBase;
        accesos = new CasillaOro { Text = T("Accesos en el escritorio"), Checked = true, ForeColor = Texto };
        Controls.Add(accesos);
        lPantalla = Titulo(T("Pantalla"), 20, true);
        pantalla = Lista(292);
        foreach (string m in ModosPantalla()) pantalla.Items.Add(m);
        pantalla.SelectedIndex = 0;
        try
        {
            using (RegistryKey k = Registry.CurrentUser.OpenSubKey(ClaveUsuario))
            {
                string v = k == null ? null : k.GetValue("Pantalla") as string;
                for (int n = 1; v != null && n < pantalla.Items.Count; n++) if (pantalla.Items[n].ToString().EndsWith(" " + v)) pantalla.SelectedIndex = n;
            }
        }
        catch { }
        pantalla.SelectedIndexChanged += delegate { CambiarPantalla(); };
        pista.SetToolTip(pantalla, T("Automática usa la resolución del monitor. Vale para los cuatro juegos."));
        lUso = Etiqueta(T("Para uso personal: este disco trae los archivos de los juegos."), Color.FromArgb(140, 130, 114));

        estado = Etiqueta("", Gris);
        lDet = Titulo("", 22, true);
        tDet = Etiqueta("", Color.FromArgb(214, 204, 186));
        lIdi = Etiqueta(T("Textos:"), Texto);
        idioma = Lista(200);
        idioma.SelectedIndexChanged += delegate { CambiarIdioma(); };
        lVoz = Etiqueta(T("Voces:"), Texto);
        voces = Lista(200);
        voces.SelectedIndexChanged += delegate { CambiarIdioma(); };
        bIdioma = Boton(T("Idioma: Español"));
        bIdioma.Click += delegate
        {
            if (ocupado) return;
            Idi.Guardar(!Idi.En);
            ultimoJuego = actual.Id; ultimaBase = tBase.Text;
            Otra = true;
            Close();
        };
        panelMejoras = new PanelSuave { AutoScroll = true, FlowDirection = FlowDirection.LeftToRight, WrapContents = true };
        panelMejoras.HandleCreated += delegate { try { SetWindowTheme(panelMejoras.Handle, "DarkMode_Explorer", null); } catch { } };
        Controls.Add(panelMejoras);
        lFps = Etiqueta(T("Cuadros por segundo:"), Texto);
        fps = Lista(210);
        fps.Items.AddRange(new object[] { "60", "75", "90", "120", "165", "240 (experimental)" });
        fps.SelectedIndex = 0;
        // La camara se guarda al elegir.
        lCam = Etiqueta(T("Cámara:"), Texto);
        camara = Lista(276);
        camara.Items.AddRange(new object[] { T("Mejorada (WASD, Q/E y zoom)"), T("Solo zoom más lejos"), T("De fábrica") });
        camara.SelectedIndex = 0;
        camara.SelectedIndexChanged += delegate { GuardarCamara(); };
        lVel = Etiqueta(T("Velocidad:"), Texto);
        velocidad = Lista(92);
        foreach (int v in Velocidades) velocidad.Items.Add(v + " %");
        velocidad.SelectedIndex = Array.IndexOf(Velocidades, 60);
        velocidad.SelectedIndexChanged += delegate { GuardarCamara(); };
        invertir = new CasillaOro { Text = T("Invertir giro de Q y E"), ForeColor = Texto, Checked = true };
        invertir.CheckedChanged += delegate { GuardarCamara(); };
        Controls.Add(invertir);
        foreach (Label l in new[] { lFps, lCam, lVel, lIdi, lVoz }) l.TextAlign = ContentAlignment.MiddleLeft;

        lTeclas = Etiqueta(TeclasB1, Gris);

        bInstalar = Boton(T("Instalar"));
        bMejoras = Boton(T("Aplicar mejoras"));
        bJugar = Boton(T("Jugar"), true);
        bMod = Boton(T("Launcher del mod"));
        bMod.Click += delegate { LauncherMod(); };
        bCarpeta = Boton(T("Abrir carpeta"));
        bConfig = Boton(T("Ajustes avanzados"));
        bDesinstalar = Boton(T("Desinstalar"));
        bInstalar.Click += delegate { Instalar(); };
        bMejoras.Click += delegate { SoloMejoras(); };
        bJugar.Click += delegate { Jugar(); };
        bCarpeta.Click += delegate { string c = Sistema.Carpeta(actual); if (c != null) Process.Start("explorer.exe", "\"" + c + "\""); };
        bConfig.Click += delegate { Configurar(); };
        bDesinstalar.Click += delegate { Desinstalar(); };

        barra = new BarraOro();
        lEstado = Etiqueta("", Gris);
        Controls.Add(barra);
        ResumeLayout(false);
        tFondo.Tick += delegate { RehacerFondo(); };
        armada = true;
        Elegir(Datos.Buscar(ultimoJuego ?? "BFME1"));
    }

    Button Boton(string t, bool fuerte = false)
    {
        var b = new BotonOro { Text = t, Fuerte = fuerte };
        Controls.Add(b);
        return b;
    }

    void Elegir(Juego j)
    {
        if (ocupado) return;
        actual = j;
        Refrescar();
    }

    static string TeclasB1 { get { return T("W A S D mueven la cámara  ·  Q y E la giran  ·  Ctrl+A atacar al avanzar  ·  Ctrl+S detener  ·  Ctrl+Q elegir todas las unidades  ·  ") +
        T("Ctrl+E elegir las del mismo tipo"); } }
    bool hayCam, hayMod;
    string versionAotr;   // la que publica el servidor del mod (null = sin consultar)
    bool consultando;

    List<string> MejorasDisponibles(Juego j)
    {
        var l = new List<string>();
        string d = Path.Combine(DirMejoras, j.Id);
        if (Directory.Exists(d))
            foreach (string s in Directory.GetDirectories(d)) l.Add(Path.GetFileName(s));
        l.Sort(StringComparer.OrdinalIgnoreCase);
        return l;
    }

    void Refrescar()
    {
        Juego j = actual;
        Tema.Poner(j.Id);
        BackColor = Tema.Negro;
        foreach (Button bb in botonesJuego)
        {
            var b = (BotonOro)bb;
            Juego bj = (Juego)b.Tag;
            string c = Sistema.Carpeta(bj);
            b.Text = bj.Ver;
            b.Linea2 = c != null ? T("Instalado") : T("No instalado");
            b.Elegido = bj == j;
            b.Invalidate();
        }

        string carpeta = Sistema.Carpeta(j);
        bool hayJuego = File.Exists(Path.Combine(DirJuegos, j.Id, j.Instalador ?? j.Exe));
        estado.Text = T(j.Parche) + "   ·   " + (carpeta != null
            ? T("Instalado en ") + carpeta + (Sistema.EsPropia(j) ? "" : T(" (de otro programa: solo mejoras)"))
            : (hayJuego ? T("No instalado: va a ") + Path.Combine(tBase.Text, j.Id) : T("No instalado (este disco no trae el juego)")));
        lTeclas.Text = j.Id == "BFME1" ? TeclasB1 : T("W A S D mueven la cámara  ·  Q y E la giran  ·  Para usar el atajo de una de esas letras (un botón o una orden), apretá Ctrl y la letra");

        var inst = carpeta != null ? Sistema.LeerManifiesto(carpeta) : new Dictionary<string, List<string>>();
        panelMejoras.SuspendLayout();
        panelMejoras.Controls.Clear();
        casillas.Clear();
        hayFps = false;
        var nombres = MejorasDisponibles(j);
        foreach (string m in inst.Keys) if (!nombres.Contains(m)) nombres.Add(m);
        textosEs = nombres.FirstOrDefault(EsTextos);
        if (elegidaFila != "idioma" && !nombres.Contains(elegidaFila)) elegidaFila = "";
        LeerIdioma(j, carpeta, inst);
        FilaMejora("", T("Sobre el juego"), false);
        filaIdioma = FilaMejora("idioma", NombreIdioma(), false);
        foreach (string m in nombres.Where(n => !EsTextos(n)))
        {
            bool disponible = Directory.Exists(Path.Combine(DirMejoras, j.Id, m));
            var cb = FilaMejora(m, Datos.Mostrar(m) + (disponible ? "" : T("  (solo se puede quitar)")), true);
            cb.Checked = carpeta != null ? inst.ContainsKey(m) : disponible;
            casillas.Add(cb);
            if (m.StartsWith("60 fps")) hayFps = true;
        }
        panelMejoras.ResumeLayout();

        if (hayFps && carpeta != null)
        {
            string ini = Path.Combine(Datos.Motor(j, carpeta), "SAGEUnlocked.ini");
            if (File.Exists(ini))
                foreach (string l in File.ReadAllLines(ini))
                    if (l.Trim().StartsWith("fps="))
                        for (int i = 0; i < fps.Items.Count; i++)
                            if (fps.Items[i].ToString().Split(' ')[0] == l.Trim().Substring(4).Trim()) fps.SelectedIndex = i;
        }

        string iniFix = carpeta != null ? Path.Combine(Datos.Motor(j, carpeta), "bfme_fix.ini") : null;
        bool hayIni = iniFix != null && File.Exists(iniFix);
        // (Visible devuelve false hasta que la ventana se muestra: no usarlo como variable)
        bool verCam = hayCam = hayIni || (carpeta == null && nombres.Any(n => n.StartsWith("Pantalla ancha")));
        camara.Enabled = !ocupado;
        if (verCam && hayIni)
        {
            leyendoCamara = true;
            try
            {
                camara.SelectedIndex = LeerCamara(iniFix);
                double vel = LeerTeclado(iniFix, "velocidad", 1.0);
                velocidad.SelectedIndex = Array.IndexOf(Velocidades, Velocidades.OrderBy(v => Math.Abs(v - vel * 100)).First());
                invertir.Checked = LeerTeclado(iniFix, "giro", 1.5) < 0;
            }
            catch { }
            leyendoCamara = false;
        }
        velocidad.Enabled = invertir.Enabled = !ocupado && camara.SelectedIndex == 0;

        bMod.Visible = hayMod = j.Id == "AotR" && carpeta != null;
        if (hayMod)
        {
            string local = Sistema.Leer32(@"SOFTWARE\AotR", "Version");
            bool nueva = versionAotr != null && local != null && versionAotr != local;
            bMod.Text = nueva ? T("Actualizar a ") + versionAotr : T("Launcher del mod");
            bMod.Enabled = !ocupado;
            estado.Text = T("Versión ") + local + (nueva ? T("  (hay una nueva: ") + versionAotr + ")" : versionAotr != null ? T("  (al día)") : "") + "   ·   " + T("Instalado en ") + carpeta;
            ConsultarAotr();
        }
        bInstalar.Text = carpeta != null && Sistema.EsPropia(j) ? T("Reinstalar") : T("Instalar");
        Detallar();
        Acomodar();
        if (!fondos.ContainsKey(j.Id) || BackgroundImage != fondos[j.Id]) BackgroundImage = Fondo_(j);
        Invalidate(true);
        bInstalar.Enabled = hayJuego && !ocupado;
        bMejoras.Enabled = carpeta != null && !ocupado;
        bJugar.Enabled = bCarpeta.Enabled = carpeta != null && !ocupado;
        bConfig.Enabled = hayIni && !ocupado;
        bIdioma.Enabled = !ocupado;
        bDesinstalar.Enabled = carpeta != null && !ocupado;
        tBase.Enabled = bBase.Enabled = pantalla.Enabled = !ocupado;
        foreach (Button b in botonesJuego) b.Enabled = !ocupado;
        if (!hayJuego && carpeta == null && Directory.Exists(DirMejoras))
            lEstado.Text = T("Este disco no trae ") + j.Ver + T(". Si lo tenés instalado con otro programa, abrí esta ventana de nuevo después de instalarlo para agregarle las mejoras.");
    }

    // Camara en bfme_fix.ini: 0 = mejorada, 1 = solo zoom, 2 = de fabrica ([teclado] wasd y [camara] altura; con
    // altura 0 cada mapa usa su propio tope).
    public static int LeerCamara(string ini)
    {
        bool wasd = true, zoom = true;
        foreach (string l in File.ReadAllLines(ini))
        {
            string t = l.Trim().ToLowerInvariant();
            if (t.StartsWith("wasd=")) wasd = t.Substring(5).Trim() != "no";
            if (t.StartsWith("altura=")) { int n; zoom = int.TryParse(t.Substring(7).Trim(), out n) && n > 300; }
        }
        return wasd ? 0 : zoom ? 1 : 2;
    }

    public static void EscribirCamara(string ini, int modo, int altura)
    {
        var lineas = File.ReadAllLines(ini).ToList();
        Poner(lineas, "teclado", "wasd", modo == 0 ? "si" : "no");
        Poner(lineas, "camara", "altura", modo == 2 ? "0" : altura.ToString());
        File.WriteAllLines(ini, lineas.ToArray()); // UTF-8 sin BOM
    }

    // [teclado] velocidad (1.0 = como las flechas del juego) y giro (negativo = Q y E al reves)
    static readonly int[] Velocidades = { 25, 40, 50, 60, 75, 100 };

    public static double LeerTeclado(string ini, string clave, double def)
    {
        foreach (string l in File.ReadAllLines(ini))
        {
            string t = l.Trim().ToLowerInvariant(); double n;
            if (t.StartsWith(clave + "=") && double.TryParse(t.Substring(clave.Length + 1).Trim(), System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out n)) return n;
        }
        return def;
    }

    public static void EscribirTeclado(string ini, int vel, bool inv)
    {
        double giro = Math.Abs(LeerTeclado(ini, "giro", 1.5));
        var inva = System.Globalization.CultureInfo.InvariantCulture;
        var lineas = File.ReadAllLines(ini).ToList();
        Poner(lineas, "teclado", "velocidad", (vel / 100.0).ToString("0.00", inva));
        Poner(lineas, "teclado", "giro", (inv ? -giro : giro).ToString("0.0#", inva));
        File.WriteAllLines(ini, lineas.ToArray());
    }

    static void Poner(List<string> l, string seccion, string clave, string valor)
    {
        int s = l.FindIndex(x => x.Trim().Equals("[" + seccion + "]", StringComparison.OrdinalIgnoreCase));
        if (s < 0) { l.Add(""); l.Add("[" + seccion + "]"); s = l.Count - 1; }
        for (int i = s + 1; i < l.Count && !l[i].TrimStart().StartsWith("["); i++)
            if (l[i].Trim().StartsWith(clave + "=", StringComparison.OrdinalIgnoreCase)) { l[i] = clave + "=" + valor; return; }
        l.Insert(s + 1, clave + "=" + valor);
    }

    void GuardarCamara()
    {
        if (leyendoCamara || actual == null) return;
        string c = Sistema.Carpeta(actual);
        string ini = c != null ? Path.Combine(Datos.Motor(actual, c), "bfme_fix.ini") : null;
        if (ini == null || !File.Exists(ini)) return; // sin instalar: se aplica al instalar
        velocidad.Enabled = invertir.Enabled = camara.SelectedIndex == 0;
        try { EscribirCamara(ini, camara.SelectedIndex, Datos.Altura(actual)); EscribirTeclado(ini, Velocidades[velocidad.SelectedIndex], invertir.Checked); lEstado.Text = T("Cámara guardada: vale desde la próxima vez que abras el juego."); }
        catch (Exception ex) { MessageBox.Show(this, T("No se pudo guardar la cámara: ") + ex.Message, Text); }
    }

    static byte[] ReadAll(Stream s) { var ms = new MemoryStream(); s.CopyTo(ms); return ms.ToArray(); }

    List<string> Elegidas()
    {
        var l = new List<string>();
        foreach (CheckBox c in casillas) if (c.Checked) l.Add((string)c.Tag);
        if (textosEs != null && idioma.SelectedIndex == 0) l.Add(textosEs);
        return l;
    }

    // ------------------------------------------------------------------ idioma de cada juego
    // BFME1 y AotR: solo textos (la mejora "Textos en espanol"; sin ella, el parche y el mod vienen en ingles).
    // BFME2 y RotWK: los spanish*.big y english*.big de la carpeta lang mas Language en el registro. Los del idioma que no se usa
    // quedan con otro nombre, porque el motor podria cargar todos los .big. RotWK lee tambien la carpeta del BFME2: van juntos.
    string textosEs;
    static bool EsTextos(string m) { return m.StartsWith("Textos en espa", StringComparison.OrdinalIgnoreCase); }
    static bool PorArchivos(Juego j) { return j.Id == "BFME2" || j.Id == "RotWK"; }
    static readonly string[] Pareja = { "BFME2", "RotWK" };

    // Voces: lang\\<idioma>audio.big tiene las mismas rutas adentro en los dos idiomas, asi que alcanza con ponerle a uno el nombre del
    // otro. Los dos originales quedan en lang como voces_*.apagado y el que usa el juego es un enlace (no ocupa lugar de nuevo).
    const string VozEs = "voces_spanish.apagado", VozEn = "voces_english.apagado";

    bool Tiene(Juego j, bool voz)
    {
        string c = Sistema.Carpeta(j);
        if (c != null && !Sistema.EsPropia(j)) return false;
        string f = voz ? "englishaudio.big" : j.Id == "RotWK" ? "englishpatch202.big" : "english.big";  // sin el del 2.02 le faltan textos
        return File.Exists(Path.Combine(DirIdiomas, j.Id, "lang", f)) ||
            c != null && (voz ? File.Exists(Path.Combine(c, "lang", VozEn)) : File.Exists(Path.Combine(c, "lang", f)) || File.Exists(Path.Combine(c, "lang", f + Apagado)));
    }
    bool HayIngles(Juego j, bool voz)
    {
        if (!PorArchivos(j)) return !voz && textosEs != null;
        return Tiene(j, voz) && Pareja.Select(Datos.Buscar).All(o => o == j || Sistema.Carpeta(o) == null || Tiene(o, voz));
    }
    static bool VocesEnIngles(Juego j)
    {
        string l = Path.Combine(Sistema.Carpeta(j), "lang");
        var a = new FileInfo(Path.Combine(l, EnIngles(j) ? "englishaudio.big" : "spanishaudio.big"));
        var e = new FileInfo(Path.Combine(l, VozEn));
        return a.Exists && e.Exists && a.Length == e.Length;
    }
    string NombreIdioma()
    {
        return T("Idioma: ") + idioma.Text + (PorArchivos(actual) && idioma.SelectedIndex != voces.SelectedIndex ? (voces.SelectedIndex == 1 ? T(", voces en inglés") : T(", voces en español")) : "");
    }

    void LeerIdioma(Juego j, string carpeta, Dictionary<string, List<string>> inst)
    {
        bool mismo = j.Id == idiomaDe;  // sin instalar: queda lo que se eligio
        bool en = mismo && idioma.SelectedIndex == 1, ven = mismo && voces.SelectedIndex == 1;
        leyendoIdioma = true;
        idioma.Items.Clear(); voces.Items.Clear();
        idioma.Items.Add(T("Español")); voces.Items.Add(T(j.Id == "AotR" ? "Inglés" : "Español"));
        if (HayIngles(j, false)) idioma.Items.Add(T("Inglés"));
        if (HayIngles(j, true)) voces.Items.Add(T("Inglés"));
        if (PorArchivos(j)) { if (carpeta != null) LeerPref(j, out en, out ven); }
        else if (carpeta != null) en = textosEs != null && !inst.ContainsKey(textosEs);
        idioma.SelectedIndex = en && idioma.Items.Count > 1 ? 1 : 0;
        voces.SelectedIndex = ven && voces.Items.Count > 1 ? 1 : 0;
        idiomaDe = j.Id;
        idioma.Enabled = !ocupado && idioma.Items.Count > 1;
        voces.Enabled = !ocupado && voces.Items.Count > 1;
        leyendoIdioma = false;
    }
    string idiomaDe;
    static bool EnIngles(Juego j) { return string.Equals(Sistema.Leer32(Datos.ClaveEA + j.ClaveEA, "Language"), "English", StringComparison.OrdinalIgnoreCase); }

    void CambiarIdioma()
    {
        if (leyendoIdioma || actual == null) return;
        Juego j = actual;
        string c = Sistema.Carpeta(j);
        if (c == null)
        {
            // sin instalar: se usa al instalar
            filaIdioma.Text = NombreIdioma();
            return;
        }
        if (new[] { "lotrbfme", "lotrbfme2", "lotrbfme2ep1", "game.dat" }.Any(p => Process.GetProcessesByName(p).Length > 0))
        {
            MessageBox.Show(this, T("Cerrá el juego antes de cambiarle el idioma."), Text);
            Refrescar();
            return;
        }
        bool en = idioma.SelectedIndex == 1, ven = voces.SelectedIndex == 1;
        int fpsN = FpsElegidos();
        string tx = textosEs;
        EnHilo(T("El cambio de idioma"), delegate
        {
            var cp = new Copiador { Aviso = Avisar };
            if (PorArchivos(j)) { PonerIdioma(j, en, ven, cp); AccesosPareja(); }
            else
            {
                if (!en && !Directory.Exists(Path.Combine(DirMejoras, j.Id, tx))) throw new Exception(T("Faltan los textos en español en la carpeta del launcher."));
                var l = Sistema.LeerManifiesto(c).Keys.Where(m => m != tx).ToList();
                if (!en) l.Add(tx);
                foreach (string m in l) cp.Total += Tamanio(Path.Combine(DirMejoras, j.Id, m));
                AplicarMejoras(j, c, l, fpsN, cp, false);
            }
            Avisar(T("Idioma cambiado: vale desde la próxima vez que abras el juego."), 1, 1);
        });
    }

    // Lo elegido para cada juego queda en su carpeta (textos y voces). Como el Rey Brujo lee la carpeta del BFME2, los archivos de los
    // dos se acomodan segun el juego que se abre (Jugar; los accesos directos pasan por "/jugar Id").
    const string ArchivoPref = "_coleccion_idioma.txt";
    static void LeerPref(Juego j, out bool en, out bool ven)
    {
        string f = Path.Combine(Sistema.Carpeta(j), ArchivoPref);
        string[] p = File.Exists(f) ? File.ReadAllText(f).Trim().Split(' ') : new string[0];
        if (p.Length == 2) { en = p[0] == "en"; ven = p[1] == "en"; }
        else { en = EnIngles(j); ven = VocesEnIngles(j); }
    }
    static void GuardarPref(Juego j, bool en, bool ven) { File.WriteAllText(Path.Combine(Sistema.Carpeta(j), ArchivoPref), (en ? "en " : "es ") + (ven ? "en" : "es")); }
    void IdiomaAlJugar(Juego j)
    {
        if (!PorArchivos(j) || !Sistema.EsPropia(j)) return;
        if (new[] { "lotrbfme2", "lotrbfme2ep1", "game.dat" }.Any(p => Process.GetProcessesByName(p).Length > 0)) return;
        bool en, ven;
        LeerPref(j, out en, out ven);
        PonerIdioma(j, en, ven, new Copiador { Aviso = delegate { } });
        AccesosPareja();
    }
    // Los accesos que abrian el exe del juego directo pasan a abrirlo por aca, para que cada uno arranque con su idioma.
    static void AccesosPareja()
    {
        string yo = Application.ExecutablePath;
        if (Path.GetFileName(yo) != "Coleccion BFME.exe") return;  // desde la ISO no
        foreach (Juego j in Pareja.Select(Datos.Buscar))
        {
            string c = Sistema.Carpeta(j);
            if (c == null || !Sistema.EsPropia(j)) continue;
            foreach (string d in new[] { Sistema.Escritorio(), Sistema.MenuInicio() })
            {
                string l = Path.Combine(d, j.Nombre + ".lnk");
                try { if (File.Exists(l)) Sistema.Acceso(l, yo, c, j.Nombre + " (" + j.Parche + ")", Path.Combine(c, j.Exe), "/jugar " + j.Id); } catch { }
            }
        }
    }

    void PonerIdioma(Juego elegido, bool en, bool ven, Copiador cp)
    {
        var js = Pareja.Select(Datos.Buscar).Where(o => Sistema.Carpeta(o) != null && Sistema.EsPropia(o)).ToList();
        foreach (Juego o in js)
            if (o != elegido && !File.Exists(Path.Combine(Sistema.Carpeta(o), ArchivoPref))) { bool a, b; LeerPref(o, out a, out b); GuardarPref(o, a, b); }
        foreach (Juego o in js) cp.Total += Tamanio(Path.Combine(DirIdiomas, o.Id));
        foreach (Juego o in js) TraerIdiomas(Path.Combine(DirIdiomas, o.Id), Sistema.Carpeta(o), cp);
        foreach (Juego o in js) if (en && !Tiene(o, false) || ven && !Tiene(o, true)) throw new Exception(T("Faltan los archivos en inglés de ") + o.Ver + ".");
        foreach (Juego o in js)
        {
            ActivarIdioma(Sistema.Carpeta(o), en, ven);
            using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveEA + o.ClaveEA)) k.SetValue("Language", en ? "English" : "Spanish");
        }
        if (Sistema.Carpeta(elegido) != null) GuardarPref(elegido, en, ven);
    }

    // Deja los archivos del otro idioma en la carpeta del juego (apagados), para poder cambiar despues sin la ISO.
    static void TraerIdiomas(string origen, string carpeta, Copiador cp)
    {
        if (!Directory.Exists(origen)) return;
        foreach (string f in Directory.GetFiles(origen, "*", SearchOption.AllDirectories))
        {
            string d = Path.Combine(carpeta, f.Substring(origen.Length + 1));
            if (Path.GetFileName(d) == "englishaudio.big") d = Path.Combine(Path.GetDirectoryName(d), VozEn);
            if (File.Exists(d) && new FileInfo(d).Length == new FileInfo(f).Length) { cp.Hecho += new FileInfo(f).Length; continue; }
            cp.Copiar(f, d.EndsWith(".big") ? d + Apagado : d, T("Idioma"));
        }
    }

    [System.Runtime.InteropServices.DllImport("kernel32.dll", CharSet = System.Runtime.InteropServices.CharSet.Unicode, SetLastError = true)]
    static extern bool CreateHardLink(string nuevo, string existente, IntPtr nada);
    static bool Igual(string a, string b) { return File.Exists(b) && new FileInfo(a).Length == new FileInfo(b).Length; }

    public static void ActivarIdioma(string carpeta, bool en, bool ven)
    {
        // voces: primero se guarda el original que falte y despues se enlaza el elegido
        string l = Path.Combine(carpeta, "lang"), es = Path.Combine(l, VozEs), ing = Path.Combine(l, VozEn);
        foreach (string n in new[] { "spanish", "english" })
        {
            string f = Path.Combine(l, n + "audio.big");
            if (!File.Exists(f)) continue;
            File.SetAttributes(f, FileAttributes.Normal);
            if (Igual(f, es) || Igual(f, ing)) File.Delete(f);
            else { string d = n == "spanish" ? es : ing; if (File.Exists(d)) File.Delete(d); File.Move(f, d); }
        }
        string voz = ven ? ing : es, activo = Path.Combine(l, (en ? "english" : "spanish") + "audio.big");
        if (!File.Exists(voz)) throw new Exception(T("Faltan los archivos de voces."));
        if (!CreateHardLink(activo, voz, IntPtr.Zero)) File.Copy(voz, activo, true);
        // El parche 2.02 trae voces sueltas en ingles: con las voces en espanol se tapan con las del BFME1 y el BFME2.
        string v202 = Path.Combine(l, "voces_202.big" + Apagado), puesto = Path.Combine(carpeta, "!!!!!!!!!bfme_voces_202.big");
        if (File.Exists(puesto)) { File.SetAttributes(puesto, FileAttributes.Normal); File.Delete(puesto); }
        if (!ven && File.Exists(v202) && !CreateHardLink(puesto, v202, IntPtr.Zero)) File.Copy(v202, puesto, true);
        foreach (string f in Directory.GetFiles(Path.Combine(carpeta, "lang")))
        {
            string n = Path.GetFileName(f).ToLowerInvariant();
            if (n.Contains("audio.big")) continue;
            bool apagado = n.EndsWith(Apagado), usar = n.StartsWith(en ? "english" : "spanish");
            if (!n.StartsWith("english") && !n.StartsWith("spanish") || !n.EndsWith(".big") && !n.EndsWith(".big" + Apagado) || usar != apagado) continue;
            string d = apagado ? f.Substring(0, f.Length - Apagado.Length) : f + Apagado;
            File.SetAttributes(f, FileAttributes.Normal);
            if (File.Exists(d)) { File.SetAttributes(d, FileAttributes.Normal); File.Delete(d); }
            File.Move(f, d);
        }
    }

    int FpsElegidos() { return int.Parse(fps.SelectedItem.ToString().Split(' ')[0]); }

    // ------------------------------------------------------------------ trabajo en segundo plano
    void EnHilo(string que, Action trabajo)
    {
        ocupado = true;
        Refrescar();
        barra.Value = 0;
        var t = new Thread(delegate ()
        {
            string error = null;
            try { trabajo(); }
            catch (Exception ex) { error = ex.Message; }
            BeginInvoke((Action)delegate
            {
                ocupado = false;
                barra.Value = error == null ? 1000 : barra.Value;
                Refrescar();
                if (error != null)
                {
                    lEstado.Text = que + ": ERROR";
                    MessageBox.Show(this, que + T(" no terminó:\n\n") + error, Text, MessageBoxButtons.OK, MessageBoxIcon.Error);
                }
            });
        });
        t.IsBackground = true;
        t.Start();
    }

    void Avisar(string texto, long hecho, long total)
    {
        int v = total > 0 ? (int)(hecho * 1000 / total) : 0;
        BeginInvoke((Action)delegate { barra.Maximum = 1000; barra.Value = Math.Min(1000, Math.Max(0, v)); lEstado.Text = texto; });
    }

    // Copia archivos (saltea los que ya estan iguales: tamanio y fecha) avisando el avance.
    class Copiador
    {
        public long Total, Hecho;
        public Action<string, long, long> Aviso;
        DateTime ultimo;
        readonly byte[] buf = new byte[4 << 20];

        public void Copiar(string origen, string destino, string que)
        {
            var o = new FileInfo(origen);
            var d = new FileInfo(destino);
            if (d.Exists && d.Length == o.Length && d.LastWriteTimeUtc == o.LastWriteTimeUtc) { Hecho += o.Length; return; }
            Directory.CreateDirectory(d.DirectoryName);
            if (d.Exists) { File.SetAttributes(destino, FileAttributes.Normal); File.Delete(destino); }  // puede ser un enlace (voces)
            using (var fi = new FileStream(origen, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16))
            using (var fo = new FileStream(destino, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 16))
            {
                int n;
                while ((n = fi.Read(buf, 0, buf.Length)) > 0)
                {
                    fo.Write(buf, 0, n);
                    Hecho += n;
                    if ((DateTime.Now - ultimo).TotalMilliseconds > 100)
                    {
                        ultimo = DateTime.Now;
                        Aviso(que + ": " + o.Name + "  (" + (Hecho >> 20) + " de " + (Total >> 20) + " MB)", Hecho, Total);
                    }
                }
            }
            File.SetAttributes(destino, FileAttributes.Normal);
            File.SetLastWriteTimeUtc(destino, o.LastWriteTimeUtc);
        }
    }

    static long Tamanio(string dir)
    {
        if (!Directory.Exists(dir)) return 0;
        long t = 0;
        foreach (string f in Directory.GetFiles(dir, "*", SearchOption.AllDirectories)) t += new FileInfo(f).Length;
        return t;
    }

    // Pone y saca mejoras para que en la carpeta queden exactamente las elegidas.
    void AplicarMejoras(Juego j, string carpeta, List<string> elegidas, int fpsN, Copiador cp, bool instalacionNueva)
    {
        string motor = Datos.Motor(j, carpeta);
        var inst = Sistema.LeerManifiesto(carpeta);
        foreach (string m in inst.Keys.ToList())
        {
            if (elegidas.Contains(m) && Directory.Exists(Path.Combine(DirMejoras, j.Id, m))) continue;
            if (elegidas.Contains(m)) continue; // no esta en el disco: se deja como esta
            foreach (string a in inst[m])
            {
                string f = Path.Combine(carpeta, a);
                if (File.Exists(f)) { File.SetAttributes(f, FileAttributes.Normal); File.Delete(f); }
                BorrarSiHay(f + Apagado);
            }
            if (m.StartsWith("Pantalla ancha", StringComparison.OrdinalIgnoreCase)) BorrarSiHay(Path.Combine(motor, "bfme_fix.log"));
            if (m.StartsWith("60 fps", StringComparison.OrdinalIgnoreCase)) BorrarSiHay(Path.Combine(motor, "SAGEUnlocked.log"));
            inst.Remove(m);
        }
        foreach (string m in elegidas)
        {
            string od = Path.Combine(DirMejoras, j.Id, m);
            if (!Directory.Exists(od)) continue;
            bool yaEstaba = inst.ContainsKey(m);
            var lista = new List<string>();
            foreach (string f in Directory.GetFiles(od, "*", SearchOption.AllDirectories))
            {
                string rel = f.Substring(od.Length + 1);
                string dest = Path.Combine(carpeta, rel);
                // La configuracion que el usuario ya ajusto no se pisa (salvo al reinstalar).
                if (yaEstaba && !instalacionNueva && rel.EndsWith(".ini", StringComparison.OrdinalIgnoreCase) && File.Exists(dest)) cp.Hecho += new FileInfo(f).Length;
                else cp.Copiar(f, dest, T("Mejora ") + m);
                lista.Add(rel);
            }
            inst[m] = lista;
        }
        Sistema.EscribirManifiesto(carpeta, inst);

        if (j.Id == "AotR") { cp.Aviso(T("Textos de ") + j.Nombre + "...", cp.Hecho, Math.Max(1, cp.Total)); TextosAotr.Aplicar(carpeta); }

        string sage = Path.Combine(motor, "SAGEUnlocked.ini");
        if (File.Exists(sage) && inst.Keys.Any(k => k.StartsWith("60 fps", StringComparison.OrdinalIgnoreCase)))
        {
            var lineas = File.ReadAllLines(sage).Select(l => l.Trim().StartsWith("fps=") ? "fps=" + fpsN : l).ToArray();
            File.WriteAllLines(sage, lineas);
        }
    }

    static void BorrarSiHay(string f) { try { if (File.Exists(f)) File.Delete(f); } catch { } }

    // Pruebas sin tocar el registro: /prueba <Id> <carpeta> [mejoras separadas por ;] copia el juego y las mejoras.
    public void Prueba(string id, string carpeta, string mejoras)
    {
        Juego j = Datos.Buscar(id);
        string origen = Path.Combine(DirJuegos, j.Id);
        var elegidas = mejoras == null ? MejorasDisponibles(j) : mejoras.Split(new[] { ';' }, StringSplitOptions.RemoveEmptyEntries).ToList();
        var cp = new Copiador { Aviso = delegate (string t, long h, long tot) { } };
        if (Directory.Exists(origen))
            foreach (string f in Directory.GetFiles(origen, "*", SearchOption.AllDirectories))
                cp.Copiar(f, Path.Combine(carpeta, f.Substring(origen.Length + 1)), "Copiando");
        else Directory.CreateDirectory(carpeta);
        AplicarMejoras(j, carpeta, elegidas, 120, cp, false);
        Console.WriteLine(id + ": " + (cp.Hecho >> 20) + " MB, mejoras: " + string.Join(", ", elegidas));
    }

    public void Captura(string id, string png, int w, int h)
    {
        elegidaFila = Environment.GetEnvironmentVariable("BFME_FILA") ?? "";
        capturando = true;
        WindowState = FormWindowState.Normal;
        StartPosition = FormStartPosition.Manual;
        Location = new Point(-4000, -4000);
        ShowInTaskbar = false;
        Show();
        if (w > 0) ClientSize = new Size(w, h);
        Elegir(Datos.Buscar(id));
        RehacerFondo();
        Application.DoEvents();
        using (var bmp = new Bitmap(Width, Height))
        {
            DrawToBitmap(bmp, new Rectangle(0, 0, Width, Height));
            bmp.Save(png, System.Drawing.Imaging.ImageFormat.Png);
        }
        Close();
    }

    void Instalar()
    {
        Juego j = actual;
        string baseDir = tBase.Text.Trim().TrimEnd('\\');
        if (baseDir.Length < 3 || !Path.IsPathRooted(baseDir)) { MessageBox.Show(this, T("Elegí una carpeta de instalación válida."), Text); return; }
        string carpetaVieja = Sistema.Carpeta(j);
        string carpeta = carpetaVieja != null && Sistema.EsPropia(j) ? carpetaVieja : Path.Combine(baseDir, j.Id);

        if (j.Requiere != null && Sistema.Carpeta(Datos.Buscar(j.Requiere)) == null)
        {
            MessageBox.Show(this, j.Ver + T(" necesita ") + Datos.Buscar(j.Requiere).Ver + T(" instalado (usa sus archivos). Instalá ese primero."), Text,
                MessageBoxButtons.OK, MessageBoxIcon.Information);
            return;
        }
        if (carpetaVieja != null && !string.Equals(carpetaVieja, carpeta, StringComparison.OrdinalIgnoreCase))
        {
            if (MessageBox.Show(this, j.Ver + T(" ya está instalado en ") + carpetaVieja + T(" por otro programa.\n\nSi seguís, se instala de nuevo en ") + carpeta +
                T(" y el juego pasa a usar esa carpeta (la otra no se toca; conviene desinstalarla con su programa).\n\n¿Seguir?"), Text,
                MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        }
        else if (carpetaVieja == null && Directory.Exists(carpeta) && Directory.EnumerateFileSystemEntries(carpeta).Any())
        {
            if (MessageBox.Show(this, T("La carpeta ") + carpeta + T(" ya tiene archivos. Se van a reemplazar los del juego.\n\n¿Seguir?"), Text,
                MessageBoxButtons.YesNo, MessageBoxIcon.Question) != DialogResult.Yes) return;
        }

        var elegidas = Elegidas();
        int fpsN = FpsElegidos(), cam = camara.SelectedIndex, vel = Velocidades[velocidad.SelectedIndex];
        bool inv = invertir.Checked;
        bool acc = accesos.Checked, enIngles = idioma.SelectedIndex == 1, vozIngles = voces.SelectedIndex == 1;
        Size tam = TamanioElegido();
        if (j.Instalador != null) { InstalarAparte(j, carpeta, baseDir, acc, tam, elegidas, fpsN, cam, vel, inv); return; }
        string origen = Path.Combine(DirJuegos, j.Id);

        EnHilo(T("La instalación"), delegate
        {
            var cp = new Copiador { Aviso = Avisar };
            cp.Total = Tamanio(origen);
            foreach (string m in elegidas) cp.Total += Tamanio(Path.Combine(DirMejoras, j.Id, m));

            // 1. Archivos del juego (ya con su parche).
            foreach (string f in Directory.GetFiles(origen, "*", SearchOption.AllDirectories))
                cp.Copiar(f, Path.Combine(carpeta, f.Substring(origen.Length + 1)), T("Copiando ") + j.Ver);

            // 2. Mejoras.
            AplicarMejoras(j, carpeta, elegidas, fpsN, cp, true);
            string iniCam = Path.Combine(carpeta, "bfme_fix.ini");
            if (File.Exists(iniCam)) { EscribirCamara(iniCam, cam, Datos.Altura(j)); EscribirTeclado(iniCam, vel, inv); }

            Avisar(T("Registro, accesos y configuración..."), cp.Total, cp.Total);
            Configurar(j, carpeta, baseDir, acc, tam);
            if (PorArchivos(j)) PonerIdioma(j, enIngles, vozIngles, cp);
            Avisar(j.Ver + T(" instalado en ") + carpeta + ".", 1, 1);
        });
    }

    // Juego con instalador propio (Age of the Ring): se abre con la carpeta puesta y se espera a que termine.
    // Compatibilidad con Windows XP de Age of the Ring. La pone el launcher del mod, que nosotros no abrimos. Sin ella game.dat
    // lee "Windows 6.2", que no conoce, arma el texto de la version con basura de la pila y a veces se cierra al abrir (16/12).
    static void CompatAotr(string carpeta, bool poner)
    {
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(@"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"))
            foreach (string d in new[] { "rotwk", "aotr" })
            {
                string f = Path.Combine(carpeta, d, "lotrbfme2ep1.exe");
                if (!poner) k.DeleteValue(f, false);
                else if (File.Exists(f) && !("" + k.GetValue(f)).Contains("WINXP")) k.SetValue(f, "~ WINXPSP3");
            }
    }

    void InstalarAparte(Juego j, string carpeta, string baseDir, bool acc, Size tam, List<string> elegidas, int fpsN, int cam, int vel, bool inv)
    {
        EnHilo(T("La instalación"), delegate
        {
            Avisar(T("Seguí los pasos del instalador de ") + j.Ver + "...", 0, 1);
            string dir = Path.Combine(DirJuegos, j.Id);
            var psi = new ProcessStartInfo(Path.Combine(dir, j.Instalador), "/DIR=\"" + carpeta + "\"") { WorkingDirectory = dir, UseShellExecute = true };
            using (Process p = Process.Start(psi)) { p.WaitForExit(); if (p.ExitCode != 0) throw new Exception(T("El instalador se cerró sin terminar (código ") + p.ExitCode + ")."); }
            string real = Sistema.Carpeta(j);
            if (real == null) throw new Exception(T("El instalador terminó pero no encuentro ") + j.Exe + ".");
            using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveNuestra)) k.SetValue("Base", baseDir);
            string opt = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), j.Leaf, "Options.ini");
            if (File.Exists(opt)) PonerResolucion(opt, tam);
            var cp = new Copiador { Aviso = Avisar };
            foreach (string m in elegidas) cp.Total += Tamanio(Path.Combine(DirMejoras, j.Id, m));
            AplicarMejoras(j, real, elegidas, fpsN, cp, true);
            string iniCam = Path.Combine(Datos.Motor(j, real), "bfme_fix.ini");
            if (File.Exists(iniCam)) { EscribirCamara(iniCam, cam, Datos.Altura(j)); EscribirTeclado(iniCam, vel, inv); }
            CompatAotr(real, true);
            PonerLauncher(j, real, baseDir, acc);
            Avisar(j.Ver + T(" instalado en ") + real + ".", 1, 1);
        });
    }

    // Registro, compatibilidad, firewall, Options.ini, accesos y el launcher en <base>\Coleccion.
    const string AppPaths = @"SOFTWARE\Microsoft\Windows\CurrentVersion\App Paths\";
    void Configurar(Juego j, string carpeta, string baseDir, bool acc, Size tam)
    {
        using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveEA + j.ClaveEA))
        {
            k.SetValue("InstallPath", carpeta + "\\");
            k.SetValue("Language", "Spanish");
            k.SetValue("MapPackVersion", 65536, RegistryValueKind.DWord);
            k.SetValue("UseLocalUserMaps", 0, RegistryValueKind.DWord);
            k.SetValue("UserDataLeafName", j.Leaf);
            k.SetValue("Version", 65539, RegistryValueKind.DWord);
        }
        // El Rey Brujo busca al BFME2 por App Paths y exige que en su carpeta exista eauninstall.exe (que no va en la ISO): sin las
        // dos cosas no abre, "No se han encontrado los archivos del juego base" (15/12).
        using (RegistryKey k = Sistema.Reg32(true, AppPaths + j.Exe))
        {
            k.SetValue("", Path.Combine(carpeta, j.Exe));
            k.SetValue("Path", carpeta + "\\");
            k.SetValue("Game Registry", Datos.ClaveEA + j.ClaveEA);
            k.SetValue("Installed", 1, RegistryValueKind.DWord);
            k.SetValue("Restart", 0, RegistryValueKind.DWord);
        }
        string marca = Path.Combine(carpeta, "eauninstall.exe");
        if (j.Id == "BFME2" && !File.Exists(marca)) File.WriteAllText(marca, "Marcador de la Coleccion BFME: el Rey Brujo exige que este archivo exista en la carpeta del BFME2. No hace nada.");
        string clave = Sistema.Claves(raiz, j.Id);
        if (clave == null) clave = Sistema.Leer32(Datos.ClaveEA + j.ClaveEA + "\\ergc", "");
        if (clave != null)
            using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveEA + j.ClaveEA + "\\ergc")) k.SetValue("", clave);
        using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveNuestra))
        {
            k.SetValue("Base", baseDir);
            using (RegistryKey kj = k.CreateSubKey(j.Id)) kj.SetValue("Carpeta", carpeta);
        }

        // Modo de compatibilidad (lo mismo que pone el All in One Launcher).
        using (RegistryKey k = Registry.CurrentUser.CreateSubKey(@"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"))
            foreach (string f in new[] { j.Exe, "game.dat" })
                if (File.Exists(Path.Combine(carpeta, f))) k.SetValue(Path.Combine(carpeta, f), "~ WINXPSP3");

        // Firewall (para jugar en red local / en linea).
        foreach (string f in j.Firewall)
        {
            string p = Path.Combine(carpeta, f);
            if (!File.Exists(p)) continue;
            string n = "Coleccion BFME - " + j.Id + " (" + f + ")";
            Sistema.Netsh("advfirewall firewall delete rule name=\"" + n + "\"");
            Sistema.Netsh("advfirewall firewall add rule name=\"" + n + "\" dir=in action=allow program=\"" + p + "\" enable=yes profile=any");
        }

        // Options.ini: si no existe se crea; la resolucion se ajusta a la pantalla si se pidio.
        string dirUsr = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), j.Leaf);
        Directory.CreateDirectory(dirUsr);
        string opt = Path.Combine(dirUsr, "Options.ini");
        string resL = "Resolution = " + tam.Width + " " + tam.Height;
        if (!File.Exists(opt))
        {
            File.WriteAllText(opt, string.Join("\r\n", new[] {
                "AllHealthBars = yes", "AlternateMouseSetup = no", "AmbientVolume = 50.000000", "AudioLOD = High", "Brightness = 50",
                "FixedStaticGameLOD = UltraHigh", "FlashTutorial = 0", "HasGotOnline = yes", "HasSeenLogoMovies = yes", "HeatEffects = yes",
                "IdealStaticGameLOD = UltraHigh", "IsThreadedLoad = yes", "MovieVolume = 70.000000", "MusicVolume = 70.000000", resL,
                "SFXVolume = 70.000000", "ScrollFactor = 50", "StaticGameLOD = UltraHigh", "UnitDecals = yes", "UseEAX3 = yes",
                "VoiceVolume = 70.000000", "" }), Encoding.ASCII);
        }
        else PonerResolucion(opt, tam);
        AcomodarCarga(carpeta, tam);
        PonerLauncher(j, carpeta, baseDir, acc);
    }

    void PonerLauncher(Juego j, string carpeta, string baseDir, bool acc)
    {
        // Launcher en <base>\Coleccion (para jugar, cambiar mejoras y desinstalar sin la ISO).
        string dirCol = Path.Combine(baseDir, "Coleccion");
        string exeCol = Path.Combine(dirCol, "Coleccion BFME.exe");
        if (!string.Equals(raiz.TrimEnd('\\'), dirCol, StringComparison.OrdinalIgnoreCase))
        {
            Directory.CreateDirectory(dirCol);
            var cp = new Copiador { Aviso = Avisar };
            cp.Total = Tamanio(Path.Combine(DirMejoras, j.Id)) + new FileInfo(Application.ExecutablePath).Length;
            cp.Copiar(Application.ExecutablePath, exeCol, "Launcher");
            if (File.Exists(Path.Combine(raiz, "LEEME.txt"))) cp.Copiar(Path.Combine(raiz, "LEEME.txt"), Path.Combine(dirCol, "LEEME.txt"), "Launcher");
            string od = Path.Combine(raiz, "Datos");
            if (Directory.Exists(od))
                foreach (string f in Directory.GetFiles(od, "*", SearchOption.AllDirectories))
                    cp.Copiar(f, Path.Combine(dirCol, "Datos", f.Substring(od.Length + 1)), "Launcher");
            string om = Path.Combine(DirMejoras, j.Id);
            if (Directory.Exists(om))
                foreach (string f in Directory.GetFiles(om, "*", SearchOption.AllDirectories))
                    cp.Copiar(f, Path.Combine(dirCol, "Mejoras", j.Id, f.Substring(om.Length + 1)), T("Guardando mejoras para el launcher"));
        }
        else exeCol = Application.ExecutablePath;

        // Accesos.
        string exe = j.Id == "AotR" || PorArchivos(j) ? exeCol : Path.Combine(carpeta, j.Exe);  // AotR se juega desde aca (ver Jugar)
        string orden = PorArchivos(j) ? "/jugar " + j.Id : "", ico = PorArchivos(j) ? Path.Combine(carpeta, j.Exe) : exe;  // cada uno con su idioma
        try
        {
            Sistema.Acceso(Path.Combine(Sistema.MenuInicio(), j.Nombre + ".lnk"), exe, carpeta, j.Nombre + " (" + j.Parche + ")", ico, orden);
            Sistema.Acceso(Path.Combine(Sistema.MenuInicio(), "Colección BFME (launcher).lnk"), exeCol, Path.GetDirectoryName(exeCol), Datos.NombreColeccion, exeCol);
            // Los accesos viejos "(mejorado)" (jugar_mejorado.ps1 con las carpetas del All in One) se reemplazan por estos.
            BorrarSiHay(Path.Combine(Sistema.Escritorio(), j.Nombre + " (mejorado).lnk"));
            if (acc)
            {
                Sistema.Acceso(Path.Combine(Sistema.Escritorio(), j.Nombre + ".lnk"), exe, carpeta, j.Nombre + " (" + j.Parche + ")", ico, orden);
                Sistema.Acceso(Path.Combine(Sistema.Escritorio(), "Colección BFME.lnk"), exeCol, Path.GetDirectoryName(exeCol), Datos.NombreColeccion, exeCol);
            }
        }
        catch { }

        // Entrada en "Aplicaciones instaladas" (abre el launcher).
        using (RegistryKey k = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Default).CreateSubKey(Datos.Desinstalar))
        {
            k.SetValue("DisplayName", Datos.NombreColeccion);
            k.SetValue("DisplayIcon", exeCol);
            k.SetValue("UninstallString", "\"" + exeCol + "\"");
            k.SetValue("InstallLocation", baseDir);
            k.SetValue("Publisher", "Colección BFME (uso personal)");
            k.SetValue("NoModify", 1, RegistryValueKind.DWord);
            k.SetValue("NoRepair", 1, RegistryValueKind.DWord);
        }
    }

    void SoloMejoras()
    {
        Juego j = actual;
        string carpeta = Sistema.Carpeta(j);
        if (carpeta == null) return;
        var elegidas = Elegidas();
        int fpsN = FpsElegidos();
        Size tam = TamanioElegido();
        EnHilo(T("Aplicar mejoras"), delegate
        {
            var cp = new Copiador { Aviso = Avisar };
            foreach (string m in elegidas) cp.Total += Tamanio(Path.Combine(DirMejoras, j.Id, m));
            AplicarMejoras(j, carpeta, elegidas, fpsN, cp, false);
            AcomodarCarga(carpeta, tam);
            if (!Sistema.EsPropia(j))
                using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveNuestra + "\\" + j.Id)) k.SetValue("SoloMejoras", carpeta);
            Avisar(T("Mejoras de ") + j.Ver + T(" aplicadas: ") + (elegidas.Count == 0 ? T("ninguna") : string.Join(", ", elegidas)) + ".", 1, 1);
        });
    }

    // ------------------------------------------------------------------ pantalla
    // "Automatica" = la resolucion del monitor en ese momento; las demas, solo las que el monitor acepta.
    [System.Runtime.InteropServices.DllImport("user32.dll")]
    static extern bool EnumDisplaySettingsA(string d, int n, byte[] m);

    static List<string> ModosPantalla()
    {
        var hay = new HashSet<string>();
        var b = new byte[156]; b[36] = 156;  // DEVMODEA: dmSize en 36, ancho en 108, alto en 112
        for (int n = 0; n < 5000 && EnumDisplaySettingsA(null, n, b); n++) hay.Add(BitConverter.ToInt32(b, 108) + "x" + BitConverter.ToInt32(b, 112));
        Rectangle p = Screen.PrimaryScreen.Bounds;
        var l = new List<string> { T("Automática (") + p.Width + "x" + p.Height + ")" };
        foreach (string m in new[] { "16:9  1920x1080", "16:9  2560x1440", "16:9  3840x2160", "21:9  2560x1080", "21:9  3440x1440", "21:9  3840x1600", "32:9  3840x1080", "32:9  5120x1440" })
            if (hay.Contains(m.Substring(6))) l.Add(m);
        return l;
    }

    Size TamanioElegido()
    {
        if (pantalla.SelectedIndex <= 0) return Screen.PrimaryScreen.Bounds.Size;
        string[] v = pantalla.SelectedItem.ToString().Substring(6).Split('x');
        return new Size(int.Parse(v[0]), int.Parse(v[1]));
    }

    void CambiarPantalla()
    {
        string v = pantalla.SelectedIndex <= 0 ? "auto" : pantalla.SelectedItem.ToString().Substring(6);
        try
        {
            using (RegistryKey k = Registry.CurrentUser.CreateSubKey(ClaveUsuario)) k.SetValue("Pantalla", v);
            foreach (Juego j in Datos.Juegos) AplicarPantalla(j);
            Size t = TamanioElegido();
            lEstado.Text = T("Pantalla en ") + t.Width + "x" + t.Height + T(": vale desde la próxima vez que abras un juego.");
        }
        catch (Exception ex) { MessageBox.Show(this, T("No se pudo cambiar la pantalla: ") + ex.Message, Text); }
    }

    void AplicarPantalla(Juego j)
    {
        string c = Sistema.Carpeta(j);
        string opt = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), j.Leaf, "Options.ini");
        if (c == null) return;
        try { if (File.Exists(opt)) PonerResolucion(opt, TamanioElegido()); AcomodarCarga(c, TamanioElegido()); } catch { }
    }

    public static void PonerResolucion(string opt, Size t)
    {
        string r = "Resolution = " + t.Width + " " + t.Height;
        var l = File.ReadAllLines(opt, Encoding.Default).ToList();
        int i = l.FindIndex(x => x.TrimStart().StartsWith("Resolution", StringComparison.OrdinalIgnoreCase));
        if (i >= 0 && l[i].Trim() == r) return;
        if (i >= 0) l[i] = r; else l.Add(r);
        File.WriteAllLines(opt, l.ToArray(), Encoding.Default);
    }

    // Las pantallas de carga 21x9 se verian apretadas en un monitor 16:9: ahi se dejan apagadas (otro nombre) y el juego
    // usa las suyas.
    const string Apagado = ".apagado";
    public static void AcomodarCarga(string carpeta, Size t)
    {
        bool ancha = t.Width > t.Height * 2;
        foreach (string f in Directory.GetFiles(carpeta, "*bfme_carga_21x9.big*"))
        {
            if (!ancha && f.EndsWith(".big")) { BorrarSiHay(f + Apagado); File.Move(f, f + Apagado); }
            if (ancha && f.EndsWith(Apagado))
            {
                string o = f.Substring(0, f.Length - Apagado.Length);
                if (File.Exists(o)) BorrarSiHay(f); else File.Move(f, o);
            }
        }
    }

    public void JugarDirecto(string id) { Elegir(Datos.Buscar(id)); Jugar(); }

    void Jugar()
    {
        string c = Sistema.Carpeta(actual);
        if (c == null) return;
        AplicarPantalla(actual);
        try { IdiomaAlJugar(actual); }
        catch (Exception ex) { MessageBox.Show(this, T("El cambio de idioma") + T(" no terminó:\n\n") + ex.Message, Text); }
        var psi = new ProcessStartInfo(Path.Combine(c, actual.Exe)) { WorkingDirectory = c, UseShellExecute = true };
        if (actual.Id == "AotR")
        {
            // El launcher del mod borra rotwk\d3d9.dll al abrirse (cree que es DXVK): se abre el juego directo, con su misma orden.
            string r = ReponerAotr(c, FpsElegidos());
            if (r != null) lEstado.Text = r;
            string m = Datos.Motor(actual, c);
            try { CompatAotr(c, true); } catch { }
            psi = new ProcessStartInfo(Path.Combine(m, "lotrbfme2ep1.exe"), "-mod \"" + Path.Combine(c, "aotr") + "\"") { WorkingDirectory = m, UseShellExecute = true };
        }
        try { Process.Start(psi); }
        catch (Exception ex) { MessageBox.Show(this, T("No se pudo abrir el juego: ") + ex.Message, Text); }
    }

    // Las actualizaciones del mod pisan los textos y pueden borrar archivos que no son suyos: si falta algo, se pone de nuevo.
    string ReponerAotr(string c, int fpsN)
    {
        try
        {
            var inst = Sistema.LeerManifiesto(c);
            if (inst.Count == 0) return null;
            if (inst.Values.All(l => l.All(a => File.Exists(Path.Combine(c, a)))) && !TextosAotr.Pisados(c)) return null;
            AplicarMejoras(Datos.Buscar("AotR"), c, inst.Keys.ToList(), fpsN, new Copiador { Aviso = delegate { } }, false);
            return T("Las mejoras de Age of the Ring se pusieron de nuevo.");
        }
        catch (Exception ex) { return T("No se pudieron reponer las mejoras: ") + ex.Message; }
    }

    // Version publicada por el mod (la misma consulta que hace su launcher), una vez por sesion y sin frenar la ventana.
    // Solo lee un numero de version: no baja ni ejecuta nada.
    void ConsultarAotr()
    {
        if (consultando || versionAotr != null || capturando) return;
        consultando = true;
        System.Threading.ThreadPool.QueueUserWorkItem(delegate
        {
            string v = null;
            try
            {
                System.Net.ServicePointManager.SecurityProtocol |= (System.Net.SecurityProtocolType)3072; // TLS 1.2
                using (var w = new System.Net.WebClient())
                {
                    Match m = Regex.Match(w.DownloadString("https://vps.ageofthering.net/launcher-api/version/current"), "\"game_version\"\\s*:\\s*\"([0-9A-Za-z.]{1,16})\"");
                    if (m.Success) v = m.Groups[1].Value;
                }
            }
            catch { }
            if (v == null) return; // sin internet: se juega igual
            try { BeginInvoke((Action)delegate { versionAotr = v; if (actual.Id == "AotR" && !ocupado) Refrescar(); }); } catch { }
        });
    }

    void LauncherMod()
    {
        Juego j = Datos.Buscar("AotR");
        string c = Sistema.Carpeta(j);
        if (c == null) return;
        int fpsN = FpsElegidos();
        EnHilo(T("El launcher del mod"), delegate
        {
            Avisar(T("Launcher de Age of the Ring abierto. Cuando termines, cerralo: las mejoras se ponen de nuevo solas."), 0, 1);
            Process.Start(new ProcessStartInfo(Path.Combine(c, j.Exe)) { WorkingDirectory = c, UseShellExecute = true });
            // su propia actualizacion lo cierra y lo reinstala: se espera a que no haya ninguno por 8 segundos
            for (int libre = 0; libre < 8; libre++)
            {
                System.Threading.Thread.Sleep(1000);
                if (Process.GetProcessesByName("AotR_Launcher").Length > 0) libre = -1;
            }
            Avisar(ReponerAotr(c, fpsN) ?? T("Listo."), 1, 1);
        });
    }

    void Configurar()
    {
        string c = Sistema.Carpeta(actual);
        if (c == null) return;
        string ini = Path.Combine(Datos.Motor(actual, c), "bfme_fix.ini");
        if (File.Exists(ini)) Process.Start("notepad.exe", "\"" + ini + "\"");
    }

    void Desinstalar()
    {
        Juego j = actual;
        string carpeta = Sistema.Carpeta(j);
        if (carpeta == null) return;
        if (j.Instalador != null)
        {
            string un = Path.Combine(carpeta, "unins000.exe");
            if (!File.Exists(un)) { MessageBox.Show(this, T("No encuentro el desinstalador de ") + j.Ver + T(". Se puede quitar desde Aplicaciones instaladas de Windows."), Text); return; }
            EnHilo(T("La desinstalación"), delegate
            {
                Avisar(T("Seguí los pasos del desinstalador de ") + j.Ver + "...", 0, 1);
                using (Process p = Process.Start(new ProcessStartInfo(un) { WorkingDirectory = Path.GetTempPath(), UseShellExecute = true })) if (p != null) p.WaitForExit();
                if (Sistema.Carpeta(j) != null) { Avisar(j.Ver + T(" sigue instalado."), 0, 1); return; }
                // el desinstalador del mod no conoce lo que agregamos nosotros
                foreach (string a in Sistema.LeerManifiesto(carpeta).Values.SelectMany(x => x)) BorrarSiHay(Path.Combine(carpeta, a));
                foreach (string a in new[] { Datos.Manifiesto, @"rotwk\bfme_fix.log", @"rotwk\SAGEUnlocked.log" }) BorrarSiHay(Path.Combine(carpeta, a));
                try { CompatAotr(carpeta, false); } catch { }
                BorrarSiHay(Path.Combine(Sistema.MenuInicio(), j.Nombre + ".lnk"));
                BorrarSiHay(Path.Combine(Sistema.Escritorio(), j.Nombre + ".lnk"));
                Avisar(j.Ver + T(" desinstalado."), 1, 1);
            });
            return;
        }
        bool propia = Sistema.EsPropia(j);
        string aviso = propia
            ? T("Se borra ") + carpeta + T(" con todo lo que tiene, sus claves de registro y sus accesos.\n\nLas partidas guardadas, mapas y opciones (") +
              Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ApplicationData), j.Leaf) + T(") quedan.")
            : T("Esta instalación no la hizo la colección: solo se le sacan las mejoras. El juego queda instalado.");
        foreach (Juego o in Datos.Juegos)
            if (o.Requiere == j.Id && Sistema.Carpeta(o) != null)
                aviso += T("\n\nOJO: ") + o.Ver + T(" usa los archivos de este juego y va a dejar de andar.");
        if (MessageBox.Show(this, aviso + T("\n\n¿Desinstalar ") + j.Ver + "?", Text, MessageBoxButtons.YesNo, MessageBoxIcon.Warning) != DialogResult.Yes) return;

        EnHilo(T("La desinstalación"), delegate
        {
            if (!propia)
            {
                AplicarMejoras(j, carpeta, new List<string>(), 60, new Copiador { Aviso = Avisar }, false);
                BorrarSiHay(Path.Combine(carpeta, Datos.Manifiesto));
                using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveNuestra)) k.DeleteSubKeyTree(j.Id, false);
                Avisar(T("Mejoras quitadas de ") + j.Ver + ".", 1, 1);
                return;
            }
            Avisar(T("Borrando ") + carpeta + "...", 0, 1);
            Sistema.BorrarCarpeta(carpeta);
            using (RegistryKey k = Sistema.Reg32(true, @"SOFTWARE\Electronic Arts\" + j.ClaveEA.Split('\\')[0]))
                k.DeleteSubKeyTree(j.ClaveEA.Split('\\')[1], false);
            using (RegistryKey k = Sistema.Reg32(true, AppPaths)) k.DeleteSubKeyTree(j.Exe, false);
            using (RegistryKey k = Sistema.Reg32(true, Datos.ClaveNuestra)) k.DeleteSubKeyTree(j.Id, false);
            using (RegistryKey k = Registry.CurrentUser.CreateSubKey(@"Software\Microsoft\Windows NT\CurrentVersion\AppCompatFlags\Layers"))
                foreach (string f in new[] { j.Exe, "game.dat" }) k.DeleteValue(Path.Combine(carpeta, f), false);
            foreach (string f in j.Firewall) Sistema.Netsh("advfirewall firewall delete rule name=\"Coleccion BFME - " + j.Id + " (" + f + ")\"");
            BorrarSiHay(Path.Combine(Sistema.MenuInicio(), j.Nombre + ".lnk"));
            BorrarSiHay(Path.Combine(Sistema.Escritorio(), j.Nombre + ".lnk"));

            bool queda = Datos.Juegos.Any(o => o != j && Sistema.EsPropia(o));
            if (!queda)
            {
                BorrarSiHay(Path.Combine(Sistema.Escritorio(), "Colección BFME.lnk"));
                try { Sistema.BorrarCarpeta(Sistema.MenuInicio()); } catch { }
                try { RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Default).DeleteSubKeyTree(Datos.Desinstalar, false); } catch { }
            }
            Avisar(j.Ver + T(" desinstalado.") + (queda ? "" : T(" No quedan juegos de la colección: la carpeta del launcher se puede borrar a mano.")), 1, 1);
        });
    }
}

// Dibujos del estilo: marcos con volutas, filetes, el Anillo y la forma de los botones (esquinas mordidas).
static class Adorno
{
    public static float K = 1f;

    public static System.Drawing.Drawing2D.GraphicsPath Placa(RectangleF r, float c)
    {
        var p = new System.Drawing.Drawing2D.GraphicsPath();
        p.AddArc(r.X - c, r.Y - c, 2 * c, 2 * c, 90, -90);
        p.AddArc(r.Right - c, r.Y - c, 2 * c, 2 * c, 180, -90);
        p.AddArc(r.Right - c, r.Bottom - c, 2 * c, 2 * c, 270, -90);
        p.AddArc(r.X - c, r.Bottom - c, 2 * c, 2 * c, 0, -90);
        p.CloseFigure();
        return p;
    }

    // oro (o el metal del juego elegido) con brillo arriba y al medio
    public static System.Drawing.Drawing2D.LinearGradientBrush Metal(RectangleF r, int a)
    {
        r.Inflate(2, 2);
        var b = new System.Drawing.Drawing2D.LinearGradientBrush(r, Color.White, Color.Black, 90f);
        b.InterpolationColors = new System.Drawing.Drawing2D.ColorBlend {
            Colors = new[] { Color.FromArgb(a, Tema.Claro), Color.FromArgb(a, Tema.Oscuro), Color.FromArgb(a, Tema.Acento), Color.FromArgb(a, Tema.Oscuro), Color.FromArgb(a, Tema.Acento) },
            Positions = new[] { 0f, 0.35f, 0.55f, 0.8f, 1f } };
        return b;
    }

    public static void Rombo(Graphics g, Brush b, float x, float y, float s)
    {
        g.FillPolygon(b, new[] { new PointF(x, y - s), new PointF(x + s, y), new PointF(x, y + s), new PointF(x - s, y) });
    }

    public static void Marco(Graphics g, Rectangle r, float k, float esquina)
    {
        if (r.Width < 60 * k || r.Height < 60 * k) return;
        float e = 3f * k, n = 8f * k;
        using (var p = new Pen(Color.FromArgb(230, 0, 0, 0), e + 3 * k)) g.DrawRectangle(p, r.X, r.Y, r.Width, r.Height);
        using (var b = Metal(r, 255)) using (var p = new Pen(b, e)) g.DrawRectangle(p, r.X, r.Y, r.Width, r.Height);
        using (var p = new Pen(Color.FromArgb(150, Tema.Claro), Math.Max(1f, k * 0.8f))) g.DrawRectangle(p, r.X - e / 4, r.Y - e / 4, r.Width, r.Height);
        using (var p = new Pen(Tema.A(95), Math.Max(1f, k))) g.DrawRectangle(p, r.X + n, r.Y + n, r.Width - 2 * n, r.Height - 2 * n);
        foreach (int sx in new[] { 1, -1 }) foreach (int sy in new[] { 1, -1 })
        {
            var st = g.Save();
            g.TranslateTransform(sx > 0 ? r.X : r.Right, sy > 0 ? r.Y : r.Bottom);
            g.ScaleTransform(sx * k, sy * k);
            Esquina(g, esquina);
            g.Restore(st);
        }
    }

    // Hoja y dos volutas que salen de la esquina (hacia +x, +y).
    static void Esquina(Graphics g, float t)
    {
        var st = g.Save();
        g.ScaleTransform(t, t);
        if (t > 0.9f)
        using (var p = new System.Drawing.Drawing2D.GraphicsPath())
        {
            p.AddBezier(2, 2, 16, 4, 34, 4, 44, 10); p.StartFigure();
            p.AddBezier(44, 10, 52, 16, 44, 25, 37, 20); p.StartFigure();
            p.AddBezier(37, 20, 33, 16, 38, 13, 41, 16); p.StartFigure();
            p.AddBezier(2, 2, 4, 16, 4, 34, 10, 44); p.StartFigure();
            p.AddBezier(10, 44, 16, 52, 25, 44, 20, 37); p.StartFigure();
            p.AddBezier(20, 37, 16, 33, 13, 38, 16, 41);
            using (var n = new Pen(Color.FromArgb(220, 0, 0, 0), 5.5f)) g.DrawPath(n, p);
            using (var b = new Pen(Tema.Acento, 2.8f)) g.DrawPath(b, p);
            using (var c = new Pen(Color.FromArgb(190, Tema.Claro), 1f)) g.DrawPath(c, p);
        }
        using (var h = new System.Drawing.Drawing2D.GraphicsPath())
        {
            h.AddBezier(3, 3, 18, 8, 25, 16, 27, 27); h.AddBezier(27, 27, 16, 25, 8, 18, 3, 3); h.CloseFigure();
            using (var b = new SolidBrush(Tema.Acento)) g.FillPath(b, h);
            using (var n = new Pen(Color.FromArgb(200, 20, 10, 4), 1.2f)) { g.DrawPath(n, h); g.DrawLine(n, 4, 4, 23, 23); }
        }
        g.Restore(st);
        using (var b = new SolidBrush(Color.FromArgb(230, 0, 0, 0))) Rombo(g, b, 0, 0, 10);
        using (var b = new SolidBrush(Tema.Acento)) Rombo(g, b, 0, 0, 8);
        using (var b = new SolidBrush(Color.FromArgb(255, 248, 222))) Rombo(g, b, -1, -1, 3.2f);
    }

    // Linea que se apaga en las puntas, con rombos al medio.
    public static void Filete(Graphics g, float x, float y, float w, float k)
    {
        Color o = Tema.A(230), t = Tema.A(0);
        float e = Math.Max(1f, 1.5f * k), m = w / 2;
        using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x - 1, y, m + 2, e), t, o, 0f)) g.FillRectangle(b, x, y, m, e);
        using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x + m - 1, y, m + 2, e), o, t, 0f)) g.FillRectangle(b, x + m, y, m, e);
        using (var b = new SolidBrush(Tema.Claro)) { Rombo(g, b, x + m, y + e / 2, 5 * k); Rombo(g, b, x + m - 12 * k, y + e / 2, 2.5f * k); Rombo(g, b, x + m + 12 * k, y + e / 2, 2.5f * k); }
    }

    // El Anillo Unico, siempre dorado, con su resplandor.
    public static void Anillo(Graphics g, RectangleF r, float k)
    {
        float e = r.Height * 0.21f;
        for (int i = 5; i > 0; i--) using (var p = new Pen(Color.FromArgb(16, 255, 150, 40), e + i * 3.4f * k)) g.DrawEllipse(p, r);
        using (var p = new Pen(Color.FromArgb(255, 70, 38, 6), e + 2 * k)) g.DrawEllipse(p, r);
        var rb = RectangleF.Inflate(r, e, e);
        using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(rb, Color.White, Color.Black, 60f))
        {
            b.InterpolationColors = new System.Drawing.Drawing2D.ColorBlend {
                Colors = new[] { Color.FromArgb(255, 238, 160), Color.FromArgb(226, 160, 46), Color.FromArgb(132, 78, 14), Color.FromArgb(236, 176, 62), Color.FromArgb(255, 226, 138) },
                Positions = new[] { 0f, 0.28f, 0.55f, 0.8f, 1f } };
            using (var p = new Pen(b, e)) g.DrawEllipse(p, r);
        }
        var ri = RectangleF.Inflate(r, e * 0.2f, e * 0.2f);
        using (var p = new Pen(Color.FromArgb(210, 255, 250, 220), Math.Max(1f, e * 0.16f))) g.DrawArc(p, ri, 195, 80);
        using (var p = new Pen(Color.FromArgb(150, 255, 96, 20), Math.Max(1f, e * 0.2f)) { DashPattern = new[] { 1.4f, 0.8f, 0.6f, 0.9f } }) g.DrawArc(p, r, 20, 140);  // la inscripcion al rojo
    }
}

// Titulo con la letra del juego, sombra y (si lleva) una linea que se apaga hacia la derecha.
class TituloOro : Control
{
    public float Px; public bool Filete;
    public TituloOro()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true);
        SetStyle(ControlStyles.Selectable, false);
        BackColor = Color.Transparent;
    }
    protected override void OnPaint(PaintEventArgs e)
    {
        Graphics g = e.Graphics; float k = Adorno.K;
        g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        g.TextRenderingHint = TextRenderingHint.AntiAlias;
        float px = Px * k;
        using (Font p = Tema.Letra(px)) px *= Math.Min(1f, (Width - 2) / g.MeasureString(Text, p).Width);
        using (Font f = Tema.Letra(px))
        {
            SizeF m = g.MeasureString(Text, f);
            float y = (Height - m.Height) / 2;
            using (var b = new SolidBrush(Color.FromArgb(220, 0, 0, 0))) g.DrawString(Text, f, b, 1.5f * k, y + 1.5f * k);
            using (var b = new SolidBrush(Tema.Claro)) g.DrawString(Text, f, b, 0, y);
            float x = m.Width + 8 * k, w = Width - x;
            if (!Filete || w < 30) return;
            using (var b = new SolidBrush(Tema.Acento)) Adorno.Rombo(g, b, x, Height / 2f, 4 * k);
            using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(new RectangleF(x - 4, 0, w + 12, Height), Tema.A(210), Tema.A(0), 0f)) g.FillRectangle(b, x, Height / 2f - k * 0.7f, w, 1.4f * k);
        }
    }
}

// Casilla con marco de metal y una gema del color del juego.
class CasillaOro : CheckBox
{
    public bool SinCasilla, EnLista, Elegida;  // en la lista de mejoras: el cuadrito tilda, el nombre solo muestra la explicacion
    public Action AlElegir;
    protected override void OnClick(EventArgs e)
    {
        var m = e as MouseEventArgs;
        AutoCheck = !EnLista || !SinCasilla && (m == null || m.X < 32 * Adorno.K);
        base.OnClick(e);
        if (AlElegir != null) AlElegir();
    }
    bool sobre;
    public CasillaOro()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent; AutoSize = false;
    }
    protected override void OnMouseEnter(EventArgs e) { sobre = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { sobre = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnPaint(PaintEventArgs e)
    {
        OnPaintBackground(e);
        Graphics g = e.Graphics; float k = Adorno.K, s = 19 * k, y = (Height - s) / 2;
        g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        if (EnLista && (Elegida || sobre))
        {
            using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(0, 0, Width + 1, Height), Tema.A(Elegida ? 88 : 36), Tema.A(0), 0f)) g.FillRectangle(b, 0, 1, Width, Height - 2);
            if (Elegida) using (var b = new SolidBrush(Tema.Claro)) g.FillRectangle(b, 0, 1, 2.5f * k, Height - 2);
        }
        var r = new RectangleF((EnLista ? 9f : 1.5f) * k, y, s, s);
        if (SinCasilla) using (var b = new SolidBrush(Tema.Acento)) Adorno.Rombo(g, b, r.X + s / 2, r.Y + s / 2, 4 * k);
        else using (var p = Adorno.Placa(r, 4 * k))
        {
            using (var b = new SolidBrush(Color.FromArgb(16, 11, 8))) g.FillPath(b, p);
            using (var b = Adorno.Metal(r, Enabled ? 255 : 110)) using (var l = new Pen(b, 2 * k)) g.DrawPath(l, p);
        }
        float cx = r.X + s / 2, cy = r.Y + s / 2;
        if (SinCasilla) { }
        else if (Checked)
        {
            using (var b = new SolidBrush(Color.FromArgb(Enabled ? 255 : 110, Tema.Acento))) Adorno.Rombo(g, b, cx, cy, 7 * k);
            using (var b = new SolidBrush(Color.FromArgb(Enabled ? 255 : 110, Tema.Claro))) Adorno.Rombo(g, b, cx - k, cy - 1.4f * k, 3.6f * k);
        }
        else if (sobre) using (var b = new SolidBrush(Tema.A(80))) Adorno.Rombo(g, b, cx, cy, 6 * k);
        int xt = (int)((EnLista ? 37 : 28) * k); var rt = new Rectangle(xt, 0, Width - xt, Height);
        TextRenderer.DrawText(g, Text, Font, rt, !Enabled ? Color.FromArgb(120, 112, 100) : sobre || Focused || Elegida ? Tema.Claro : ForeColor, TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPadding);
    }
}

class PanelSuave : FlowLayoutPanel { public PanelSuave() { DoubleBuffered = true; } }

// Lista desplegable oscura con los colores del juego (la de Windows pinta la flecha y a veces el fondo en blanco).
class ComboOro : ComboBox
{
    public ComboOro() { DrawMode = DrawMode.OwnerDrawFixed; ItemHeight = 25; }
    static readonly Color Base = Color.FromArgb(20, 16, 13);
    protected override void OnDrawItem(DrawItemEventArgs e)
    {
        if (e.Index < 0) return;
        bool s = (e.State & DrawItemState.Selected) != 0;
        using (var b = new SolidBrush(Base)) e.Graphics.FillRectangle(b, e.Bounds);
        if (s) using (var b = new SolidBrush(Tema.A(90))) e.Graphics.FillRectangle(b, e.Bounds);
        TextRenderer.DrawText(e.Graphics, Items[e.Index].ToString(), Font, e.Bounds, ForeColor, TextFormatFlags.VerticalCenter | TextFormatFlags.Left);
    }
    void Pintar(Graphics g)
    {
        float k = Adorno.K; int f = (int)(30 * k);
        var r = new Rectangle(0, 0, Width, Height);
        using (var b = new SolidBrush(Base)) g.FillRectangle(b, r);
        Color c = Enabled ? ForeColor : Color.FromArgb(110, 100, 90);
        TextRenderer.DrawText(g, Text, Font, new Rectangle((int)(6 * k), 0, Width - f - (int)(6 * k), Height), c, TextFormatFlags.VerticalCenter | TextFormatFlags.Left | TextFormatFlags.EndEllipsis | TextFormatFlags.NoPadding);
        float l = Math.Max(1f, 1.6f * k);
        using (var b = Adorno.Metal(r, Enabled ? 255 : 110)) using (var p = new Pen(b, l)) g.DrawRectangle(p, l / 2, l / 2, Width - l, Height - l);
        using (var p = new Pen(Tema.A(110))) g.DrawLine(p, Width - f, 5 * k, Width - f, Height - 5 * k);
        g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        using (var b = new SolidBrush(Enabled ? Tema.Claro : Tema.A(90))) Adorno.Rombo(g, b, Width - f / 2f, Height / 2f, 5.5f * k);
    }
    protected override void WndProc(ref Message m)
    {
        base.WndProc(ref m);
        if (m.Msg == 0x0F) using (Graphics g = Graphics.FromHwnd(Handle)) Pintar(g);
        else if ((m.Msg == 0x317 || m.Msg == 0x318) && m.WParam != IntPtr.Zero) using (Graphics g = Graphics.FromHdc(m.WParam)) Pintar(g);
    }
}

// Boton con forma de placa y marco de metal. Fuerte = Jugar; los de la izquierda llevan la imagen del juego y dos lineas.
class BotonOro : Button
{
    public bool Fuerte, Elegido, Izquierda;
    public string Linea2;
    public Image Mini;
    bool sobre, apretado;

    public BotonOro()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
        FlatStyle = FlatStyle.Flat;
        FlatAppearance.BorderSize = 0;
    }

    protected override void OnMouseEnter(EventArgs e) { sobre = true; Invalidate(); base.OnMouseEnter(e); }
    protected override void OnMouseLeave(EventArgs e) { sobre = false; Invalidate(); base.OnMouseLeave(e); }
    protected override void OnMouseDown(MouseEventArgs e) { apretado = true; Invalidate(); base.OnMouseDown(e); }
    protected override void OnMouseUp(MouseEventArgs e) { apretado = false; Invalidate(); base.OnMouseUp(e); }
    protected override void OnEnabledChanged(EventArgs e) { Invalidate(); base.OnEnabledChanged(e); }

    protected override void OnPaint(PaintEventArgs e)
    {
        base.OnPaintBackground(e);
        Graphics g = e.Graphics; float k = Adorno.K;
        g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias;
        g.TextRenderingHint = TextRenderingHint.AntiAlias;
        bool vivo = Enabled && (sobre || Focused && !Izquierda), chico = Width < 70 * k;
        float borde = (Fuerte ? 7 : 2) * k, c = (Fuerte ? 13 : chico ? 5 : 9) * k;
        var r = new RectangleF(borde, borde, Width - 2 * borde - 1, Height - 2 * borde - 1);
        int a = Enabled ? 255 : 100;
        using (var p = Adorno.Placa(r, c))
        {
            if (Fuerte && Enabled)
                for (int i = 4; i > 0; i--) using (var l = new Pen(Color.FromArgb(sobre ? 42 : 24, Tema.Claro), i * 3.2f * k)) g.DrawPath(l, p);
            Color c1 = Fuerte ? (vivo ? Tema.Claro : Tema.Acento) : Elegido || vivo ? Mezcla(Tema.Elegido, Tema.Acento, 0.28f) : Mezcla(Tema.Negro, Tema.Elegido, 0.85f);
            Color c2 = Fuerte ? Tema.Oscuro : Elegido || vivo ? Tema.Elegido : Tema.Negro;
            if (apretado) { Color t = c1; c1 = c2; c2 = t; }
            using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(RectangleF.Inflate(r, 2, 2), Color.FromArgb(Enabled ? 245 : Fuerte ? 110 : 190, c1), Color.FromArgb(Enabled ? 245 : Fuerte ? 110 : 190, c2), 90f)) g.FillPath(b, p);
            if (Mini != null)
            {
                var st = g.Save();
                g.SetClip(p);
                g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBilinear;
                g.DrawImage(Mini, r);
                using (var b = new System.Drawing.Drawing2D.LinearGradientBrush(RectangleF.Inflate(r, 2, 2), Color.FromArgb(Elegido ? 205 : 232, 8, 5, 3), Color.FromArgb(Elegido ? 70 : sobre ? 100 : 165, 8, 5, 3), 0f)) g.FillRectangle(b, r);
                g.Restore(st);
            }
            using (var l = new Pen(Color.FromArgb(a * 220 / 255, 0, 0, 0), 4.2f * k)) if (!Fuerte) g.DrawPath(l, p);
            using (var b = Elegido || vivo || Fuerte ? (Brush)new SolidBrush(Color.FromArgb(a, Tema.Claro)) : Adorno.Metal(r, a)) using (var l = new Pen(b, (Elegido || Fuerte ? 2.4f : 1.8f) * k)) g.DrawPath(l, p);
        }
        if (!chico)
        {
            using (var p = Adorno.Placa(RectangleF.Inflate(r, -4.5f * k, -4.5f * k), c * 0.8f)) using (var l = new Pen(Fuerte ? Color.FromArgb(a / 2, 60, 18, 4) : Tema.A(a * 90 / 255), Math.Max(1f, k))) g.DrawPath(l, p);
            if (!Izquierda)
                foreach (float x in new[] { r.X, r.Right })
                {
                    using (var b = new SolidBrush(Color.FromArgb(a, 20, 10, 5))) Adorno.Rombo(g, b, x, r.Y + r.Height / 2, (Fuerte ? 7f : 5f) * k * (borde < 5 * k ? 0.5f : 1f) + 1.5f * k);
                    using (var b = new SolidBrush(Color.FromArgb(a, Tema.Claro))) Adorno.Rombo(g, b, x, r.Y + r.Height / 2, (Fuerte ? 7f : 5f) * k * (borde < 5 * k ? 0.5f : 1f));
                }
        }

        Color tc = Fuerte ? Color.FromArgb(a, 255, 250, 236) : !Enabled ? Color.FromArgb(128, 118, 104) : Elegido || vivo ? Tema.Claro : Color.FromArgb(240, 230, 208);
        if (Izquierda)
        {
            float x = r.X + 15 * k, w = r.Width - (Elegido ? 62 : 24) * k;
            // los nombres largos van en dos renglones
            string t = Text.Replace(" por la ", " por\nla ").Replace("Battle for Middle", "Battle for\nMiddle").Replace("of the Witch", "of the\nWitch");
            bool dos = t != Text;
            float px = (dos ? 18f : 21f) * k;
            using (Font q = Tema.Letra(px)) px *= Math.Min(1f, w / g.MeasureString(t, q).Width);
            using (var f = Tema.Letra(px)) using (var ch = new Font("Palatino Linotype", 13.5f * k, FontStyle.Regular, GraphicsUnit.Pixel))
            {
                SizeF m = g.MeasureString(t, f), n = g.MeasureString(Linea2, ch);
                float y = r.Y + (r.Height - m.Height - n.Height * 0.7f) / 2 + 1.5f * k;
                Escribir(g, t, f, tc, x, y, k);
                Escribir(g, Linea2 ?? "", ch, Color.FromArgb(206, 194, 170), x + k, y + m.Height - n.Height * (dos ? 0.3f : 0.15f), k);
            }
            if (Elegido) Adorno.Anillo(g, new RectangleF(r.Right - 42 * k, r.Y + r.Height / 2 - 11 * k, 27 * k, 22 * k), k * 0.45f);
        }
        else
        {
            float px = (Fuerte ? 32 : 18) * k;
            using (Font q = chico ? Font : Tema.Letra(px)) if (!chico) px *= Math.Min(1f, (r.Width - 22 * k) / g.MeasureString(Text, q).Width);
            using (var f = chico ? new Font("Palatino Linotype", 18 * k, FontStyle.Bold, GraphicsUnit.Pixel) : Tema.Letra(px))
            {
                SizeF m = g.MeasureString(Text, f);
                Escribir(g, Text, f, tc, (Width - m.Width) / 2, (Height - m.Height) / 2 + (apretado ? k : 0), k);
            }
        }
    }

    static void Escribir(Graphics g, string t, Font f, Color c, float x, float y, float k)
    {
        using (var b = new SolidBrush(Color.FromArgb(c.A * 200 / 255, 0, 0, 0))) g.DrawString(t, f, b, x + 1.4f * k, y + 1.4f * k);
        using (var b = new SolidBrush(c)) g.DrawString(t, f, b, x, y);
    }
    static Color Mezcla(Color a, Color b, float t) { return Color.FromArgb((int)(a.R + (b.R - a.R) * t), (int)(a.G + (b.G - a.G) * t), (int)(a.B + (b.B - a.B) * t)); }
}

// Barra de avance dorada.
class BarraOro : Control
{
    int valor;
    public int Maximum = 1000;
    public int Value { get { return valor; } set { valor = value; Invalidate(); } }

    public BarraOro()
    {
        SetStyle(ControlStyles.UserPaint | ControlStyles.AllPaintingInWmPaint | ControlStyles.OptimizedDoubleBuffer | ControlStyles.SupportsTransparentBackColor, true);
        BackColor = Color.Transparent;
    }

    protected override void OnPaint(PaintEventArgs e)
    {
        var r = new Rectangle(0, 0, Width - 1, Height - 1);
        using (var sb = new SolidBrush(Color.FromArgb(200, 18, 14, 9))) e.Graphics.FillRectangle(sb, r);
        int w = Maximum > 0 ? (int)((long)(Width - 2) * valor / Maximum) : 0;
        if (w > 0)
            using (var lb = new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(1, 1, Width - 2, Height - 2),
                Tema.Oscuro, Tema.Claro, 0f))
                e.Graphics.FillRectangle(lb, 1, 1, w, Height - 2);
        using (var p = new Pen(Tema.A(150))) e.Graphics.DrawRectangle(p, r);
    }
}

// Textos de Age of the Ring en espanol. _coleccion_textos.tsv (ingles TAB espanol, lo arma herramientas/bfme/aotr_traducir.py)
// va en la carpeta del mod; con el se rehacen aotr\data\lotr.str y los map.str a partir de los del mod, que quedan guardados
// en _coleccion_ingles. Lo que no esta en la tabla (textos nuevos de una actualizacion) queda en ingles.
static class TextosAotr
{
    const string Marca = "// Coleccion BFME: textos en espanol", Tabla = "_coleccion_textos.tsv", Copia = "_coleccion_ingles";
    static readonly Encoding E = Encoding.GetEncoding(1252);

    static List<string> Archivos(string c)
    {
        var l = new List<string>();
        string a = Path.Combine(c, "aotr", "data", "lotr.str"), m = Path.Combine(c, "aotr", "maps");
        if (File.Exists(a)) l.Add(a);
        if (Directory.Exists(m)) l.AddRange(Directory.GetFiles(m, "map.str", SearchOption.AllDirectories));
        return l;
    }

    static bool Nuestro(string f) { using (var r = new StreamReader(f, E)) return (r.ReadLine() ?? "").StartsWith(Marca); }
    public static bool Pisados(string c) { return File.Exists(Path.Combine(c, Tabla)) && Archivos(c).Any(f => !Nuestro(f)); }

    // Con la tabla puesta, traduce; sin ella, devuelve los originales.
    public static void Aplicar(string c)
    {
        string tsv = Path.Combine(c, Tabla), copia = Path.Combine(c, Copia);
        Dictionary<string, string> t = null;
        if (File.Exists(tsv))
        {
            t = new Dictionary<string, string>();
            foreach (string l in File.ReadAllLines(tsv, Encoding.UTF8)) { int i = l.IndexOf('\t'); if (i > 0) t[l.Substring(0, i)] = l.Substring(i + 1); }
        }
        foreach (string f in Archivos(c))
        {
            string g = Path.Combine(copia, f.Substring(c.TrimEnd('\\').Length + 1));
            bool nuestro = Nuestro(f);
            if (nuestro && !File.Exists(g)) continue;
            File.SetAttributes(f, FileAttributes.Normal);
            if (t == null) { if (nuestro) File.Copy(g, f, true); continue; }
            if (!nuestro) { Directory.CreateDirectory(Path.GetDirectoryName(g)); File.Copy(f, g, true); }
            File.WriteAllText(f, Marca + "\r\n" + Archivo(File.ReadAllText(g, E), t), E);
        }
        if (t == null && Directory.Exists(copia)) Directory.Delete(copia, true);
    }

    static string Archivo(string s, Dictionary<string, string> t)
    {
        var o = new StringBuilder(s.Length + s.Length / 4);
        string et = null; bool hecho = false;
        for (int p = 0; p < s.Length; )
        {
            int fin = s.IndexOf('\n', p); fin = fin < 0 ? s.Length : fin + 1;
            string l = s.Substring(p, fin - p), r = l.Trim(); p = fin;
            if (r.Length > 0 && !r.StartsWith("//"))
            {
                int k = r.IndexOf("//"); string sin = (k >= 0 ? r.Substring(0, k) : r).Trim();
                if (et == null) { et = sin.ToUpperInvariant(); hecho = false; }
                else if (sin.ToUpperInvariant() == "END") et = null;
                else if (!hecho)
                {
                    int i = l.IndexOf('"'), j = l.LastIndexOf('"');
                    if (i >= 0 && j > i)
                    {
                        hecho = true;
                        if (!et.StartsWith("LETTER:") && !et.StartsWith("NUMBER:")) l = l.Substring(0, i + 1) + Texto(l.Substring(i + 1, j - i - 1), t) + l.Substring(j);
                    }
                }
            }
            o.Append(l);
        }
        return o.ToString();
    }

    static string Junta(string s) { return Regex.Replace(s, @"\s+", " ").Trim(); }

    static string Texto(string x, Dictionary<string, string> t)
    {
        string tecla = null, s = x, r;
        Match m = Regex.Match(x, @"\s*\(\s*&(\w)\s*\)");
        if (m.Success) { tecla = m.Groups[1].Value; s = x.Remove(m.Index, m.Length); }
        else if ((m = Regex.Match(x, @"&(\w)")).Success) { tecla = m.Groups[1].Value; s = x.Remove(m.Index, 1); }
        string[] ls = s.Split(new[] { "\\n" }, StringSplitOptions.None).Select(Junta).ToArray();
        if (!t.TryGetValue(string.Join("\\n", ls).Trim(), out r))
        {
            for (int i = 0; i < ls.Length; i++)
            {
                if (!Regex.IsMatch(ls[i], "[A-Za-z]{2}")) continue;
                string q;
                if (!t.TryGetValue(ls[i], out q)) return x;
                ls[i] = q;
            }
            r = string.Join("\\n", ls);
        }
        if (tecla == null) return r;
        int n = r.IndexOf("\\n");
        return n < 0 ? r + " (&" + tecla + ")" : r.Insert(n, " (&" + tecla + ")");
    }
}

static class Programa
{
    [STAThread]
    static void Main(string[] args)
    {
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        if (args.Length >= 3 && args[0] == "/prueba") { new Ventana().Prueba(args[1], args[2], args.Length > 3 ? args[3] : null); return; }
        if (args.Length >= 3 && args[0] == "/captura") { new Ventana().Captura(args[1], args[2], args.Length > 4 ? int.Parse(args[3]) : 0, args.Length > 4 ? int.Parse(args[4]) : 0); return; }
        if (args.Length >= 3 && args[0] == "/camara") { Ventana.EscribirCamara(args[1], int.Parse(args[2]), 850); Environment.Exit(Ventana.LeerCamara(args[1])); }
        if (args.Length >= 4 && args[0] == "/pantalla") { Ventana.AcomodarCarga(args[1], new Size(int.Parse(args[2]), int.Parse(args[3]))); return; }
        if (args.Length >= 4 && args[0] == "/teclado") { Ventana.EscribirTeclado(args[1], int.Parse(args[2]), args[3] == "si"); return; }
        if (args.Length >= 4 && args[0] == "/idioma") { Ventana.ActivarIdioma(args[1], args[2] == "en", args[3] == "en"); return; }
        if (args.Length >= 2 && args[0] == "/jugar" && Datos.Buscar(args[1]) != null) { new Ventana().JugarDirecto(args[1]); return; }
        if (args.Length >= 2 && args[0] == "/textos") { TextosAotr.Aplicar(args[1]); return; }
        do { Ventana.Otra = false; Application.Run(new Ventana()); } while (Ventana.Otra);
    }
}
