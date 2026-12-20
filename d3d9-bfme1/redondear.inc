// Personajes menos poligonales de cerca (BFME1). El juego calcula la animacion en la CPU y deja los vertices en un buffer
// dinamico (fvf 0x252, 44 bytes); aca cada triangulo que se ve grande se parte en 4, 9 o 16 y los puntos nuevos se curvan con las
// normales (Phong tessellation). Lo lejano, las piezas finas (espadas, escudos), los filos y los bordes sueltos quedan igual.
// La cuenta (RedPreparar, RedCalcular) no usa el juego: redondear_prueba.cpp la prueba aparte. [render] personajes=si|no
#include <unordered_map>
#include <vector>
#include <algorithm>
#include <math.h>
#include <string.h>

static const UINT kRedPaso = 44;  // posicion, normal, color, 2 uv
struct RedSub {
    struct Borde { uint16_t a, b; float wa, wb; };
    struct Centro { uint16_t a, b, c; float wa, wb, wc; };
    bool hecha = false;
    std::vector<Borde> bordes;
    std::vector<Centro> centros;
    std::vector<uint16_t> idx;
};
struct RedMalla {
    uint32_t gen = 0;
    bool util = false;
    UINT nv = 0, nk = 0;
    float arista = 0;            // largo tipico de las aristas, en unidades del juego
    std::vector<uint16_t> tri;   // esquinas, desde 0
    std::vector<uint16_t> g;     // vertice -> vertice soldado (mismos puntos con otra uv o normal)
    std::vector<float> peso;     // por esquina: angulo / area
    std::vector<float> alfa;     // por vertice soldado: cuanto se curva
    RedSub sub[5];
};

static inline const float* RedPos(const uint8_t* v, UINT i) { return (const float*)(v + i * kRedPaso); }

// Extension de una pieza a lo largo de sus ejes principales, de mayor a menor (Jacobi sobre la covarianza).
static void RedExtension(const std::vector<const float*>& p, float e[3]) {
    double c[3] = {0, 0, 0}, a[3][3] = {}, q[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    for (auto x : p) for (int i = 0; i < 3; i++) c[i] += x[i];
    for (int i = 0; i < 3; i++) c[i] /= (double)p.size();
    for (auto x : p) for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) a[i][j] += (x[i] - c[i]) * (x[j] - c[j]);
    for (int vuelta = 0; vuelta < 12; vuelta++)
        for (int i = 0; i < 2; i++) for (int j = i + 1; j < 3; j++) {
            if (fabs(a[i][j]) < 1e-12) continue;
            double th = 0.5 * atan2(2 * a[i][j], a[j][j] - a[i][i]), s = sin(th), k = cos(th);
            for (int r = 0; r < 3; r++) { double x = a[r][i], y = a[r][j]; a[r][i] = k * x - s * y; a[r][j] = s * x + k * y; }
            for (int r = 0; r < 3; r++) { double x = a[i][r], y = a[j][r]; a[i][r] = k * x - s * y; a[j][r] = s * x + k * y; }
            for (int r = 0; r < 3; r++) { double x = q[r][i], y = q[r][j]; q[r][i] = k * x - s * y; q[r][j] = s * x + k * y; }
        }
    for (int i = 0; i < 3; i++) {
        double lo = 1e30, hi = -1e30;
        for (auto x : p) { double t = 0; for (int r = 0; r < 3; r++) t += (x[r] - c[r]) * q[r][i]; lo = (std::min)(lo, t); hi = (std::max)(hi, t); }
        e[i] = (float)(hi - lo);
    }
    std::sort(e, e + 3, [](float x, float y) { return x > y; });
}

// Una vez por malla, con la primera pose que se ve. Devuelve false si todavia no sirve (pose aplastada): se reintenta.
static bool RedPreparar(RedMalla& m, const uint8_t* v, UINT nv, const uint16_t* ix, UINT pc, bool tira) {
    m.util = false; m.nv = nv; m.tri.clear(); m.g.clear(); m.peso.clear(); m.alfa.clear();
    for (auto& s : m.sub) s = RedSub();
    if (nv < 8 || nv > 60000) return true;
    float lo[3] = {1e30f, 1e30f, 1e30f}, hi[3] = {-1e30f, -1e30f, -1e30f};
    for (UINT i = 0; i < nv; i++) for (int k = 0; k < 3; k++) {
        float x = RedPos(v, i)[k];
        if (!(fabsf(x) < 1e6f)) return false;
        lo[k] = (std::min)(lo[k], x); hi[k] = (std::max)(hi[k], x);
    }
    float tam = (std::max)({hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]});
    if (tam < 0.5f) return false;
    // soldar los vertices que estan en el mismo lugar
    const float tol = 0.004f;
    std::unordered_multimap<uint64_t, uint16_t> celdas; std::vector<uint16_t> rep;
    auto clave = [&](int x, int y, int z) { return ((uint64_t)(uint32_t)(x & 0x1FFFFF) << 42) | ((uint64_t)(uint32_t)(y & 0x1FFFFF) << 21) | (uint32_t)(z & 0x1FFFFF); };
    m.g.resize(nv);
    for (UINT i = 0; i < nv; i++) {
        const float* p = RedPos(v, i);
        int c[3], o[3]; for (int k = 0; k < 3; k++) { float f = (p[k] - lo[k]) / (4 * tol); c[k] = (int)floorf(f); o[k] = (f - c[k]) < 0.5f ? -1 : 1; }
        int hallado = -1;
        for (int b = 0; b < 8 && hallado < 0; b++) {
            auto r = celdas.equal_range(clave(c[0] + (b & 1 ? o[0] : 0), c[1] + (b & 2 ? o[1] : 0), c[2] + (b & 4 ? o[2] : 0)));
            for (auto it = r.first; it != r.second; ++it) {
                const float* q = RedPos(v, rep[it->second]);
                if (fabsf(p[0] - q[0]) < tol && fabsf(p[1] - q[1]) < tol && fabsf(p[2] - q[2]) < tol) { hallado = it->second; break; }
            }
        }
        if (hallado < 0) { hallado = (int)rep.size(); rep.push_back((uint16_t)i); celdas.emplace(clave(c[0], c[1], c[2]), (uint16_t)hallado); }
        m.g[i] = (uint16_t)hallado;
    }
    const UINT nk = m.nk = (UINT)rep.size();
    // triangulos, sin los degenerados
    double largo = 0; UINT aristas = 0;
    std::vector<float> fu;
    for (UINT t = 0; t < pc; t++) {
        UINT a = tira ? ix[t] : ix[3 * t], b = tira ? ix[t + 1] : ix[3 * t + 1], c = tira ? ix[t + 2] : ix[3 * t + 2];
        if (tira && (t & 1)) std::swap(a, b);
        if (a >= nv || b >= nv || c >= nv) return true;
        if (m.g[a] == m.g[b] || m.g[b] == m.g[c] || m.g[a] == m.g[c]) continue;
        const float* p[3] = {RedPos(v, a), RedPos(v, b), RedPos(v, c)};
        float u[3], w[3], n[3];
        for (int k = 0; k < 3; k++) { u[k] = p[1][k] - p[0][k]; w[k] = p[2][k] - p[0][k]; }
        n[0] = u[1] * w[2] - u[2] * w[1]; n[1] = u[2] * w[0] - u[0] * w[2]; n[2] = u[0] * w[1] - u[1] * w[0];
        float ar = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        m.tri.push_back((uint16_t)a); m.tri.push_back((uint16_t)b); m.tri.push_back((uint16_t)c);
        bool buena = ar > 1e-5f;
        for (int k = 0; k < 3; k++) fu.push_back(buena ? n[k] / ar : 0.0f);
        for (int e = 0; e < 3; e++) {
            const float *o = p[e], *x = p[(e + 1) % 3], *y = p[(e + 2) % 3];
            float d = 0, lx = 0, ly = 0;
            for (int k = 0; k < 3; k++) { d += (x[k] - o[k]) * (y[k] - o[k]); lx += (x[k] - o[k]) * (x[k] - o[k]); ly += (y[k] - o[k]) * (y[k] - o[k]); }
            float q = d / (std::max)(1e-9f, sqrtf(lx * ly)); q = q < -1 ? -1 : q > 1 ? 1 : q;
            m.peso.push_back(buena ? acosf(q) / ar : 0.0f);
            largo += sqrtf(lx); aristas++;
        }
    }
    const UINT nt = (UINT)m.tri.size() / 3;
    if (nt < 12) return true;
    m.arista = (float)(largo / aristas);
    std::vector<float> s(nk * 3, 0.0f);
    for (UINT t = 0; t < nt; t++) {
        for (int c = 0; c < 3; c++) {  // el area ya viene dentro de peso: angulo = peso * area
            const float *p0 = RedPos(v, m.tri[3 * t]), *p1 = RedPos(v, m.tri[3 * t + 1]), *p2 = RedPos(v, m.tri[3 * t + 2]);
            float u[3], w[3]; for (int k = 0; k < 3; k++) { u[k] = p1[k] - p0[k]; w[k] = p2[k] - p0[k]; }
            float f = m.peso[3 * t + c]; float* o = &s[3 * m.g[m.tri[3 * t + c]]];
            o[0] += (u[1] * w[2] - u[2] * w[1]) * f; o[1] += (u[2] * w[0] - u[0] * w[2]) * f; o[2] += (u[0] * w[1] - u[1] * w[0]) * f;
        }
    }
    for (UINT i = 0; i < nk; i++) { float l = sqrtf(s[3 * i] * s[3 * i] + s[3 * i + 1] * s[3 * i + 1] + s[3 * i + 2] * s[3 * i + 2]); l = l > 1e-6f ? 1 / l : 0; for (int k = 0; k < 3; k++) s[3 * i + k] *= l; }
    // filos: cuanto se aparta de la normal soldada la cara que mas se aparta
    std::vector<float> peor(nk, 1.0f);
    for (UINT t = 0; t < nt; t++) for (int c = 0; c < 3; c++) {
        UINT k = m.g[m.tri[3 * t + c]]; float d = fu[3 * t] * s[3 * k] + fu[3 * t + 1] * s[3 * k + 1] + fu[3 * t + 2] * s[3 * k + 2];
        if (m.peso[3 * t + c] > 0) peor[k] = (std::min)(peor[k], d);
    }
    m.alfa.resize(nk);
    for (UINT i = 0; i < nk; i++) { float a = (peor[i] - 0.35f) / 0.35f; m.alfa[i] = 0.65f * (a < 0 ? 0 : a > 1 ? 1 : a); }
    // bordes sueltos (o con mas de 2 caras): ahi se une otra pieza, que se dibuja aparte; si se curvaran quedaria una grieta
    std::unordered_map<uint32_t, int> caras;
    for (UINT t = 0; t < nt; t++) for (int c = 0; c < 3; c++) { uint32_t a = m.g[m.tri[3 * t + c]], b = m.g[m.tri[3 * t + (c + 1) % 3]]; if (a > b) std::swap(a, b); caras[a << 16 | b]++; }
    for (auto& x : caras) if (x.second != 2) m.alfa[x.first >> 16] = m.alfa[x.first & 0xFFFF] = 0;
    // telas de dos capas (capas con forro): si justo detras hay otra superficie mirando para el otro lado, ninguna de las dos se
    // curva, porque la de adentro asomaria por la de afuera
    const float fondo = 0.35f * m.arista;
    for (UINT i = 0; i < nk; i++) {
        const float *p = RedPos(v, rep[i]), *n = &s[3 * i];
        for (UINT t = 0; t < nt; t++) {
            const float* f = &fu[3 * t]; float dn = f[0] * n[0] + f[1] * n[1] + f[2] * n[2];
            if (dn > -0.3f) continue;
            const float* q0 = RedPos(v, m.tri[3 * t]);
            float h = ((q0[0] - p[0]) * f[0] + (q0[1] - p[1]) * f[1] + (q0[2] - p[2]) * f[2]) / -dn;  // p - n*h esta en el plano
            if (h < -0.05f * m.arista || h > fondo) continue;
            if (m.g[m.tri[3 * t]] == i || m.g[m.tri[3 * t + 1]] == i || m.g[m.tri[3 * t + 2]] == i) continue;
            float x[3] = {p[0] - n[0] * h, p[1] - n[1] * h, p[2] - n[2] * h}; bool dentro = true;
            for (int c = 0; c < 3 && dentro; c++) {
                const float *A = RedPos(v, m.tri[3 * t + c]), *B = RedPos(v, m.tri[3 * t + (c + 1) % 3]);
                float u[3], w[3]; for (int k = 0; k < 3; k++) { u[k] = B[k] - A[k]; w[k] = x[k] - A[k]; }
                float lado = (u[1] * w[2] - u[2] * w[1]) * f[0] + (u[2] * w[0] - u[0] * w[2]) * f[1] + (u[0] * w[1] - u[1] * w[0]) * f[2];
                dentro = lado > -0.02f * m.arista * m.arista;
            }
            if (!dentro) continue;
            m.alfa[i] = 0; for (int c = 0; c < 3; c++) m.alfa[m.g[m.tri[3 * t + c]]] = 0;
        }
    }
    // piezas sueltas y finas (espadas, vainas, escudos, arcos): no se tocan
    std::vector<UINT> raiz(nk); for (UINT i = 0; i < nk; i++) raiz[i] = i;
    auto busca = [&](UINT x) { while (raiz[x] != x) x = raiz[x] = raiz[raiz[x]]; return x; };
    for (UINT t = 0; t < nt; t++) { UINT a = busca(m.g[m.tri[3 * t]]); raiz[busca(m.g[m.tri[3 * t + 1]])] = a; raiz[busca(m.g[m.tri[3 * t + 2]])] = a; }
    std::unordered_map<UINT, std::vector<const float*>> piezas;
    for (UINT i = 0; i < nk; i++) piezas[busca(i)].push_back(RedPos(v, rep[i]));
    for (auto& x : piezas) {
        float e[3]; RedExtension(x.second, e);
        if (x.second.size() < 4 || e[2] < (x.second.size() < 45 ? 0.28f : 0.10f) * e[0])
            for (UINT i = 0; i < nk; i++) if (busca(i) == x.first) m.alfa[i] = 0;
    }
    UINT curvos = 0; for (float a : m.alfa) if (a > 0.05f) curvos++;
    m.util = curvos * 10 >= nk;
    return true;
}

// Como se parte cada triangulo en N*N. Las aristas compartidas se calculan una sola vez.
static bool RedPartir(const RedMalla& m, RedSub& s, int N) {
    s.hecha = true;
    const UINT nt = (UINT)m.tri.size() / 3;
    std::unordered_map<uint32_t, UINT> ar; UINT sig = m.nv;
    auto orden = [&](UINT a, UINT b) { return a < b ? a << 16 | b : b << 16 | a; };
    for (UINT t = 0; t < nt; t++) for (int c = 0; c < 3; c++) {
        UINT a = m.tri[3 * t + c], b = m.tri[3 * t + (c + 1) % 3]; if (a > b) std::swap(a, b);
        if (!ar.emplace(a << 16 | b, sig).second) continue;
        for (int k = 1; k < N; k++) s.bordes.push_back({(uint16_t)a, (uint16_t)b, (float)(N - k) / (float)N, (float)k / (float)N});
        sig += N - 1;
    }
    const UINT base = sig;
    if ((size_t)base + (size_t)nt * (N - 1) * (N - 2) / 2 > 65000) { s.bordes.clear(); return false; }
    for (UINT t = 0; t < nt; t++) {
        const uint16_t* q = &m.tri[3 * t];
        UINT id[5][5];  // [i][j]: i pasos hacia q1, j hacia q2
        auto enArista = [&](UINT a, UINT b, int k) { UINT o = ar[orden(a, b)]; return o + (a < b ? k - 1 : N - k - 1); };
        for (int i = 0; i <= N; i++) for (int j = 0; j <= N - i; j++) {
            int h = N - i - j;
            if (h == N) id[i][j] = q[0]; else if (i == N) id[i][j] = q[1]; else if (j == N) id[i][j] = q[2];
            else if (j == 0) id[i][j] = enArista(q[0], q[1], i);
            else if (i == 0) id[i][j] = enArista(q[0], q[2], j);
            else if (h == 0) id[i][j] = enArista(q[1], q[2], j);
            else { id[i][j] = sig++; s.centros.push_back({q[0], q[1], q[2], (float)h / (float)N, (float)i / (float)N, (float)j / (float)N}); }
        }
        auto pon = [&](UINT a, UINT b, UINT c) { s.idx.push_back((uint16_t)a); s.idx.push_back((uint16_t)b); s.idx.push_back((uint16_t)c); };
        for (int i = 0; i < N; i++) for (int j = 0; j < N - i; j++) {
            pon(id[i][j], id[i + 1][j], id[i][j + 1]);
            if (j < N - i - 1) pon(id[i + 1][j], id[i + 1][j + 1], id[i][j + 1]);
        }
    }
    return true;
}

static std::vector<uint8_t> g_redSalida;
static std::vector<float> g_redNormal;
static inline uint32_t RedColor(uint32_t a, uint32_t b, uint32_t c, float wa, float wb, float wc) {
    if (a == b && b == c) return a;
    uint32_t r = 0;
    for (int k = 0; k < 32; k += 8) r |= (uint32_t)((a >> k & 255) * wa + (b >> k & 255) * wb + (c >> k & 255) * wc + 0.5f) << k;
    return r;
}
// Vertices de salida en g_redSalida (primero los originales, sin cambios). Devuelve cuantos, 0 si no se puede.
static UINT RedCalcular(RedMalla& m, const uint8_t* v, int N, float fuerza) {
    if (!m.util || N < 2 || N > 4) return 0;
    RedSub& s = m.sub[N];
    if (!s.hecha) RedPartir(m, s, N);
    if (s.idx.empty()) return 0;
    g_redNormal.assign(m.nk * 3, 0.0f);
    float* S = g_redNormal.data();
    const UINT nt = (UINT)m.tri.size();
    for (UINT t = 0; t < nt; t += 3) {
        const float *p0 = RedPos(v, m.tri[t]), *p1 = RedPos(v, m.tri[t + 1]), *p2 = RedPos(v, m.tri[t + 2]);
        float ux = p1[0] - p0[0], uy = p1[1] - p0[1], uz = p1[2] - p0[2], wx = p2[0] - p0[0], wy = p2[1] - p0[1], wz = p2[2] - p0[2];
        float nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx;
        for (int c = 0; c < 3; c++) { float f = m.peso[t + c]; float* o = S + 3 * m.g[m.tri[t + c]]; o[0] += nx * f; o[1] += ny * f; o[2] += nz * f; }
    }
    for (UINT i = 0; i < m.nk; i++) {
        // la normal queda multiplicada por la raiz de alfa: el desplazamiento usa el producto de dos
        float* o = S + 3 * i; float l = o[0] * o[0] + o[1] * o[1] + o[2] * o[2];
        l = l > 1e-12f ? sqrtf(m.alfa[i] * fuerza / l) : 0.0f; o[0] *= l; o[1] *= l; o[2] *= l;
    }
    const UINT total = m.nv + (UINT)s.bordes.size() + (UINT)s.centros.size();
    if (g_redSalida.size() < (size_t)total * kRedPaso) g_redSalida.resize((size_t)total * kRedPaso * 2);
    uint8_t* o = g_redSalida.data();
    memcpy(o, v, (size_t)m.nv * kRedPaso); o += (size_t)m.nv * kRedPaso;
    auto cierra = [](float* f, float nx, float ny, float nz) { float l = nx * nx + ny * ny + nz * nz; l = l > 1e-12f ? 1.0f / sqrtf(l) : 0.0f; f[3] = nx * l; f[4] = ny * l; f[5] = nz * l; };
    for (const auto& e : s.bordes) {
        const float *a = RedPos(v, e.a), *b = RedPos(v, e.b), *na = S + 3 * m.g[e.a], *nb = S + 3 * m.g[e.b]; float* f = (float*)o;
        float q[3]; for (int k = 0; k < 3; k++) q[k] = a[k] * e.wa + b[k] * e.wb;
        float da = e.wa * ((a[0] - q[0]) * na[0] + (a[1] - q[1]) * na[1] + (a[2] - q[2]) * na[2]);
        float db = e.wb * ((b[0] - q[0]) * nb[0] + (b[1] - q[1]) * nb[1] + (b[2] - q[2]) * nb[2]);
        for (int k = 0; k < 3; k++) f[k] = q[k] + (na[k] * da + nb[k] * db);
        cierra(f, a[3] * e.wa + b[3] * e.wb, a[4] * e.wa + b[4] * e.wb, a[5] * e.wa + b[5] * e.wb);
        ((uint32_t*)f)[6] = RedColor(((uint32_t*)a)[6], ((uint32_t*)b)[6], ((uint32_t*)b)[6], e.wa, e.wb, 0);
        for (int k = 7; k < 11; k++) f[k] = a[k] * e.wa + b[k] * e.wb;
        o += kRedPaso;
    }
    for (const auto& e : s.centros) {
        const float *a = RedPos(v, e.a), *b = RedPos(v, e.b), *c = RedPos(v, e.c), *na = S + 3 * m.g[e.a], *nb = S + 3 * m.g[e.b], *nc = S + 3 * m.g[e.c]; float* f = (float*)o;
        float q[3]; for (int k = 0; k < 3; k++) q[k] = a[k] * e.wa + b[k] * e.wb + c[k] * e.wc;
        float da = e.wa * ((a[0] - q[0]) * na[0] + (a[1] - q[1]) * na[1] + (a[2] - q[2]) * na[2]);
        float db = e.wb * ((b[0] - q[0]) * nb[0] + (b[1] - q[1]) * nb[1] + (b[2] - q[2]) * nb[2]);
        float dc = e.wc * ((c[0] - q[0]) * nc[0] + (c[1] - q[1]) * nc[1] + (c[2] - q[2]) * nc[2]);
        for (int k = 0; k < 3; k++) f[k] = q[k] + (na[k] * da + nb[k] * db + nc[k] * dc);
        cierra(f, a[3] * e.wa + b[3] * e.wb + c[3] * e.wc, a[4] * e.wa + b[4] * e.wb + c[4] * e.wc, a[5] * e.wa + b[5] * e.wb + c[5] * e.wc);
        ((uint32_t*)f)[6] = RedColor(((uint32_t*)a)[6], ((uint32_t*)b)[6], ((uint32_t*)c)[6], e.wa, e.wb, e.wc);
        for (int k = 7; k < 11; k++) f[k] = a[k] * e.wa + b[k] * e.wb + c[k] * e.wc;
        o += kRedPaso;
    }
    return total;
}
// Tamanio tipico de las aristas en la pantalla (px) -> en cuantas partes y con cuanta fuerza. La fuerza entra de a poco para que
// no se note el cambio al acercar la camara.
static int RedNivel(float px, float minimo, float* fuerza) {
    if (px < minimo) return 0;
    float f = (px - minimo) / (minimo * 0.6f); *fuerza = f > 1 ? 1 : f;
    return px < minimo * 2.2f ? 2 : px < minimo * 4.5f ? 3 : 4;
}
