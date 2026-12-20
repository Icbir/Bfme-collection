// BFME1 2.22: cuadros por segundo a la frecuencia del monitor (Santiago, 07/12: "se ve un poco blurry cuando se mueve").
// El parche 2.22 reparte los cuadros entre los pasos de la logica (30 por segundo) con un limitador propio:
//   71ECDE  lee la frecuencia del monitor y cada 128 cuadros calcula 1357FE4 = milisegundos por cuadro * 256, con un
//           divisor (frecuencia + 119) / 120: en un monitor de 240 Hz queda en 120, cada cuadro se muestra dos veces.
//   71EA00  si muchos cuadros llegan tarde (1357F88 > 64) apaga el reparto 1024 cuadros (1357F8C) y el juego cae a 30.
// Aca se elige el divisor: 1 (240) y, si la PC no llega, 2, 3 y 4 (120, 80, 60) en vez de caer a 30. Vuelve a probar el
// escalon mas rapido a los 10 s, y cada vez que no lo logra espera el doble. Al entrar a la partida (20 s) y despues de un
// tiron largo (3 s) no baja: medido el 15/12, los tirones de la carga lo dejaban en 60 y tardaba 3 minutos en volver. No se toca el codigo del juego, solo el valor.
static bool g_cuadrosOn;
static int g_cuaDiv;             // divisor en uso
static DWORD g_cuaProbar, g_cuaEspera = 10000, g_cuaSubio, g_cuaGracia, g_cuaUlt;
static const int kCuaMax = 4;
static void CuadrosEntra(DWORD ahora) { g_cuaDiv = 1; g_cuaEspera = 10000; g_cuaSubio = 0; g_cuaGracia = ahora + 20000; }
static void CuadrosPaso(DWORD ahora) {
    uint32_t base = *(uint32_t*)0x1357FF4;  // 256000 / frecuencia del monitor
    uint32_t& por = *(uint32_t*)0x1357FE4;
    uint32_t& castigo = *(uint32_t*)0x1357F88;
    uint32_t& apagado = *(uint32_t*)0x1357F8C;
    if (base < 400 || base > 8600 || !por) return;  // todavia sin medir (30 a 640 Hz)
    if (!g_cuaDiv) g_cuaDiv = 1;
    if (g_cuaUlt && ahora - g_cuaUlt > 400 && (int32_t)(ahora + 3000 - g_cuaGracia) > 0) g_cuaGracia = ahora + 3000;
    g_cuaUlt = ahora;
    if (g_cuaSubio && ahora - g_cuaSubio > 30000) { g_cuaSubio = 0; g_cuaEspera = 10000; }  // el escalon aguanto
    if (g_cuaGracia && (int32_t)(ahora - g_cuaGracia) < 0) {
        if (apagado) { apagado = 0; castigo = 0; }
    } else if (apagado && g_cuaDiv < kCuaMax && base * (g_cuaDiv + 1) <= 5120) {  // no llega: un escalon mas lento, nunca menos de 50
        g_cuaDiv++;
        if (g_cuaSubio && ahora - g_cuaSubio < 30000 && g_cuaEspera < 240000) g_cuaEspera *= 2;
        g_cuaSubio = 0;
        g_cuaProbar = ahora + g_cuaEspera;
        apagado = 0; castigo = 0;
    } else if (g_cuaDiv > 1 && (int32_t)(ahora - g_cuaProbar) >= 0) {
        g_cuaDiv--;
        g_cuaSubio = ahora ? ahora : 1;
        g_cuaProbar = ahora + g_cuaEspera;
        castigo = 0;
    }
    por = base * g_cuaDiv;
}
static bool CuadrosCoincide() {
    static const uint8_t a[] = {0xB8, 0x00, 0xE8, 0x03, 0x00, 0x33, 0xD2, 0xF7, 0xF1, 0xA3, 0xF4, 0x7F, 0x35, 0x01};  // 71ED54
    static const uint8_t b[] = {0xC7, 0x05, 0x8C, 0x7F, 0x35, 0x01, 0x00, 0x04, 0x00, 0x00};                          // 71EAF1
    return !IsBadReadPtr((void*)0x71ED54, 16) && !memcmp((void*)0x71ED54, a, sizeof(a)) && !IsBadReadPtr((void*)0x71EAF1, 16) &&
           !memcmp((void*)0x71EAF1, b, sizeof(b));
}
