# Version rapida (C#) de pantallas_anchas.ps1 para fuentes grandes (por ejemplo agrandadas 4x con Real-ESRGAN).
# Arma la pantalla de carga/titulo ancha: original 4:3 al centro, costados con la misma imagen borrosa y oscura,
# y todo comprimido a lo ancho dentro de la zona 4:3 (arriba) de una textura de Lado x Lado.
# Uso: pantallas_anchas_hd.ps1 -Entrada x4.png -Salida x.tga|x.dds [-Ancho 3440 -Alto 1440] [-Lado 4096]
#      [-Alfa mascara.png] [-Referencia original.tga (para .tga: mismos bits y origen que la del juego)]
param(
    [Parameter(Mandatory = $true)][string]$Entrada,
    [Parameter(Mandatory = $true)][string]$Salida,
    [int]$Ancho = 3440, [int]$Alto = 1440, [int]$Lado = 4096,
    [string]$Alfa = "", [string]$Referencia = ""
)
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
if (-not ("PantallaAncha" -as [type])) {
$refs = if ($PSVersionTable.PSEdition -eq 'Core') { @('System.Drawing.Common', 'System.Drawing.Primitives', 'System.Runtime.InteropServices', 'System.Runtime') } else { @('System.Drawing') }
Add-Type -ReferencedAssemblies $refs -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Drawing.Drawing2D;
using System.Runtime.InteropServices; using System.IO;
public static class PantallaAncha {
    static byte[] Px(Bitmap b) {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
        var a = new byte[b.Width * b.Height * 4];
        for (int y = 0; y < b.Height; y++) Marshal.Copy(d.Scan0 + y * d.Stride, a, y * b.Width * 4, b.Width * 4);
        b.UnlockBits(d); return a;
    }
    static void SetPx(Bitmap b, byte[] a) {
        var d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        for (int y = 0; y < b.Height; y++) Marshal.Copy(a, y * b.Width * 4, d.Scan0 + y * d.Stride, b.Width * 4);
        b.UnlockBits(d);
    }
    static Bitmap Argb(Image i, int w, int h) {
        var b = new Bitmap(w, h, PixelFormat.Format32bppArgb);
        using (var g = Graphics.FromImage(b)) { g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality; g.DrawImage(i, 0, 0, w, h); }
        return b;
    }
    public static Bitmap Armar(string entrada, string alfa, int ancho, int alto, int lado) {
        Bitmap src;
        using (var i = Image.FromFile(entrada)) src = Argb(i, i.Width, i.Height);
        byte[] sp = Px(src);
        if (!string.IsNullOrEmpty(alfa)) {
            using (var m0 = Image.FromFile(alfa)) using (var m = Argb(m0, src.Width, src.Height)) {
                byte[] mp = Px(m);
                for (int k = 3; k < sp.Length; k += 4) sp[k] = mp[k];
            }
            SetPx(src, sp);
        }
        int oh = (int)(src.Height * 0.75);
        Bitmap orig = src.Clone(new Rectangle(0, 0, src.Width, oh), PixelFormat.Format32bppArgb);
        var pv = new Bitmap(ancho, alto, PixelFormat.Format32bppArgb);
        int w43 = (int)(alto * 4 / 3.0), x0 = (ancho - w43) / 2;
        using (var g = Graphics.FromImage(pv)) {
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            using (var chico = Argb(orig, 48, 36)) {
                int altoFondo = ancho * 3 / 4;
                g.DrawImage(chico, 0, (alto - altoFondo) / 2, ancho, altoFondo);
            }
            using (var os = new SolidBrush(Color.FromArgb(110, 0, 0, 0))) g.FillRectangle(os, 0, 0, ancho, alto);
            g.DrawImage(orig, x0, 0, w43, alto);
            int borde = (int)(w43 * 0.04);
            var c1 = Color.FromArgb(150, 0, 0, 0); var c2 = Color.FromArgb(0, 0, 0, 0);
            var r0 = new Rectangle(x0, 0, borde, alto); var r1 = new Rectangle(x0 + w43 - borde, 0, borde, alto);
            using (var l0 = new LinearGradientBrush(r0, c1, c2, 0f)) g.FillRectangle(l0, r0);
            using (var l1 = new LinearGradientBrush(r1, c2, c1, 0f)) g.FillRectangle(l1, r1);
        }
        var tex = new Bitmap(lado, lado, PixelFormat.Format32bppArgb);
        int zh = lado * 3 / 4;
        using (var g = Graphics.FromImage(tex)) {
            g.Clear(Color.Black);
            g.InterpolationMode = InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = PixelOffsetMode.HighQuality;
            g.DrawImage(pv, new Rectangle(0, 0, lado, zh), 0, 0, ancho, alto, GraphicsUnit.Pixel);
        }
        // alfa: donde la original tenia transparencia se conserva (zona de la original dentro de la textura)
        byte[] op = Px(orig); byte[] tp = Px(tex);
        double tx0 = (double)x0 * lado / ancho, tw = (double)w43 * lado / ancho;
        for (int y = 0; y < zh; y++) {
            int sy = Math.Min(orig.Height - 1, (int)((y + 0.5) * orig.Height / zh));
            for (int x = (int)tx0; x < (int)(tx0 + tw) && x < lado; x++) {
                int sx = Math.Min(orig.Width - 1, Math.Max(0, (int)((x + 0.5 - tx0) * orig.Width / tw)));
                byte a = op[(sy * orig.Width + sx) * 4 + 3];
                if (a < 250) tp[(y * lado + x) * 4 + 3] = a;
            }
        }
        SetPx(tex, tp);
        src.Dispose(); orig.Dispose(); pv.Dispose();
        return tex;
    }
    // TGA sin comprimir con los mismos bits por pixel y origen que la referencia
    public static void Tga(Bitmap b, string referencia, string salida) {
        byte[] rf = File.ReadAllBytes(referencia);
        int bpp = rf[16], desc = rf[17]; bool arriba = (desc & 0x20) != 0; int bp = bpp / 8;
        int w = b.Width, h = b.Height; byte[] px = Px(b);
        var o = new byte[18 + w * h * bp];
        o[2] = 2; o[12] = (byte)(w & 255); o[13] = (byte)(w >> 8); o[14] = (byte)(h & 255); o[15] = (byte)(h >> 8);
        o[16] = (byte)bpp; o[17] = (byte)desc;
        int k = 18;
        for (int y = 0; y < h; y++) {
            int sy = arriba ? y : h - 1 - y;
            for (int x = 0; x < w; x++) {
                int i = (sy * w + x) * 4;
                o[k] = px[i]; o[k + 1] = px[i + 1]; o[k + 2] = px[i + 2];
                if (bp == 4) o[k + 3] = px[i + 3];
                k += bp;
            }
        }
        File.WriteAllBytes(salida, o);
    }
}
'@
}
$tex = [PantallaAncha]::Armar($Entrada, $Alfa, $Ancho, $Alto, $Lado)
$ext = [IO.Path]::GetExtension($Salida)
if ($ext -ieq '.tga' -and $Referencia) {
    [PantallaAncha]::Tga($tex, $Referencia, $Salida)
} else {
    $tmp = [IO.Path]::ChangeExtension($Salida, '.png')
    $tex.Save($tmp, [Drawing.Imaging.ImageFormat]::Png)
    $tc = Join-Path (Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)) "texconv\texconv.exe"
    if ($ext -ieq '.dds') { & $tc -nologo -y -dx9 -f BC3_UNORM -m 0 -o (Split-Path -Parent $Salida) $tmp | Out-Null }
    else { & $tc -nologo -y -ft tga -f B8G8R8A8_UNORM -o (Split-Path -Parent $Salida) $tmp | Out-Null }
    Remove-Item $tmp
}
$tex.Dispose()
"listo: $Salida"
