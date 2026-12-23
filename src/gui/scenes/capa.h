// =============================================================================
//  Capa.h  -  Capa animada (estadio + jogadores) em C++ puro com Dear ImGui
//
//  Tudo e desenhado com ImDrawList (nenhuma textura/imagem externa) e e uma
//  funcao do tempo `t`, entao nao ha estado para guardar: basta chamar todo frame.
//
//  USO (dentro do seu loop de ImGui, entre NewFrame() e Render()):
//
//      #include "Capa.h"
//      static double inicio = ImGui::GetTime();
//      if (ImGui::IsKeyPressed(ImGuiKey_Enter)) { /* ir para o menu / jogo */ }
//      ImDrawList* dl = ImGui::GetBackgroundDrawList();     // cobre a tela toda
//      ImGuiIO& io = ImGui::GetIO();
//      Capa::Desenhar(dl, ImVec2(0, 0), io.DisplaySize, (float)(ImGui::GetTime() - inicio));
//
//  Para reiniciar a animacao de entrada, guarde `inicio = ImGui::GetTime()` de novo.
//
//  FONTE: a fonte padrao do ImGui e pequena e pixelada. Para um titulo bonito,
//  carregue uma TTF na inicializacao e passe em Config:
//      ImFont* titulo = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/impact.ttf", 64.0f);
//      ImFont* texto  = io.Fonts->AddFontFromFileTTF("C:/Windows/Fonts/trebucbd.ttf", 24.0f);
//      Capa::Config cfg; cfg.fonteTitulo = titulo; cfg.fonteTexto = texto;
//
//  OBS: a cena tem ~20-30 mil vertices. Se seu backend nao tiver
//  ImGuiBackendFlags_RendererHasVtxOffset (ImGui antigo), reduza `densidadeTorcida`.
// =============================================================================
#pragma once
#include "imgui.h"
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>

namespace Capa {

struct Config {
    const char* titulo    = "TREINADOR";
    const char* subtitulo = "CONSTRUA SUA DINASTIA";
    const char* chamada   = "PRESSIONE ENTER PARA JOGAR";
    ImFont* fonteTitulo   = nullptr;   // nullptr = fonte padrao do ImGui
    ImFont* fonteTexto    = nullptr;
    float   densidadeTorcida = 1.0f;   // 0.3 .. 1.0 (menos torcedores = mais leve)
};

namespace detail {

constexpr float W = 1280.f, Hh = 720.f, HOR = 385.f, TOP = 190.f;
constexpr float TAU = 6.2831853f, PI = 3.14159265f;

inline ImU32 C(int r, int g, int b, float a = 1.f) {
    a = a < 0 ? 0 : (a > 1 ? 1 : a);
    return IM_COL32(r, g, b, (int)(a * 255.f));
}
inline float clamp01(float x) { return x < 0 ? 0 : (x > 1 ? 1 : x); }
inline float easeOut(float x) { x = clamp01(x); float u = 1 - x; return 1 - u * u * u; }
inline float Hs(uint32_t n) {                       // hash -> [0,1]
    n = (n << 13) ^ n;
    n = n * (n * n * 15731u + 789221u) + 1376312589u;
    n ^= n >> 15; n *= 2246822519u; n ^= n >> 13;
    return (float)(n & 0xFFFFFF) / 16777215.f;
}
inline float roofY(float x) { return TOP - 6 - sinf(PI * x / W) * 34; }
inline float depth(float y) { return .3f + ((y - HOR) / (Hh - HOR)) * .85f; }

// ---- "camera": converte coordenadas do desenho (1280x720) para a tela ----
struct V {
    ImDrawList* dl; ImVec2 o; float s = 1, zoom = 1; ImVec2 pan{0, 0};
    ImFont* ft; ImFont* tt;
    ImVec2 P(float x, float y) const {
        return ImVec2(o.x + ((x - 640) * zoom + 640 + pan.x) * s, o.y + ((y - 360) * zoom + 360 + pan.y) * s);
    }
    float L(float l) const { return l * s * zoom; }
    void Rect(float x0, float y0, float x1, float y1, ImU32 c, float r = 0) { dl->AddRectFilled(P(x0, y0), P(x1, y1), c, L(r)); }
    void RectG(float x0, float y0, float x1, float y1, ImU32 ul, ImU32 ur, ImU32 br, ImU32 bl) {
        dl->AddRectFilledMultiColor(P(x0, y0), P(x1, y1), ul, ur, br, bl);
    }
    void Circle(float x, float y, float r, ImU32 c) { dl->AddCircleFilled(P(x, y), L(r), c, 0); }
    void Line(float x0, float y0, float x1, float y1, ImU32 c, float w) { dl->AddLine(P(x0, y0), P(x1, y1), c, L(w)); }
    void Tri(float a, float b, float c, float d, float e, float f, ImU32 col) { dl->AddTriangleFilled(P(a, b), P(c, d), P(e, f), col); }
    void Quad(float a, float b, float c, float d, float e, float f, float g, float h, ImU32 col) {
        dl->AddQuadFilled(P(a, b), P(c, d), P(e, f), P(g, h), col);
    }
    void Poly(const ImVec2* pts, int n, ImU32 col) {
        ImVec2 tmp[96]; if (n > 96) n = 96;
        for (int i = 0; i < n; i++) tmp[i] = P(pts[i].x, pts[i].y);
        dl->AddConvexPolyFilled(tmp, n, col);
    }
    void Ellipse(float cx, float cy, float rx, float ry, ImU32 col, float rot = 0, int n = 28) {
        ImVec2 p[48]; if (n > 48) n = 48; float cr = cosf(rot), sr = sinf(rot);
        for (int i = 0; i < n; i++) {
            float a = TAU * i / n, x = cosf(a) * rx, y = sinf(a) * ry;
            p[i] = ImVec2(cx + x * cr - y * sr, cy + x * sr + y * cr);
        }
        Poly(p, n, col);
    }
    void Limb(float x0, float y0, float x1, float y1, float w, ImU32 c) {   // traco com pontas redondas
        Line(x0, y0, x1, y1, c, w); Circle(x0, y0, w * .5f, c); Circle(x1, y1, w * .5f, c);
    }
};

// ---- texto com espacamento entre letras ----
inline int u8len(const char* c) {
    unsigned char b = (unsigned char)*c;
    return b < 0x80 ? 1 : ((b & 0xE0) == 0xC0 ? 2 : ((b & 0xF0) == 0xE0 ? 3 : 4));
}
inline float TextWidth(ImFont* f, float size, const char* s, float sp) {
    float w = 0; int n = 0;
    for (const char* c = s; *c; c += u8len(c), n++) w += f->CalcTextSizeA(size, FLT_MAX, 0.f, c, c + u8len(c)).x;
    return w + sp * (n > 0 ? n - 1 : 0);
}
// centralizado em (cx,cy) do desenho; ox/oy = deslocamento em coordenadas de desenho
inline void TextC(V& v, ImFont* f, float sizeD, float cx, float cy, const char* s, ImU32 col, float sp = 0, float ox = 0, float oy = 0) {
    float size = v.L(sizeD), spp = v.L(sp);
    float w = TextWidth(f, size, s, spp);
    ImVec2 p = v.P(cx + ox, cy + oy);
    float x = p.x - w * .5f, y = p.y - size * .5f;
    for (const char* c = s; *c; c += u8len(c)) {
        int l = u8len(c);
        v.dl->AddText(f, size, ImVec2(x, y), col, c, c + l);
        x += f->CalcTextSizeA(size, FLT_MAX, 0.f, c, c + l).x + spp;
    }
}

// =============================== CEU ===============================
inline void Sky(V& v, float t) {
    v.RectG(-40, -40, 1320, HOR * .55f, C(2, 3, 12), C(2, 3, 12), C(26, 16, 64), C(26, 16, 64));
    v.RectG(-40, HOR * .55f, 1320, HOR, C(26, 16, 64), C(26, 16, 64), C(106, 42, 122), C(106, 42, 122));
    for (int i = 0; i < 120; i++) {
        float x = Hs(i * 3 + 1) * W, y = Hs(i * 3 + 2) * 230, r = .3f + Hs(i * 3 + 3);
        float a = .25f + .75f * fabsf(sinf(t * 1.4f + Hs(i + 900) * TAU));
        v.Circle(x, y, r, C(255, 255, 255, a));
    }
    // holofotes giratorios
    static const int cols[4][3] = {{120, 200, 255}, {255, 120, 220}, {255, 240, 180}, {140, 255, 200}};
    for (int i = 0; i < 4; i++) {
        float bx = W * (.14f + i * .24f), ang = -PI / 2 + sinf(t * .7f + i * 1.9f) * .6f, len = 520;
        for (int k = 0; k < 3; k++) {
            float wd = .05f - .014f * k;
            v.Tri(bx, TOP, bx + cosf(ang - wd) * len, TOP + sinf(ang - wd) * len,
                  bx + cosf(ang + wd) * len, TOP + sinf(ang + wd) * len, C(cols[i][0], cols[i][1], cols[i][2], .06f));
        }
    }
    // fogos de artificio (sem estado: tudo calculado a partir do tempo)
    const float period = 2.2f, life = 1.9f;
    int k0 = (int)floorf(t / period);
    for (int b = k0 - 1; b <= k0; b++) {
        if (b < 0) continue;
        float age = t - b * period; if (age < 0 || age > life) continue;
        float cx = 220 + Hs(b * 7 + 1) * 840, cy = 40 + Hs(b * 7 + 2) * 100, hue = Hs(b * 7 + 3);
        for (int i = 0; i < 60; i++) {
            float a = Hs(b * 131 + i * 3 + 1) * TAU, sp = (.8f + Hs(b * 131 + i * 3 + 2) * 3.6f) * 60.f;
            auto pos = [&](float ag, float& x, float& y) {
                float d = 1.0f, f = (1 - expf(-d * ag)) / d;
                x = cx + cosf(a) * sp * f; y = cy + sinf(a) * sp * f + 50.f * ag * ag;
            };
            float x, y, px, py; pos(age, x, y); pos(age > .06f ? age - .06f : 0, px, py);
            float lf = 1 - age / life, r, g, bl;
            ImGui::ColorConvertHSVtoRGB(fmodf(hue + Hs(b * 131 + i) * .12f, 1.f), .85f, 1.f, r, g, bl);
            ImU32 col = C((int)(r * 255), (int)(g * 255), (int)(bl * 255), lf);
            v.Line(px, py, x, y, col, 2.f);
        }
    }
}

// =========================== ARQUIBANCADAS ===========================
inline void Stands(V& v, float t, float dens) {
    const int N = 64;
    for (int i = 0; i < N; i++) {                      // fundo + teto em tiras (acompanha a curva)
        float x0 = i * W / N, x1 = (i + 1) * W / N, xm = (x0 + x1) * .5f, ry = roofY(xm);
        v.RectG(x0, ry, x1 + 1, HOR, C(23, 18, 48), C(23, 18, 48), C(10, 8, 24), C(10, 8, 24));
        float top = ry - 40 - sinf(PI * xm / W) * 12;
        v.RectG(x0, top, x1 + 1, ry, C(5, 4, 13), C(5, 4, 13), C(21, 17, 44), C(21, 17, 44));
    }
    for (float y = TOP + 10; y < HOR - 20; y += 10) {  // fileiras de assentos
        float amp = y < 270 ? 26.f : 14.f;
        for (int i = 0; i < 24; i++) {
            float xa = i * W / 24, xb = (i + 1) * W / 24;
            v.Line(xa, y - sinf(PI * xa / W) * amp, xb, y - sinf(PI * xb / W) * amp, C(70, 55, 140, .3f), 1.f);
        }
    }
    for (int i = 0; i <= 12; i++) {                    // corredores
        float xb = i * W / 12, xt = W / 2 + (xb - W / 2) * .86f;
        v.Line(xb, HOR, xt, roofY(xt) + 6, C(6, 4, 18, .9f), 7.f);
    }
    for (int i = 0; i < 32; i++) {                     // passarela iluminada
        float xa = i * W / 32, xb = (i + 1) * W / 32;
        float ya = 288 - sinf(PI * xa / W) * 20, yb = 288 - sinf(PI * xb / W) * 20;
        v.Line(xa, ya, xb, yb, C(5, 3, 15), 9.f);
        v.Line(xa, ya + 3, xb, yb + 3, C(255, 225, 150, .55f), 1.5f);
    }
    for (int i = 0; i < 40; i++) {                     // LED do teto
        float xa = i * W / 40, xb = (i + 1) * W / 40;
        v.Line(xa, roofY(xa), xb, roofY(xb), C(255, 217, 138, .22f), 9.f);
        v.Line(xa, roofY(xa), xb, roofY(xb), C(255, 241, 196), 3.f);
    }

    // torcida (posicoes e cores vem de um hash, entao nao precisa guardar nada)
    struct Tier { float r0; int rows; float gap, s, amp; int n; };
    const Tier tiers[2] = {{TOP + 14, 7, 10.2f, 1.7f, 26, 200}, {300, 7, 10.4f, 2.4f, 14, 150}};
    static const int RED[4][3] = {{230, 57, 70}, {255, 90, 95}, {181, 23, 42}, {255, 255, 255}};
    static const int BLU[4][3] = {{76, 201, 240}, {58, 134, 255}, {29, 78, 216}, {255, 255, 255}};
    static const int MIX[6][3] = {{255, 209, 102}, {199, 125, 255}, {42, 157, 143}, {244, 162, 97}, {255, 255, 255}, {224, 224, 255}};
    static const int SKN[5][3] = {{241, 194, 125}, {198, 134, 66}, {141, 85, 36}, {224, 172, 105}, {255, 219, 172}};
    uint32_t id = 0;
    for (int ti = 0; ti < 2; ti++) {
        const Tier& T = tiers[ti]; int n = (int)(T.n * dens);
        for (int r = 0; r < T.rows; r++) for (int i = 0; i < n; i++) {
            id++;
            float x = (i + .15f + .7f * Hs(id * 5 + 1)) * (W / n);
            float y = T.r0 + r * T.gap + (Hs(id * 5 + 2) - .5f) * 2.4f - sinf(PI * x / W) * T.amp;
            float sz = T.s * (.9f + .25f * Hs(id * 5 + 3)) * (T.n / (float)n > 1 ? 1.f + .35f * (1.f / dens - 1.f) : 1.f);
            float p = Hs(id * 5 + 4) * TAU, w = 2 + Hs(id * 5 + 5) * 4;
            float wave = fmaxf(0.f, sinf(x * .006f - t * 1.9f));
            float lift = wave * sz * 1.8f + fmaxf(0.f, sinf(t * w + p)) * .5f;
            const int* c;
            float q = Hs(id * 5 + 6);
            if (q < .12f) c = MIX[(int)(Hs(id * 5 + 7) * 6) % 6];
            else if (x < W * .36f) c = RED[(int)(Hs(id * 5 + 7) * 4) % 4];
            else if (x > W * .64f) c = BLU[(int)(Hs(id * 5 + 7) * 4) % 4];
            else c = MIX[(int)(Hs(id * 5 + 7) * 6) % 6];
            v.Rect(x, y - lift, x + sz, y - lift + sz * 1.5f, C(c[0], c[1], c[2], .9f));
            if (ti == 1 || sz > 1.9f) {
                const int* sk = SKN[(int)(Hs(id * 5 + 8) * 5) % 5];
                v.Rect(x + sz * .1f, y - lift - sz * .85f, x + sz * .9f, y - lift - sz * .05f, C(sk[0], sk[1], sk[2]));
            }
        }
    }
    // bandeiras
    for (int i = 0; i < 14; i++) {
        float x = 40 + Hs(i * 7 + 1) * 1200, y = 210 + Hs(i * 7 + 2) * 135, ph = Hs(i * 7 + 3) * TAU;
        float sz = Hs(i * 7 + 4) < .4f ? 1.6f : 1.f;
        float px = x + sinf(t * 2 + ph) * 3, py = y - 34 * sz, wl = 24 * sz, wh = 13 * sz;
        v.Line(x, y, px, py, C(220, 220, 220), 1.5f);
        ImU32 c1 = x < W / 2 ? C(230, 57, 70) : C(58, 134, 255);
        for (int j = 0; j < 8; j++) {
            float xa = px + j / 8.f * wl, xb = px + (j + 1) / 8.f * wl;
            float ya = py + sinf(j * .9f - t * 7 + ph) * 3 * (j / 8.f), yb = py + sinf((j + 1) * .9f - t * 7 + ph) * 3 * ((j + 1) / 8.f);
            v.Quad(xa, ya, xb, yb, xb, yb + wh, xa, ya + wh, c1);
            v.Quad(xa, ya + wh * .4f, xb, yb + wh * .4f, xb, yb + wh * .6f, xa, ya + wh * .6f, C(255, 255, 255));
        }
    }
    // luzes de celular
    for (int i = 0; i < 90; i++) {
        float x = 10 + Hs(i * 5 + 1) * (W - 20), y = TOP + 20 + Hs(i * 5 + 2) * (HOR - TOP - 60);
        float a = fmaxf(0.f, sinf(t * (1 + Hs(i * 5 + 3) * 3) + Hs(i * 5 + 4) * TAU));
        if (a < .2f) continue;
        v.Circle(x, y, 4.f, C(210, 235, 255, a * .25f)); v.Circle(x, y, 1.6f, C(235, 245, 255, a));
    }
    // flashes de camera
    for (int i = 0; i < 26; i++) {
        float ph = t * .9f + Hs(i * 3 + 500) * 7.f; int n = (int)floorf(ph); float f = ph - n;
        float x = 30 + Hs(i * 977 + n * 13 + 1) * (W - 60), y = TOP + 20 + Hs(i * 977 + n * 13 + 2) * (HOR - TOP - 50);
        float a = 1 - f, r = 5 + 15 * f;
        v.Circle(x, y, r, C(255, 255, 255, a * .25f)); v.Circle(x, y, r * .4f, C(255, 255, 255, a * .8f));
        v.Line(x - r * 1.3f, y, x + r * 1.3f, y, C(255, 255, 255, a * .8f), 1.f);
        v.Line(x, y - r * 1.3f, x, y + r * 1.3f, C(255, 255, 255, a * .8f), 1.f);
    }
    // nevoa de distancia
    v.RectG(0, TOP - 30, W, HOR - 90, C(15, 10, 40, .55f), C(15, 10, 40, .55f), C(15, 10, 40, .1f), C(15, 10, 40, .1f));
}

inline void Towers(V& v) {
    for (int sd = -1; sd <= 1; sd += 2) {
        float x = sd < 0 ? 100.f : W - 100.f, top = 66;
        v.Rect(x - 6, top + 36, x + 6, HOR, C(14, 11, 32));
        v.Rect(x - 54, top, x + 54, top + 40, C(26, 21, 56), 6);
        for (int r = 0; r < 2; r++) for (int c = 0; c < 6; c++) v.Circle(x - 42 + c * 17, top + 11 + r * 17, 5.f, C(255, 251, 230));
    }
}
inline void Lights(V& v, float t) {
    for (int sd = -1; sd <= 1; sd += 2) {
        float x = sd < 0 ? 100.f : W - 100.f, top = 66, sway = sinf(t * .5f + sd) * 30;
        const float offs[2] = {100, 330}, bws[2] = {150, 110}, als[2] = {.30f, .22f};
        for (int b = 0; b < 2; b++) {
            float tx = W / 2 + sd * offs[b] + sway, ty = Hh + 30;
            for (int k = 0; k < 5; k++) {                          // varias camadas = borda suave
                float f = 1.f - k * .17f, bw = bws[b] * f;
                v.Quad(x - 26 * f, top + 40, x + 26 * f, top + 40, tx + bw, ty, tx - bw, ty, C(255, 246, 205, als[b] * .22f));
            }
        }
        float pul = .85f + .15f * sinf(t * 3 + sd);
        for (int k = 0; k < 7; k++) v.Circle(x, top + 20, (14 + k * 20) * pul, C(255, 240, 190, .13f - k * .015f));
        for (int i = 0; i < 6; i++) {
            float a = i * PI / 6 + t * .05f, Ln = (i % 2 ? 90.f : 140.f) * pul;
            v.Line(x - cosf(a) * Ln, top + 20 - sinf(a) * Ln, x + cosf(a) * Ln, top + 20 + sinf(a) * Ln, C(255, 250, 225, .45f), 2.f);
        }
    }
}

// ============================== GRAMADO ==============================
inline void Boards(V& v, float t) {
    const float y0 = HOR - 22;
    v.Rect(-40, y0, 1320, HOR, C(5, 3, 15));
    v.dl->PushClipRect(v.P(0, y0), v.P(W, HOR), true);
    static const char* msg[6] = {"TATICA", "GOL!", "CAMPEAO", "ELITE", "GLORIA", "TITULO"};
    static const int col[5][3] = {{255, 59, 92}, {76, 201, 240}, {255, 209, 102}, {124, 255, 107}, {199, 125, 255}};
    const float seg = 210, off = fmodf(t * 80, seg); const int base = (int)floorf(t * 80 / seg);
    for (int i = -1; i < 8; i++) {
        int idx = ((i + base) % 30 + 30) % 30; const int* c = col[idx % 5];
        char buf[32]; snprintf(buf, sizeof buf, "%s  *", msg[idx % 6]);
        float x = i * seg - off + 12;
        TextC(v, v.ft, 15.f, x + 50, y0 + 11, buf, C(c[0], c[1], c[2]), 1.f);
    }
    v.dl->PopClipRect();
    v.Rect(-40, y0, 1320, y0 + 1.5f, C(255, 255, 255, .5f));
    v.RectG(-40, HOR, 1320, HOR + 18, C(255, 255, 255, .12f), C(255, 255, 255, .12f), C(255, 255, 255, 0), C(255, 255, 255, 0));
}
inline void Pitch(V& v, float t) {
    const int N = 14;
    for (int i = -1; i < N; i++) {
        float u0 = fmaxf(0.f, (float)i / N), u1 = fminf(1.f, (i + 1.f) / N);
        float y0 = HOR + (Hh - HOR) * u0 * u0, y1 = HOR + (Hh - HOR) * u1 * u1;
        float sh = sinf(t * .6f + i) * .015f * 255;
        int r = (i % 2 == 0) ? 30 : 38, g = (i % 2 == 0) ? 128 : 156, b = (i % 2 == 0) ? 54 : 66;
        ImU32 cb = C((int)(r + sh), (int)(g + sh), b);
        ImU32 ct = C((int)((r + sh) * .88f), (int)((g + sh) * .88f), (int)(b * .88f));
        v.RectG(-40, y0, 1320, y1 + 1, ct, ct, cb, cb);
    }
    for (int i = 0; i < 700; i++) {                    // textura da grama
        float u = Hs(i * 3 + 1), y = HOR + (Hh - HOR) * u * u, x = Hs(i * 3 + 2) * W;
        v.Rect(x, y, x + 1 + u * 1.5f, y + 2 + u * 14, Hs(i * 3 + 3) < .5f ? C(255, 255, 255, .05f) : C(0, 30, 0, .09f));
    }
    v.RectG(-40, HOR, 1320, HOR + 117, C(0, 25, 10, .6f), C(0, 25, 10, .6f), C(0, 0, 0, 0), C(0, 0, 0, 0));
    v.RectG(-40, HOR + 117, 1320, Hh + 10, C(0, 0, 0, 0), C(0, 0, 0, 0), C(0, 0, 0, .45f), C(0, 0, 0, .45f));
    // linhas
    ImU32 wc = C(255, 255, 255, .85f); float cy = HOR + (Hh - HOR) * .34f;
    v.Line(-40, cy, 1320, cy, wc, 3.f);
    for (int i = 0; i < 48; i++) {
        float a = TAU * i / 48, b = TAU * (i + 1) / 48;
        v.Line(W / 2 + cosf(a) * 190, cy + sinf(a) * 52, W / 2 + cosf(b) * 190, cy + sinf(b) * 52, wc, 3.f);
    }
    v.Ellipse(W / 2, cy, 6, 3, C(255, 255, 255));
    v.Line(W / 2 - 230, HOR, W / 2 - 280, HOR + 44, wc, 2.f); v.Line(W / 2 - 280, HOR + 44, W / 2 + 280, HOR + 44, wc, 2.f); v.Line(W / 2 + 280, HOR + 44, W / 2 + 230, HOR, wc, 2.f);
    v.Line(W / 2 - 100, HOR, W / 2 - 118, HOR + 17, wc, 2.f); v.Line(W / 2 - 118, HOR + 17, W / 2 + 118, HOR + 17, wc, 2.f); v.Line(W / 2 + 118, HOR + 17, W / 2 + 100, HOR, wc, 2.f);
    // gol ao fundo
    for (int x = -54; x <= 54; x += 7) v.Line(W / 2 + x, HOR - 46, W / 2 + x, HOR - 22, C(255, 255, 255, .22f), 1.f);
    for (int y = -46; y <= -22; y += 6) v.Line(W / 2 - 54, HOR + y, W / 2 + 54, HOR + y, C(255, 255, 255, .22f), 1.f);
    v.Line(W / 2 - 54, HOR - 46, W / 2 + 54, HOR - 46, C(255, 255, 255, .95f), 2.5f);
    v.Line(W / 2 - 54, HOR - 46, W / 2 - 54, HOR - 22, C(255, 255, 255, .95f), 2.5f);
    v.Line(W / 2 + 54, HOR - 46, W / 2 + 54, HOR - 22, C(255, 255, 255, .95f), 2.5f);
    // poças de luz
    const float pools[3][3] = {{W * .27f, HOR + 140, 330}, {W * .73f, HOR + 140, 330}, {W / 2, HOR + 70, 260}};
    for (auto& p : pools) for (int k = 0; k < 6; k++) v.Ellipse(p[0], p[1], p[2] * (1 - k * .15f), p[2] * .32f * (1 - k * .15f), C(255, 255, 200, .035f), 0, 40);
}

// =============================== PESSOAS ===============================
struct Kit { int shirt[3], shirt2[3], shorts[3], sock[3], boot[3]; };
static const Kit kits[2] = {
    {{230, 57, 70}, {143, 10, 24}, {217, 219, 227}, {230, 57, 70}, {255, 209, 102}},
    {{58, 155, 240}, {10, 74, 154}, {11, 19, 43}, {58, 155, 240}, {124, 255, 107}}};
static const int HAIR[4][3] = {{43, 27, 14}, {15, 15, 15}, {107, 62, 26}, {217, 180, 74}};
#define KC(a, al) C((a)[0], (a)[1], (a)[2], al)

struct PersonOpt { float x, y, s; int dir; float ph; int team, num; bool coach; };

inline void Person(V& v, const PersonOpt& o) {
    const bool run = !o.coach; const Kit& k = kits[o.team];
    const float s = o.s, d = (float)o.dir, ph = o.ph;
    v.Ellipse(o.x, o.y + s, 38 * s, 8 * s, C(0, 0, 0, .4f));
    const float L1 = 44, L2 = 44, hipX = 0, hipY = -84;
    struct LG { float kx, ky, ax, ay, sh; } legs[2];
    for (int i = 0; i < 2; i++) {
        float th, sh;
        if (run) { float a = ph + i * PI; th = sinf(a) * 1.f + .05f; sh = th - (fmaxf(0.f, cosf(a)) * 1.7f + .15f); }
        else { th = i ? .1f : -.08f; sh = th; }
        float kx = hipX + L1 * sinf(th), ky = hipY + L1 * cosf(th);
        legs[i] = {kx, ky, kx + L2 * sinf(sh), ky + L2 * cosf(sh), sh};
    }
    const float dy = -7 - fmaxf(legs[0].ay, legs[1].ay) + (o.coach ? sinf(ph * .8f) * .6f : 0.f);
    auto Wp = [&](float lx, float ly) { return ImVec2(o.x + d * s * lx, o.y + s * (ly + dy)); };
    auto limb = [&](float x0, float y0, float x1, float y1, float w, ImU32 c) {
        ImVec2 a = Wp(x0, y0), b = Wp(x1, y1); v.Limb(a.x, a.y, b.x, b.y, w * s, c);
    };
    auto dot = [&](float lx, float ly, float r, ImU32 c) { ImVec2 p = Wp(lx, ly); v.Circle(p.x, p.y, r * s, c); };
    auto ell = [&](float lx, float ly, float rx, float ry, float rot, ImU32 c) {
        ImVec2 pts[16];
        for (int i = 0; i < 16; i++) {
            float a = TAU * i / 16, x = cosf(a) * rx, y = sinf(a) * ry;
            pts[i] = Wp(lx + x * cosf(rot) - y * sinf(rot), ly + x * sinf(rot) + y * cosf(rot));
        }
        v.Poly(pts, 16, c);
    };
    const float lean = run ? .17f + .03f * sinf(ph * 2) : .02f + .015f * sinf(ph);
    const float sx = hipX + 50 * sinf(lean), sy = hipY - 50 * cosf(lean);
    const float hx = sx + 26 * sinf(lean + .05f), hy = sy - 25 * cosf(lean);
    const ImU32 skin = C(232, 173, 124), skin2 = C(185, 132, 88);
    struct AR { float ex, ey, hx, hy; } arms[2];
    for (int i = 0; i < 2; i++) {
        float ua, fa;
        if (run) { float a = ph + i * PI + PI; ua = sinf(a) * .95f; fa = ua + 1.25f + cosf(a) * .35f; }
        else { ua = i ? .62f : .08f; fa = i ? 2.15f : .3f; }
        float ex = sx + 30 * sinf(ua), ey = sy + 4 + 30 * cosf(ua);
        arms[i] = {ex, ey, ex + 28 * sinf(fa), ey + 28 * cosf(fa)};
    }
    auto leg = [&](int i) {
        const LG& l = legs[i]; bool far = i == 1;
        if (run) {
            limb(hipX, hipY, l.kx, l.ky, 13, far ? skin2 : skin);
            limb(hipX, hipY, hipX + (l.kx - hipX) * .5f, hipY + (l.ky - hipY) * .5f, 18, far ? C(160, 162, 170) : KC(k.shorts, 1));
            limb(l.kx, l.ky, l.ax, l.ay, 10, far ? C(k.sock[0] / 2, k.sock[1] / 2, k.sock[2] / 2) : KC(k.sock, 1));
            ell(l.ax + 6, l.ay + 3, 12, 6, l.sh * .45f, C(16, 16, 24));
            ell(l.ax + 3, l.ay + 1, 4, 1.8f, l.sh * .45f, KC(k.boot, 1));
        } else {
            ImU32 c = far ? C(16, 22, 46) : C(27, 39, 80);
            limb(hipX, hipY, l.kx, l.ky, 17, c); limb(l.kx, l.ky, l.ax, l.ay, 15, c);
            ell(l.ax + 6, l.ay + 3, 13, 6, 0, C(8, 8, 8));
        }
    };
    auto arm = [&](int i) {
        const AR& a = arms[i];
        if (run) {
            limb(sx, sy + 4, a.ex, a.ey, 11, i ? KC(k.shirt2, 1) : KC(k.shirt, 1));
            limb(a.ex, a.ey, a.hx, a.hy, 7.5f, i ? skin2 : skin); dot(a.hx, a.hy, 4.5f, i ? skin2 : skin);
        } else {
            ImU32 c = i ? C(20, 27, 56) : C(27, 39, 80);
            limb(sx, sy + 4, a.ex, a.ey, 14, c); limb(a.ex, a.ey, a.hx, a.hy, 12, c); dot(a.hx, a.hy, 6, C(240, 184, 138));
        }
    };
    if (run) { arm(1); leg(1); } else { leg(1); arm(1); }

    // tronco (quadrilatero girado pela inclinacao)
    {
        const float cl = cosf(lean), sl = sinf(lean);
        auto T = [&](float cx, float cy) { return Wp(hipX + cx * cl - cy * sl, hipY + cx * sl + cy * cl); };
        auto quad = [&](float x0, float y0, float x1, float y1, ImU32 c) {
            ImVec2 p[4] = {T(x0, y0), T(x1, y0), T(x1, y1), T(x0, y1)}; v.Poly(p, 4, c);
        };
        if (run) {
            quad(-16, -56, 16, 4, KC(k.shirt, 1)); quad(-16, -56, -7, 4, KC(k.shirt2, .75f)); quad(5, -56, 16, 4, KC(k.shirt2, .55f));
            quad(-4, -54, 4, 2, C(255, 255, 255, .13f));
            ImVec2 col[3] = {T(-6, -56), T(6, -56), T(0, -47)}; v.Poly(col, 3, C(255, 255, 255));
            quad(-16, -3, 16, 19, KC(k.shorts, 1));
            ImVec2 nc = T(0, -24); char buf[8]; snprintf(buf, sizeof buf, "%d", o.num);
            float sz = v.L(17 * s); ImVec2 ts = v.ft->CalcTextSizeA(sz, FLT_MAX, 0.f, buf);
            ImVec2 sp = v.P(nc.x, nc.y); v.dl->AddText(v.ft, sz, ImVec2(sp.x - ts.x * .5f, sp.y - ts.y * .5f), C(255, 255, 255, .95f), buf);
        } else {
            quad(-18, -62, 18, 22, C(27, 39, 80)); quad(-18, -62, -7, 22, C(15, 21, 48, .8f)); quad(8, -62, 18, 22, C(15, 21, 48, .6f));
            ImVec2 sh[4] = {T(-8, -62), T(8, -62), T(3, -22), T(-3, -22)}; v.Poly(sh, 4, C(244, 244, 244));
            ImVec2 tie[5] = {T(-3, -58), T(3, -58), T(4, -30), T(0, -24), T(-4, -30)}; v.Poly(tie, 5, C(214, 40, 57));
            ImVec2 a = T(-8, -62), b = T(-2, -20), c = T(8, -62), e = T(2, -20);
            v.Line(a.x, a.y, b.x, b.y, C(10, 15, 34), 2.f * s); v.Line(c.x, c.y, e.x, e.y, C(10, 15, 34), 2.f * s);
        }
    }
    leg(0);
    // pescoco e cabeca
    limb(sx, sy, hx, hy + 6, 9, skin);
    dot(hx, hy, 13, skin);
    {
        const int* hc = o.coach ? nullptr : HAIR[o.num % 4];
        ImU32 hcol = o.coach ? C(58, 58, 66) : C(hc[0], hc[1], hc[2]);
        ImVec2 pts[16];
        for (int i = 0; i < 16; i++) { float a = PI * 1.02f + (PI * 1.06f) * i / 15; pts[i] = Wp(hx - 1.5f + cosf(a) * 13.5f, hy - 2 + sinf(a) * 13.5f); }
        v.Poly(pts, 16, hcol);
        if (o.coach) dot(hx + 3, hy + 6, 6, C(60, 45, 40, .3f));
        dot(hx + 7, hy - 1, 1.7f, C(26, 16, 16)); dot(hx - 3, hy + 1, 3, skin2);
    }
    arm(0);
    if (o.coach) {                                           // tablet brilhando
        const AR& a = arms[0]; const float cr = cosf(-.35f), sr = sinf(-.35f);
        auto T = [&](float cx, float cy) { return Wp(a.hx + cx * cr - cy * sr, a.hy + cx * sr + cy * cr); };
        ImVec2 c0 = T(12, -10); ImVec2 cs = v.P(c0.x, c0.y);
        for (int i = 0; i < 4; i++) v.Circle(c0.x, c0.y, (22 + i * 14) * s, C(76, 201, 240, .07f));
        ImVec2 frame[4] = {T(-3, -26), T(25, -26), T(25, 8), T(-3, 8)}; v.Poly(frame, 4, C(11, 15, 28));
        ImVec2 scr[4] = {T(-1, -24), T(23, -24), T(23, 6), T(-1, 6)}; v.Poly(scr, 4, C(30, 120, 220));
        ImVec2 pts[4] = {T(3, -6), T(8, -14), T(13, -9), T(19, -19)};
        for (int i = 0; i < 3; i++) v.Line(pts[i].x, pts[i].y, pts[i + 1].x, pts[i + 1].y, C(255, 255, 255, .85f), 1.5f * s);
        (void)cs;
        dot(a.hx + 1, a.hy - 1, 6, C(240, 184, 138));
    }
}

struct PL { int team; float cx, cy, ax, ay, w, p; int n; };
static const PL players[12] = {
    {0, 300, 520, 170, 60, .55f, 0.0f, 10}, {0, 640, 470, 300, 50, .40f, 1.7f, 9}, {0, 980, 540, 190, 70, .50f, 3.1f, 7}, {0, 520, 430, 230, 25, .45f, 4.4f, 4},
    {1, 420, 590, 260, 40, .48f, 2.2f, 5}, {1, 860, 455, 260, 35, .52f, 5.0f, 8}, {1, 760, 600, 300, 40, .42f, .9f, 3}, {1, 180, 445, 120, 25, .60f, 3.8f, 6},
    {0, 1100, 440, 110, 22, .50f, 2.6f, 11}, {1, 560, 520, 200, 45, .38f, 5.6f, 2}, {0, 380, 640, 230, 30, .44f, 1.1f, 8}, {1, 940, 640, 190, 30, .46f, 4.1f, 9}};
struct Pos { float x, y; int dir; };
inline Pos posOf(const PL& p, float t) {
    float a = t * p.w + p.p, dx = cosf(a) * p.ax * p.w;
    return {p.cx + p.ax * sinf(a), p.cy + p.ay * sinf(a * 1.3f + 1), dx >= 0 ? 1 : -1};
}
inline void BallAt(V& v, float x, float y, float r, float rot) {
    v.Circle(x, y, r, C(235, 235, 242)); v.Circle(x - r * .25f, y - r * .25f, r * .55f, C(255, 255, 255, .6f));
    v.Circle(x, y, r * .3f, C(28, 28, 36));
    for (int i = 0; i < 5; i++) { float a = rot + i * TAU / 5; v.Circle(x + cosf(a) * r * .62f, y + sinf(a) * r * .62f, r * .22f, C(28, 28, 36)); }
}
inline void Field(V& v, float t) {
    struct It { int i; float y; } order[12];
    for (int i = 0; i < 12; i++) order[i] = {i, posOf(players[i], t).y};
    for (int a = 1; a < 12; a++) { It k = order[a]; int b = a - 1; while (b >= 0 && order[b].y > k.y) { order[b + 1] = order[b]; b--; } order[b + 1] = k; }
    for (int n = 0; n < 12; n++) {
        const PL& p = players[order[n].i]; Pos q = posOf(p, t);
        Person(v, {q.x, q.y, depth(q.y) * .95f, q.dir, t * 8 + p.p * 3, p.team, p.n, false});
    }
    // bola passando entre jogadores
    const float period = 2.6f; int i = (int)floorf(t / period); float f = fmodf(t, period) / period;
    Pos a = posOf(players[i % 12], t), b = posOf(players[(i * 3 + 1) % 12], t);
    float e = f < .25f ? 0.f : (f - .25f) / .75f, ease = e * e * (3 - 2 * e);
    float x = a.x + (b.x - a.x) * ease + (e == 0 ? a.dir * 22.f : 0.f) * (1 - ease);
    float gy = a.y + (b.y - a.y) * ease;
    float h = sinf(ease * PI) * 100 + (e == 0 ? fabsf(sinf(t * 14)) * 7 : 0.f), s = depth(gy);
    v.Ellipse(x, gy, 13 * s, 4 * s, C(0, 0, 0, .4f));
    BallAt(v, x, gy - h * s - 9 * s, 10 * s, t * 9);
}
inline void Foreground(V& v, float t) {
    float hx = 250 + sinf(t * .8f) * 16;
    for (int i = 0; i < 9; i++) {                                     // linhas de velocidade
        float yy = 430 + i * 28 + sinf(i * 7.f) * 6, off = fmodf(t * 720 + i * 131, 380.f), L = 60.f + (i % 3) * 40;
        float x = hx - 80 - off, al = (1 - off / 380) * .3f;
        v.RectG(x, yy, x + L, yy + 2, C(255, 255, 255, 0), C(255, 255, 255, al), C(255, 255, 255, al), C(255, 255, 255, 0));
    }
    float ph = t * 9, s = 2.05f, hy = 690;
    Person(v, {hx, hy, s, 1, ph, 0, 10, false});
    float bx = hx + s * (62 + 24 * fabsf(sinf(ph / 2)));
    v.Ellipse(bx, hy + 2, 22, 6, C(0, 0, 0, .4f));
    BallAt(v, bx, hy - 16 - fabsf(sinf(ph / 2 + .3f)) * 14, 17, t * 12);
    Person(v, {1090, 696, 2.1f, -1, t, 0, 0, true});                  // tecnico
}
inline void Confetti(V& v, float t) {
    static const int cc[6][3] = {{255, 209, 102}, {230, 57, 70}, {76, 201, 240}, {255, 255, 255}, {199, 125, 255}, {124, 255, 107}};
    for (int i = 0; i < 80; i++) {
        float vy = (.7f + Hs(i * 9 + 1) * 1.5f) * 60.f;
        float y = fmodf(Hs(i * 9 + 2) * (Hh + 20) + t * vy, Hh + 20) - 10;
        float x = Hs(i * 9 + 3) * W + sinf(t * 1.5f + Hs(i * 9 + 4) * TAU) * 24;
        float r = Hs(i * 9 + 5) * TAU + t * (2 + Hs(i * 9 + 6) * 5);
        float w = 5 + Hs(i * 9 + 7) * 4, h = (3 + Hs(i * 9 + 8) * 2) * fabsf(cosf(r * 2));
        float c = cosf(r), sn = sinf(r);
        auto Q = [&](float lx, float ly) { return ImVec2(x + lx * c - ly * sn, y + lx * sn + ly * c); };
        ImVec2 p[4] = {Q(-w / 2, -h / 2), Q(w / 2, -h / 2), Q(w / 2, h / 2), Q(-w / 2, h / 2)};
        const int* col = cc[i % 6]; v.Poly(p, 4, C(col[0], col[1], col[2], .85f));
    }
}

// ================================ TITULO ================================
inline void Shield(V& v, float cx, float cy, float sz, float t) {
    auto build = [&](float k, ImVec2* out) {
        int n = 0; auto add = [&](float x, float y) { out[n++] = ImVec2(cx + x * k * sz, cy + y * k * sz); };
        add(-.8f, -.9f); add(.8f, -.9f); add(.8f, .1f);
        for (int i = 1; i <= 8; i++) { float u = i / 8.f, a = (1 - u) * (1 - u), b = 2 * u * (1 - u), c = u * u; add(a * .8f + b * .8f + c * 0, a * .1f + b * .72f + c * 1); }
        for (int i = 1; i <= 8; i++) { float u = i / 8.f, a = (1 - u) * (1 - u), b = 2 * u * (1 - u), c = u * u; add(a * 0 + b * -.8f + c * -.8f, a * 1 + b * .72f + c * .1f); }
        return n;
    };
    ImVec2 p[40];
    for (int k = 0; k < 6; k++) { int n = build(1.f + k * .06f, p); v.Poly(p, n, C(255, 200, 60, .06f)); }   // brilho externo
    int n = build(1.f, p); v.Poly(p, n, C(224, 164, 28));
    ImVec2 q[40]; n = build(.9f, q); v.Poly(q, n, C(255, 232, 130, .0f));
    n = build(.82f, p); v.Poly(p, n, C(18, 32, 78));
    n = build(.82f, p);
    v.Tri(cx - .66f * sz, cy + .15f * sz, cx - .66f * sz, cy - .15f * sz, cx + .66f * sz, cy - .6f * sz, C(214, 40, 57));
    v.Tri(cx - .66f * sz, cy + .15f * sz, cx + .66f * sz, cy - .6f * sz, cx + .66f * sz, cy - .3f * sz, C(214, 40, 57));
    v.Circle(cx, cy + .2f * sz, .36f * sz, C(255, 255, 255)); v.Circle(cx, cy + .2f * sz, .13f * sz, C(17, 17, 17));
    for (int i = 0; i < 5; i++) { float a = i * TAU / 5 - 1.57f; v.Circle(cx + cosf(a) * .27f * sz, cy + .2f * sz + sinf(a) * .27f * sz, .07f * sz, C(17, 17, 17)); }
    for (int i = -1; i <= 1; i++) {                                 // estrelas
        float sx = cx + i * .3f * sz, sy = cy + (-.62f + fabsf((float)i) * .06f) * sz, r = .1f * sz;
        ImVec2 st[10]; for (int j = 0; j < 10; j++) { float a = -PI / 2 + j * PI / 5, rr = j % 2 ? r * .45f : r; st[j] = ImVec2(sx + cosf(a) * rr, sy + sinf(a) * rr); }
        for (int j = 0; j < 10; j++) v.Tri(sx, sy, st[j].x, st[j].y, st[(j + 1) % 10].x, st[(j + 1) % 10].y, C(255, 210, 74));
    }
    // brilho que passa
    float sxs = ((fmodf(t * .5f, 2.2f)) - 1.1f) * sz * 2;
    v.Quad(cx + sxs - .12f * sz, cy - .9f * sz, cx + sxs + .12f * sz, cy - .9f * sz, cx + sxs + .02f * sz, cy + .9f * sz, cx + sxs - .22f * sz, cy + .9f * sz, C(255, 255, 255, .0f));
}
inline void Sparkle(V& v, float x, float y, float r, float a) {
    v.Circle(x, y, r, C(255, 255, 255, a * .15f)); v.Circle(x, y, r * .45f, C(255, 255, 255, a * .5f));
    v.Line(x - r * 1.6f, y, x + r * 1.6f, y, C(255, 255, 255, a), 2.f); v.Line(x, y - r * 1.6f, x, y + r * 1.6f, C(255, 255, 255, a), 2.f);
}
inline void Title(V& v, const Config& cfg, float t) {
    const float cx = W / 2, cy = 176.f;
    float e = easeOut((t - .5f) / 1.1f); if (e <= 0) return;
    for (int i = 0; i < 14; i++) {                                             // raios de luz
        float a = i * TAU / 14 + t * .08f;
        v.Tri(cx, cy, cx + cosf(a - .055f) * 520, cy + sinf(a - .055f) * 520, cx + cosf(a + .055f) * 520, cy + sinf(a + .055f) * 520, C(255, 215, 120, .07f * e));
    }
    for (int k = 0; k < 8; k++) v.Ellipse(cx, cy + 30, 440 * (1 - k * .1f), 200 * (1 - k * .1f), C(5, 3, 20, .09f * e), 0, 40);   // escurece atras
    Shield(v, cx, 64 - (1 - e) * 40, 44, t);

    const float size = 116, sp = 6;
    const float sc = 1 + (1 - e) * (1 - e) * 1.4f;
    ImFont* f = v.tt; const float S = size * sc, ay = cy;
    for (int i = 12; i > 0; i--) TextC(v, f, S, cx, ay, cfg.titulo, C(110 - i * 6, 42 - i * 2, 12, e), sp * sc, 0, (float)i);     // extrusao
    for (int a = 0; a < 12; a++) {                                                                                                  // contorno
        float ox = cosf(a * TAU / 12) * 4.5f, oy = sinf(a * TAU / 12) * 4.5f;
        TextC(v, f, S, cx, ay, cfg.titulo, C(42, 12, 0, e), sp * sc, ox, oy);
    }
    v.dl->PushClipRect(v.P(0, ay - 80), v.P(W, ay + 2), true);                                                                     // metade de cima (clara)
    TextC(v, f, S, cx, ay, cfg.titulo, C(255, 224, 102, e), sp * sc);
    v.dl->PopClipRect();
    v.dl->PushClipRect(v.P(0, ay + 2), v.P(W, ay + 80), true);                                                                     // metade de baixo (laranja)
    TextC(v, f, S, cx, ay, cfg.titulo, C(255, 120, 0, e), sp * sc);
    v.dl->PopClipRect();
    float sx = (fmodf(t * .38f, 1.7f) - .35f) * 760 - 380 + cx;                                                                    // brilho que passa
    v.dl->PushClipRect(v.P(sx - 45, ay - 80), v.P(sx + 45, ay + 80), true);
    TextC(v, f, S, cx, ay, cfg.titulo, C(255, 255, 255, .85f * e), sp * sc);
    v.dl->PopClipRect();
    for (int i = 0; i < 6; i++) {
        float a = fmaxf(0.f, sinf(t * 2.2f + i * 1.7f)); if (a < .3f) continue;
        Sparkle(v, cx - 250 + i * 100 + sinf(i * 9.f) * 20, cy - 40 + fmodf(i * 37.f, 70.f), 12 * a, a * e);
    }
    float e2 = easeOut((t - 1.3f) / 1.f);                                                                                          // subtitulo
    if (e2 > 0) {
        float yy = cy + 86 + (1 - e2) * 16, size2 = v.L(22.f), tw = TextWidth(v.ft, size2, cfg.subtitulo, v.L(7.f)) / (v.s * v.zoom);
        v.dl->AddRectFilled(v.P(cx - tw / 2 - 26, yy - 19), v.P(cx + tw / 2 + 26, yy + 19), C(20, 14, 60, .9f * e2), v.L(19));
        v.dl->AddRect(v.P(cx - tw / 2 - 26, yy - 19), v.P(cx + tw / 2 + 26, yy + 19), C(255, 215, 100, .8f * e2), v.L(19), 0, v.L(1.5f));
        TextC(v, v.ft, 22.f, cx, yy, cfg.subtitulo, C(255, 255, 255, e2), 7.f);
    }
}
inline void Prompt(V& v, const Config& cfg, float t) {
    float e = easeOut((t - 2.2f) / 1.f); if (e <= 0) return;
    float a = e * (.5f + .5f * fabsf(sinf(t * 2.2f)));
    float tw = TextWidth(v.ft, v.L(18.f), cfg.chamada, v.L(3.f)) / (v.s * v.zoom);
    v.dl->AddRectFilled(v.P(W / 2 - tw / 2 - 28, Hh - 62), v.P(W / 2 + tw / 2 + 28, Hh - 22), C(0, 0, 0, .55f * e), v.L(20));
    v.dl->AddRect(v.P(W / 2 - tw / 2 - 28, Hh - 62), v.P(W / 2 + tw / 2 + 28, Hh - 22), C(255, 255, 255, .6f * a), v.L(20), 0, v.L(1.5f));
    TextC(v, v.ft, 18.f, W / 2, Hh - 42, cfg.chamada, C(255, 255, 255, a), 3.f);
}

} // namespace detail

// =============================== PRINCIPAL ===============================
inline void Desenhar(ImDrawList* dl, ImVec2 pos, ImVec2 size, float t, const Config& cfg = Config()) {
    using namespace detail;
    const float s = fminf(size.x / W, size.y / Hh);
    const ImVec2 o(pos.x + (size.x - W * s) * .5f, pos.y + (size.y - Hh * s) * .5f);
    const ImVec2 o2(o.x + W * s, o.y + Hh * s);
    dl->PushClipRect(pos, ImVec2(pos.x + size.x, pos.y + size.y), true);
    dl->AddRectFilled(pos, ImVec2(pos.x + size.x, pos.y + size.y), IM_COL32(0, 0, 0, 255));
    dl->PushClipRect(o, o2, true);

    V v; v.dl = dl; v.o = o; v.s = s;
    v.ft = cfg.fonteTexto ? cfg.fonteTexto : ImGui::GetFont();
    v.tt = cfg.fonteTitulo ? cfg.fonteTitulo : v.ft;
    const float dens = cfg.densidadeTorcida < .3f ? .3f : (cfg.densidadeTorcida > 1.f ? 1.f : cfg.densidadeTorcida);

    const float zoom = 1.045f + .07f * (1 - easeOut(t / 4.5f));
    const float px = sinf(t * .3f) * 14, py = sinf(t * .42f) * 4;
    auto layer = [&](float k) { v.zoom = zoom; v.pan = ImVec2(px * k, py * k); };

    layer(.15f); Sky(v, t);
    layer(.45f); Stands(v, t, dens); Towers(v); Boards(v, t);
    layer(.6f);  Pitch(v, t); Lights(v, t);
    layer(.85f); Field(v, t);
    layer(1.5f); Foreground(v, t);
    layer(2.f);  Confetti(v, t);

    // vinheta (bordas escuras)
    v.zoom = 1; v.pan = ImVec2(0, 0);
    const ImU32 dk = IM_COL32(0, 0, 12, 170), cl = IM_COL32(0, 0, 12, 0);
    dl->AddRectFilledMultiColor(o, ImVec2(o2.x, o.y + 160 * s), dk, dk, cl, cl);
    dl->AddRectFilledMultiColor(ImVec2(o.x, o2.y - 160 * s), o2, cl, cl, dk, dk);
    dl->AddRectFilledMultiColor(o, ImVec2(o.x + 220 * s, o2.y), dk, cl, cl, dk);
    dl->AddRectFilledMultiColor(ImVec2(o2.x - 220 * s, o.y), o2, cl, dk, dk, cl);

    v.pan = ImVec2(px * .3f, py * .3f);
    Title(v, cfg, t);
    v.pan = ImVec2(0, 0);
    Prompt(v, cfg, t);

    float fl = t > 1.5f ? clamp01(1 - (t - 1.5f) * 3.5f) : 0.f;                       // clarao do impacto
    if (fl > 0) dl->AddRectFilled(o, o2, C(255, 240, 200, fl * .5f));
    float fa = clamp01(1 - t / 1.1f);                                                  // fade de entrada
    if (fa > 0) dl->AddRectFilled(o, o2, C(0, 0, 0, fa));

    dl->PopClipRect(); dl->PopClipRect();
}

} // namespace Capa
