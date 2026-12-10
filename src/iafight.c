/* =============================================================================
 * iafight.c - MODO IA FIGHT: luta 1x1 em visao lateral ("rinha de inteligencias").
 * Lutadores: ELIRA (sprites, atlas assets/sprites/iafight/elira_luta.png) e as IAs
 * CLAUDINHO, CODINHO e GRAVINHO (desenhadas com primitivas da raylib, sem logos).
 * Arcade: o jogador escolhe 1 dos 4 e enfrenta os outros 3 (a Elira e a chefe final
 * quando o jogador escolhe uma IA). Melhor de 3 rounds, CPU para qualquer lutador.
 * O estado do modo e privado; o main.c so roteia SCREEN_IAFIGHT (ver iafight.h).
 * ============================================================================= */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "iafight.h"

/* ------------------------------------------------------------------ utilitarios locais */
static float gt = 0; /* relogio das animacoes do modo */
static float EaseOut(float t) { t = Clamp(t, 0.0f, 1.0f); return 1 - (1 - t) * (1 - t); }
static float Rand01(void) { return GetRandomValue(0, 10000) / 10000.0f; }
/* triangulo em qualquer ordem de vertices (a raylib so desenha no sentido anti-horario) */
static void Tri(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    float cr = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (cr < 0) DrawTriangle(a, b, c, col);
    else DrawTriangle(a, c, b, col);
}
static void Quad(Vector2 a, Vector2 b, Vector2 c, Vector2 d, Color col) { Tri(a, b, c, col); Tri(a, c, d, col); }

/* paleta do modo */
#define C_BG ((Color){8, 10, 22, 255})
#define C_CYAN ((Color){96, 214, 240, 255})
#define C_AMBER ((Color){240, 194, 96, 255})
#define C_RED ((Color){230, 80, 84, 255})
#define C_WHITE ((Color){236, 240, 246, 255})
#define C_DIM ((Color){130, 146, 172, 255})
#define C_INK ((Color){10, 10, 18, 255})
#define C_GRAB ((Color){236, 120, 200, 255}) /* agarrao na tela de controles */
#define C_GREEN ((Color){70, 255, 150, 255})
#define C_VIOLET ((Color){128, 96, 255, 255})
#define C_TEAL ((Color){70, 226, 210, 255})

/* ------------------------------------------------------------------ texto (fonte do jogo, tamanho em pixels reais) */
static void Txt(const char *s, float x, float y, int px, Color c) { DrawTextEx(GetGameFont((float)px), s, (Vector2){roundf(x), roundf(y)}, (float)px, 1, c); }
static float TxtW(const char *s, int px) { return MeasureTextEx(GetGameFont((float)px), s, (float)px, 1).x; }
static void TxtC(const char *s, float cx, float y, int px, Color c) { Txt(s, cx - TxtW(s, px) / 2, y, px, c); }
static void TxtR(const char *s, float rx, float y, int px, Color c) { Txt(s, rx - TxtW(s, px), y, px, c); }
/* texto com contorno escuro (titulos sobre a arena) */
static void TxtO(const char *s, float cx, float y, int px, Color c, Color o)
{
    float w = TxtW(s, px), x = cx - w / 2;
    int k = px >= 40 ? 4 : 2;
    for (int dx = -k; dx <= k; dx += k)
        for (int dy = -k; dy <= k; dy += k)
            if (dx || dy) Txt(s, x + dx, y + dy, px, o);
    Txt(s, x, y, px, c);
}

/* ------------------------------------------------------------------ Elira: atlas de luta
   Gerado fora do repositorio a partir do pacote de sprites da Elira (grade logica 144x144, pixel art).
   O atlas guarda os pixels da arte; o jogo amplia com IAF_ELIRA_PIX em multiplos de 0,5 e filtro
   POINT. Escudo, rasteira e dano agachada ainda vem das fichas antigas (igualadas pela cabeca). */
#include "iafight_elira.h"
static Texture2D texElira;
static int EAFrame(int anim, int i)
{
    int n = EA_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return EA_FIRST[anim] + i;
}
/* Elira: sprites NOVOS (modo de teste). Atlas elira_luta_v2.png + tabela EF2 (iafight_elira_v2.h), na mesma
   escala logica. Os quadros novos tem indice EF2_BASE + n; o que nao tem arte nova segue no atlas atual.
   No treino, F4 alterna; IAF_ELIRA_SPRITES_NOVOS (constantes.h) liga em todos os modos. */
#include "iafight_elira_v2.h"
static Texture2D texElira2;
static bool eliraNovos = IAF_ELIRA_SPRITES_NOVOS;
#define EF2_BASE 1000
static bool EliraV2(void) { return eliraNovos && texElira2.id > 0; } /* sem o atlas novo, fica a atual */
static int E2Frame(int anim, int i)
{
    int n = E2_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return EF2_BASE + E2_FIRST[anim] + i;
}
static const EFrame *EFGet(int f, Texture2D *tex)
{
    if (f >= EF2_BASE) { *tex = texElira2; return &EF2[f - EF2_BASE]; }
    *tex = texElira;
    return &EF[f];
}
/* desenha o quadro f com os pes em (x, yFeet); espelha quando face < 0 */
static float EliraScale(float sc) { return fmaxf(0.5f, roundf(sc * IAF_ELIRA_PIX * 2) / 2); } /* pixel inteiro */
/* quadros HD do atlas novo (parada e chute pulando, indice >= E2_HD_FIRST) ja estao em px de tela: 1x na luta */
static float EliraFrameScale(int f, float sc) { return (f >= EF2_BASE + E2_HD_FIRST) ? EliraScale(sc) / IAF_ELIRA_PIX : EliraScale(sc) * IAF_ELIRA_ESCALA; }
static void DrawEF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    Texture2D tex;
    const EFrame *e = EFGet(f, &tex);
    sc = EliraFrameScale(f, sc);
    Rectangle src = {e->x, e->y, e->w, e->h};
    float w = e->w * sc, h = e->h * sc;
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), w, h};
    DrawTexturePro(tex, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(tex, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* efeitos (projetil/impacto): ancorados no centro */
static void DrawEFC(int f, Vector2 c, int face, float sc, Color tint)
{
    Texture2D tex;
    const EFrame *e = EFGet(f, &tex);
    sc = EliraFrameScale(f, sc);
    Rectangle src = {e->x, e->y, e->w, e->h};
    float ax = face > 0 ? e->ax : e->w - e->ax;
    if (face < 0) src.width = -src.width;
    DrawTexturePro(tex, src, (Rectangle){c.x - ax * sc, c.y - e->ay * sc, e->w * sc, e->h * sc}, (Vector2){0, 0}, 0, tint);
}

/* ------------------------------------------------------------------ personagens */
typedef enum { CH_ELIRA, CH_CLAUDINHO, CH_CODINHO, CH_GRAV, CH_IARA, CH_AURA, CH_LIA, CH_PROF, CH_N } CharId;
#define CH_MAIN 4 /* os 4 lutadores da grade; a Iara, a AURA_67 e a LIA (convidadas de colab, jogos parceiros) tem cartao COLAB;
                     o PROFUNDINHO (8o quadro) e lutador principal, sem o selo */
static const char *NAME[CH_N] = {"ELIRA", "CLAUDINHO", "CODINHO", "GRAVINHO", "IARA", "AURA_67", "LIA", "PROFUNDINHO"};
static const char *SPNAME[CH_N] = {"RAJADA TEMPORAL", "PRISMA REFLETOR", "DEPLOY FORÇADO", "POÇO GRAVITACIONAL", "CANTO DO RIO", "FALHA CRÍTICA", "PAPO ENCANTADO", "DRAGÃO DAS PROFUNDEZAS"};
static const char *SPDESC[CH_N] = {"Carrega o canhão e dispara um núcleo de plasma que atravessa e acerta 3 vezes.",
                                   "Escudo de raciocínio: reflete projéteis e responde golpes com um feixe de luz.",
                                   "Avança compilando: prende o oponente numa sequência de 4 golpes e um final.",
                                   "Abre um poço que puxa e ergue o oponente, depois o derruba no chão.",
                                   "Canta, vira a forma monstruosa e solta uma onda que avança e acerta 3 vezes.",
                                   "Some em glitch, reaparece colada no oponente e o rasga com garras e uma mordida.",
                                   "Discursa no celular flip: o balão encanta o oponente e ela finaliza com o fichário.",
                                   "Medita, a água sobe e ele parte numa voadora atrás de um dragão de água que morde."};
static const char *WINQ[CH_N] = {"\"A história não se reescreve sozinha. Eu reescrevo.\"",
                                 "\"Considerei todas as hipóteses. Esta era a melhor.\"",
                                 "\"Build concluída. Zero erros, zero avisos.\"",
                                 "\"Aqui em cima, quem decide a queda sou eu.\"",
                                 "\"O rio sempre leva de volta o que é dele.\"",
                                 "\"Erro fatal. Pressione qualquer tecla para chorar.\"",
                                 "\"Nem precisei terminar o discurso.\"",
                                 "\"Mente calma, punho firme. Obrigado pela luta.\""};
static const Color CHCOL[CH_N] = {{96, 214, 240, 255}, {222, 116, 76, 255}, {70, 255, 150, 255}, {150, 120, 255, 255}, {64, 178, 168, 255}, {255, 42, 75, 255}, {255, 63, 164, 255}, {56, 91, 221, 255}};

typedef enum { ST_IDLE, ST_WALK, ST_JUMP, ST_CROUCH, ST_BLOCK, ST_ATK, ST_HIT, ST_KO, ST_WIN, ST_LOSE, ST_DASH } FState;
/* AT_FWDH = frente + forte (soco longo, mais lento); AT_UPPER = cima + forte (uppercut anti-aereo) */
typedef enum { AT_NONE, AT_LIGHT, AT_HEAVY, AT_LOW, AT_AIR, AT_FWDH, AT_UPPER, AT_SPECIAL, AT_GRAB } AtkKind; /* AT_GRAB = agarrao */
typedef struct { float st, ac, rc, dmg, rx, top, h, stun, push; int type; } Atk; /* type: 0 meio, 1 baixo, 2 alto */
/* por lutador: -, fraco, forte, rasteira, aereo, soco longo (frente + forte), uppercut (cima + forte).
   O uppercut tem caixa alta (top grande): pega quem esta pulando por cima.
   Atordoamento do fraco (0,20 s) menor que preparo + recuperacao dele: jab atras de jab sem o cancelamento
   deixa o oponente livre antes do proximo acerto (sem loop). O combo pela janela segura o atordoamento (ChainStun).
   Dano do fraco (34 a 39) cerca de 25% abaixo do original: apertar so o fraco nao rende tanto quanto o forte. */
#define IRK(v) ((v) * IAF_IARA_ESCALA) /* medida da Iara em px da escala 1 -> px da luta */
static const Atk ATK[CH_N][AT_SPECIAL] = {
    /* Elira (guarda de 214 px, como a LIA): alcances medidos no atlas HD */
    [CH_ELIRA] = {{0}, {0.06f, 0.08f, 0.15f, 34, 125, 160, 55, 0.20f, 170, 0}, /* jab com a mao livre (punho ate 130; a estrela nao conta) */
                  {0.14f, 0.12f, 0.26f, 95, 125, 205, 105, 0.45f, 300, 0}, /* chute alto giratorio (HD): pe e arco ciano ate 125 px, de 100 a 205 px de altura */
                  {0.08f, 0.09f, 0.20f, 42, 135, 52, 50, 0.30f, 150, 1}, /* rasteira: a perna esticada rente ao chao (ate 137, na escala do agachar) */
                  {0.05f, 0.16f, 0.10f, 48, 155, 66, 50, 0.32f, 160, 2}, /* aereo (chute pulando HD): pe esticado dos quadros 4-5 ate 164 px a frente, de 18 a 66 px acima da linha */
                  {0.20f, 0.10f, 0.30f, 90, 150, 150, 80, 0.45f, 330, 0},  /* soco longo: canhao esticado e a onda de choque (ate 157) */
                  {0.08f, 0.14f, 0.32f, 80, 100, 330, 270, 0.50f, 120, 0}}, /* uppercut: canhao subindo em arco (ate 371 de altura) */
    [CH_CLAUDINHO] = {{0}, {0.07f, 0.08f, 0.15f, 39, 216, 100, 50, 0.20f, 170, 0}, /* alcances na ponta do desenho (6x), ~10 px antes */
                   {0.17f, 0.10f, 0.30f, 106, 165, 105, 60, 0.45f, 380, 0},   /* chute frontal */
                   {0.10f, 0.08f, 0.22f, 50, 135, 33, 33, 0.32f, 160, 1},     /* rasteira: o desenho desliza so ~110 px; alcance menor que o antigo */
                   {0.05f, 0.15f, 0.10f, 55, 190, 70, 60, 0.32f, 160, 2},     /* voadora: pe na ponta da diagonal, na altura dos pes */
                   {0.24f, 0.10f, 0.34f, 108, 480, 128, 54, 0.50f, 420, 0},   /* soco forte: o braco estica ate ~530 px */
                   {0.09f, 0.14f, 0.34f, 85, 175, 350, 250, 0.50f, 120, 0}}, /* uppercut: corpo e braco no alto (ate ~360 px) */
    [CH_CODINHO] = {{0}, {0.06f, 0.07f, 0.14f, 39, 180, 138, 64, 0.20f, 180, 0},  /* alcances na luva/tenis do sprite (2x) */
                  {0.20f, 0.10f, 0.32f, 120, 100, 186, 114, 0.48f, 330, 0}, /* chute alto */
                  {0.09f, 0.08f, 0.22f, 55, 200, 46, 42, 0.32f, 170, 1},    /* chute baixo */
                  {0.06f, 0.15f, 0.10f, 60, 106, 136, 128, 0.34f, 170, 2},  /* aereo: martelada com as duas luvas */
                  {0.22f, 0.10f, 0.32f, 105, 335, 128, 58, 0.48f, 330, 0},  /* soco longo elastico */
                  {0.09f, 0.13f, 0.34f, 80, 84, 348, 318, 0.50f, 120, 0}},  /* uppercut */
    [CH_GRAV] = {{0}, {0.07f, 0.08f, 0.14f, 36, 126, 140, 64, 0.20f, 160, 0}, /* alcances na ponta do golpe do sprite (2x) */
                 {0.16f, 0.10f, 0.28f, 92, 128, 160, 88, 0.44f, 300, 0},   /* chute */
                 {0.09f, 0.09f, 0.20f, 45, 122, 48, 45, 0.30f, 150, 1},    /* low kick */
                 {0.05f, 0.18f, 0.10f, 26, 112, 88, 112, 0.24f, 160, 2},   /* ground slam: de cima para baixo */
                 {0.20f, 0.10f, 0.30f, 65, 128, 152, 72, 0.44f, 320, 0},   /* heavy punch */
                 {0.08f, 0.14f, 0.32f, 32, 120, 256, 240, 0.50f, 120, 0}}, /* uppercut (heavy punch subindo) */
    /* Iara: alcance (rx), topo e altura da caixa em px da escala 1 (guarda de 210 px), vezes IAF_IARA_ESCALA */
    [CH_IARA] = {{0}, {0.07f, 0.08f, 0.15f, 36, IRK(103), IRK(162), IRK(49), 0.20f, 170, 0},  /* garra rapida: alcance nos riscos da garra */
                 {0.15f, 0.11f, 0.28f, 96, IRK(109), IRK(200), IRK(105), 0.45f, 320, 0},  /* golpe de cauda forte: arco alto */
                 {0.09f, 0.09f, 0.21f, 44, IRK(150), IRK(46), IRK(44), 0.30f, 150, 1},    /* chicote de agua rente ao chao (agachada) */
                 {0.05f, 0.16f, 0.10f, 55, IRK(102), IRK(88), IRK(88), 0.32f, 160, 2},  /* aereo: cauda chicoteando para baixo */
                 {0.21f, 0.10f, 0.30f, 88, IRK(150), IRK(175), IRK(70), 0.45f, 330, 0},   /* golpe longo: garra e mechas lancadas */
                 {0.08f, 0.14f, 0.32f, 80, IRK(87), IRK(277), IRK(250), 0.50f, 120, 0}},  /* uppercut: sobe num jato de agua */
    /* AURA_67: alcances medidos no atlas (px da luta, guarda de 228 px): ponta da garra / dos dentes / do braco */
    [CH_AURA] = {{0}, {0.07f, 0.08f, 0.15f, 39, 140, 100, 76, 0.20f, 165, 0},   /* garra rapida: mao da frente esticada (ate 138) */
                 {0.13f, 0.10f, 0.28f, 106, 104, 206, 124, 0.45f, 320, 0},  /* mordida: a caveira avanca e fecha os dentes (alto) */
                 {0.09f, 0.09f, 0.21f, 44, 102, 40, 40, 0.30f, 150, 1},     /* garra rasteira: dedos rentes ao chao */
                 {0.05f, 0.16f, 0.10f, 55, 88, 212, 110, 0.32f, 160, 2},    /* aereo: cabecada mergulhando */
                 {0.22f, 0.10f, 0.30f, 88, 262, 138, 72, 0.45f, 330, 0},    /* golpe longo: o braco solta em corrente (ate 270) */
                 {0.08f, 0.14f, 0.32f, 80, 90, 330, 300, 0.50f, 120, 0}},   /* uppercut: garras subindo em arco */
    /* LIA (folhas chibi): alcances medidos no atlas (px da luta, guarda de 214 px): ponta do fichario / do tenis / do fio do fone */
    [CH_LIA] = {{0}, {0.07f, 0.08f, 0.15f, 38, 210, 170, 80, 0.20f, 165, 0},  /* fichariada: o fichario girando na altura do peito (ate 217) */
                {0.14f, 0.10f, 0.27f, 101, 104, 140, 50, 0.45f, 320, 0},   /* chute reto com o tenis (ate 87, + linhas de velocidade) */
                {0.09f, 0.09f, 0.21f, 44, 165, 50, 50, 0.30f, 150, 1},     /* rasteira: o tenis varrendo o chao (ate 164) */
                {0.06f, 0.16f, 0.10f, 52, 130, 115, 70, 0.32f, 160, 2},    /* aereo: o CD lancado em diagonal para baixo (ate 129) */
                {0.22f, 0.10f, 0.30f, 80, 300, 170, 75, 0.45f, 330, 0},    /* golpe longo: o fio do fone estalando como chicote (ate 299) */
                {0.08f, 0.14f, 0.32f, 80, 90, 335, 290, 0.50f, 120, 0}},   /* uppercut: o fichario de baixo para cima */
    /* PROFUNDINHO: alcances medidos no atlas (px da luta, guarda de 200 px): ponta da nadadeira / do pe / da onda */
    [CH_PROF] = {{0}, {0.06f, 0.08f, 0.15f, 38, 130, 170, 70, 0.20f, 165, 0},  /* socos em corrente na altura do rosto (ate 135, com as faiscas) */
                 {0.14f, 0.10f, 0.27f, 106, 190, 155, 85, 0.45f, 320, 0},    /* chute lateral reto na altura do peito (ate 195) */
                 {0.09f, 0.09f, 0.20f, 48, 185, 50, 50, 0.30f, 150, 1},     /* rasteira: a perna esticada varrendo o chao (ate 191) */
                 {0.05f, 0.16f, 0.10f, 58, 110, 120, 110, 0.32f, 160, 2},   /* aereo: chute voador em diagonal para baixo */
                 {0.19f, 0.10f, 0.28f, 92, 175, 170, 85, 0.45f, 330, 0},    /* golpe longo: as duas palmas e a meia-lua de agua (ate 177) */
                 {0.08f, 0.14f, 0.32f, 80, 100, 335, 290, 0.50f, 120, 0}},  /* uppercut: palma ascendente com o geiser */
};
/* especiais: preparo / janela ativa / recuperacao */
static const float SP_ST[CH_N] = {0.55f, 0.08f, 0.14f, 0.22f, 0.50f, 0.34f, 0.45f, 0.42f}; /* Elira: carga do raio, visivel; Iara: canta e se transforma antes da onda; AURA_67: some em glitch; LIA: abre o celular; PROFUNDINHO: medita */
static const float SP_AC[CH_N] = {0.50f, 0.40f, 0.40f, 0.05f, 0.05f, 0.62f, 0.10f, 0.34f}; /* Elira: o raio na tela; AURA_67: a sequencia de garras e a mordida; LIA: o balao sai; PROFUNDINHO: a voadora */
static const float SP_RC[CH_N] = {0.40f, 0.50f, 0.34f, 0.45f, 0.40f, 0.26f, 0.45f, 0.36f};

typedef struct
{
    CharId ch;
    float x, y, vx, vy;
    int face;
    float hp, hpShown, meter;
    FState st;
    float stT, anim;
    AtkKind atk;
    float atkT;
    bool hitDone, spawned, airAtkUsed;
    bool crouch, guard, down;
    float stun, downT, flash, inv, hoverT;
    int combo;
    float comboT;
    /* especiais */
    bool caught;        /* codinho: prendeu o oponente */
    int spHits;         /* codinho: golpes da sequencia */
    float spT;          /* tempo interno do especial */
    bool countered;     /* claudinho: o prisma ja respondeu */
    float beamT;        /* claudinho: feixe de resposta visivel */
    Vector2 beamTo;
    float perfect;
    bool hitCrouch;   /* levou o golpe agachada (quadro de dano agachada) */
    bool shieldOn;    /* em defesa (segurando para tras com ameaca perto) */
    float shieldT;    /* tempo desde que abriu a defesa */
    float shieldHit;  /* > 0: acabou de bloquear (quadro 3 + tremor) */
    float hitShake;   /* > 0: tremendo por ter levado/defendido um golpe */
    bool alt;         /* cor alternativa (1 x 1 com o mesmo lutador dos dois lados) */
    int juggle;       /* golpes levados no ar nesta queda (limite evita malabarismo infinito) */
    float tapT;       /* > 0: tocou para frente ha pouco (o 2o toque dentro da janela faz o dash) */
    float dashT;      /* tempo desde o inicio do dash */
    int chain;        /* combo fraco > fraco > forte: 1 = 1o fraco, 2 = 2o fraco, 3 = forte final (0 = fora do combo) */
    float cancelT;    /* > 0: o golpe acertou e pode ser cancelado no proximo do combo */
    bool grabbed;     /* preso num agarrao do oponente */
    float groundT;    /* tempo no chao desde o ultimo pouso (0 no ar): quadros da queda */
    float charmT;     /* > 0: ENCANTADO pelo Papo Encantado da LIA (parado, sem agir) */
    bool charmPend;   /* LIA: o balao encantou o oponente, falta a finalizacao */
} Fighter;

/* leftP/rightP: tocou na direcao agora (toque duplo = dash); dashP: botao de dash (LB / L1);
   grabP: agarrao (LT / L2, ou fraco + forte juntos, detectado em BufferInput) */
typedef struct { bool left, right, up, down, upP, lightP, heavyP, specialP, leftP, rightP, dashP, grabP; } IafInput;

/* projeteis */
typedef struct { bool on; float x, y, vx; int owner; bool reflected; float dmg, t, hitCd; int hits; bool wave; bool charm; bool dragon; } Proj; /* nucleo da Rajada Temporal; wave: onda da Iara; charm: balao da LIA; dragon: dragao do PROFUNDINHO */
static Proj proj[IAF_MAX_PROJ];
/* poco gravitacional */
typedef struct { bool on; float x, y, t, life; int owner; bool caught, resisted; } Well;
static Well well;

/* particulas e textos */
typedef struct { Vector2 p, v; float life, max, size; Color c; int kind; char txt[32]; } Part;
static Part parts[IAF_MAX_PARTS];
typedef struct { bool on; Vector2 p; float t; float sc; int face; int kind; } Impact; /* kind 1: impacto da onda da Iara; 2: garras da AURA_67; 3: mordida do dragao do PROFUNDINHO */
static Impact impacts[16];

static Fighter fz[2];
static float hitstop = 0, shake = 0;

/* ------------------------------------------------------------------ som (assets/som/iafight)
   Volume segue o do jogo: no padrao (g_musicVolume = 0,45) a musica fica em IAF_MUSIC_VOLUME e os
   efeitos em IAF_SFX_VOLUME; o mudo do jogo (tecla M) silencia tudo. Sem dispositivo de audio ou sem
   os arquivos, o modo continua funcionando em silencio. */
enum { SFX_LIGHT, SFX_HEAVY, SFX_BLOCK, SFX_SP_CHARGE, SFX_SP_FIRE, SFX_KO, SFX_FALL, SFX_MOVE, SFX_OK, SFX_DASH, SFX_DENY, VOX_ROUND, VOX_LUTEM, VOX_WIN, SFX_N };
static const char *SFX_FILE[SFX_N] = {"golpe_fraco.wav", "golpe_forte.wav", "defesa.wav", "especial_carga.wav",
                                      "especial_disparo.wav", "impacto_ko.wav", "queda.wav", "menu_mover.wav", "menu_confirmar.wav",
                                      "menu_mover.wav" /* dash: o bip do menu bem mais grave vira um whoosh */,
                                      "defesa.wav" /* negado (arena travada): o som da defesa bem grave */,
                                      "voz_round.wav", "voz_lutem.wav", "voz_vitoria.wav"};
#define IAF_SFX_VOICES 3 /* copias de cada efeito para sobrepor golpes seguidos */
static Sound sfx[SFX_N][IAF_SFX_VOICES];
static int sfxNext[SFX_N];
static int iafSfxPlays[SFX_N]; /* quantas vezes cada efeito foi pedido (usado pelos testes) */
static Music musSel, musFight, musArena; /* musArena: trilha propria da arena da luta (campo music de ARENAS) */
static bool musLoaded = false, iafMuted = false;
static int iafMusLvl = IAF_VOL_LVL_PADRAO, iafSfxLvl = IAF_VOL_LVL_PADRAO; /* volume do modo (menu): 0..IAF_VOL_LVL_MAX */
static float IafLvlMult(int lvl) { return (float)lvl / IAF_VOL_LVL_PADRAO; } /* nivel padrao = volume de sempre */
static int musCur = -1;                  /* -1 nenhuma, 0 selecao, 1 luta, 2 trilha da arena */
static const char *musArenaFile = NULL;   /* arquivo carregado (ou tentado) em musArena */
static const char *ArenaMusicFile(void);  /* trilha da arena da luta ou NULL (iafight_arena.h) */
static float AudioMaster(void) { return iafMuted ? 0.0f : Clamp(g_musicVolume / 0.45f, 0.0f, 2.5f); }
static void LoadIafAudio(void)
{
    if (!IsAudioDeviceReady()) return;
    char path[256];
    for (int i = 0; i < SFX_N; i++)
    {
        snprintf(path, sizeof path, "%s%s", IAF_AUDIO_DIR, SFX_FILE[i]);
        if (!FileExists(path)) continue;
        sfx[i][0] = LoadSound(path);
        if (sfx[i][0].frameCount == 0) continue;
        for (int v = 1; v < IAF_SFX_VOICES; v++) sfx[i][v] = LoadSoundAlias(sfx[i][0]);
    }
    if ((FileExists(IAF_AUDIO_DIR "musica_menu.ogg") || FileExists(IAF_AUDIO_DIR "musica_selecao.ogg")) &&
        FileExists(IAF_AUDIO_DIR "musica_luta.ogg"))
    {
        /* trilha do menu/selecao: musica_menu.ogg, com fallback para a antiga musica_selecao.ogg */
        musSel = LoadMusicStream(FileExists(IAF_AUDIO_DIR "musica_menu.ogg") ? IAF_AUDIO_DIR "musica_menu.ogg"
                                                                              : IAF_AUDIO_DIR "musica_selecao.ogg");
        musFight = LoadMusicStream(IAF_AUDIO_DIR "musica_luta.ogg");
        musSel.looping = musFight.looping = true;
        musLoaded = musSel.stream.buffer != NULL && musFight.stream.buffer != NULL;
    }
}
static void PlaySfx(int id)
{
    iafSfxPlays[id]++;
    Sound *s = &sfx[id][sfxNext[id]];
    sfxNext[id] = (sfxNext[id] + 1) % IAF_SFX_VOICES;
    if (!IsAudioDeviceReady() || s->frameCount == 0) return;
    float vol = fminf(1.0f, IAF_SFX_VOLUME * AudioMaster() * IafLvlMult(iafSfxLvl));
    if (vol <= 0.001f) return;
    SetSoundVolume(*s, vol);
    if (id == SFX_DASH) SetSoundPitch(*s, 0.55f + Rand01() * 0.06f);
    else if (id == SFX_DENY) SetSoundPitch(*s, 0.5f);
    else SetSoundPitch(*s, id >= VOX_ROUND || id == SFX_MOVE || id == SFX_OK ? 1.0f : 0.95f + Rand01() * 0.1f); /* golpes variam um pouco */
    PlaySound(*s);
}
static Music *IafMusic(int id) { return id == 0 ? &musSel : (id == 1 ? &musFight : (id == 2 ? &musArena : NULL)); }
/* carrega a trilha da arena (uma por vez); tenta cada arquivo uma vez so: se faltar, a luta usa a musica_luta */
static bool LoadArenaMusic(const char *file)
{
    if (musArenaFile && strcmp(musArenaFile, file) == 0) return musArena.stream.buffer != NULL;
    if (musArena.stream.buffer) UnloadMusicStream(musArena);
    musArena = (Music){0};
    musArenaFile = file;
    char path[256];
    snprintf(path, sizeof path, "%s%s", IAF_AUDIO_DIR, file);
    if (FileExists(path)) musArena = LoadMusicStream(path);
    musArena.looping = true;
    return musArena.stream.buffer != NULL;
}
/* toca a trilha pedida (0 selecao, 1 luta, -1 silencio) e mantem o stream andando. Na luta, a arena com
   trilha propria (ARENAS[].music) toca a dela; as outras tocam a musica_luta */
static void UpdateIafMusic(int want)
{
    if (!musLoaded) return;
    if (want == 1)
    {
        const char *f = ArenaMusicFile();
        if (musCur == 2 && (!f || strcmp(f, musArenaFile) != 0)) { StopMusicStream(musArena); musCur = -1; } /* arena mudou */
        if (f && LoadArenaMusic(f)) want = 2;
    }
    if (want != musCur)
    {
        Music *old = IafMusic(musCur), *nw = IafMusic(want);
        if (old) StopMusicStream(*old);
        musCur = want;
        if (nw) PlayMusicStream(*nw);
    }
    Music *m = IafMusic(musCur);
    if (!m) return;
    float gain = musCur == 2 ? IAF_ARENA_MUSIC_GAIN : (musCur == 0 ? IAF_SELECT_MUSIC_GAIN : 1.0f); /* arena mais alta, selecao mais baixa */
    SetMusicVolume(*m, fminf(1.0f, IAF_MUSIC_VOLUME * gain * AudioMaster() * IafLvlMult(iafMusLvl)));
    UpdateMusicStream(*m);
}
static void UnloadIafAudio(void)
{
    for (int i = 0; i < SFX_N; i++)
    {
        if (sfx[i][0].frameCount == 0) continue;
        for (int v = 1; v < IAF_SFX_VOICES; v++) UnloadSoundAlias(sfx[i][v]);
        UnloadSound(sfx[i][0]);
    }
    memset(sfx, 0, sizeof sfx);
    if (musLoaded) { UnloadMusicStream(musSel); UnloadMusicStream(musFight); }
    if (musArena.stream.buffer) UnloadMusicStream(musArena);
    musArena = (Music){0};
    musArenaFile = NULL;
    musLoaded = false;
    musCur = -1;
}
/* buffer de entrada: cada botao apertado fica guardado por IAF_BUFFER s (o especial por IAF_BUFFER_SPECIAL)
   e entra no 1o quadro em que o lutador pode usa-lo: fim da recuperacao, aterrissagem, levantar, fim da
   defesa ou da pausa de impacto. Vale para teclado, controle e CPU (BufferInput, chamado pela SimStep). */
enum { BB_UP, BB_LIGHT, BB_HEAVY, BB_SPECIAL, BB_DASH, BB_GRAB, BB_N };
static float bufT[2][BB_N];
static float pressAge[2][2] = {{9, 9}, {9, 9}}; /* tempo desde o ultimo fraco / forte (agarrao = os dois juntos) */

static void AddPart(Vector2 p, Vector2 v, float life, float size, Color c, int kind)
{
    for (int i = 0; i < IAF_MAX_PARTS; i++)
        if (parts[i].life <= 0)
        {
            parts[i] = (Part){p, v, life, life, size, c, kind, ""};
            return;
        }
}
static void AddText(Vector2 p, const char *s, Color c, float size)
{
    for (int i = 0; i < IAF_MAX_PARTS; i++)
        if (parts[i].life <= 0)
        {
            parts[i] = (Part){p, (Vector2){0, -60}, 0.8f, 0.8f, size, c, 2, ""};
            strncpy(parts[i].txt, s, 31);
            return;
        }
}
static void AddImpact(Vector2 p, float sc, int face)
{
    for (int i = 0; i < 16; i++)
        if (!impacts[i].on) { impacts[i] = (Impact){true, p, 0, sc, face, 0}; return; }
}
static void AddImpactWave(Vector2 p, int face)
{
    for (int i = 0; i < 16; i++)
        if (!impacts[i].on) { impacts[i] = (Impact){true, p, 0, 1.0f, face, 1}; return; }
}
static void AddImpactBeam(Vector2 p, int face) /* impacto do raio da Elira (especial_impacto) */
{
    for (int i = 0; i < 16; i++)
        if (!impacts[i].on) { impacts[i] = (Impact){true, p, 0, 1.0f, face, 4}; return; }
}
static void AddImpactBite(Vector2 p, int face) /* mordida do dragao de agua (PROFUNDINHO) */
{
    for (int i = 0; i < 16; i++)
        if (!impacts[i].on) { impacts[i] = (Impact){true, p, 0, 1.0f, face, 3}; return; }
}
static void AddImpactClaw(Vector2 p, int face) /* X de garras da Falha Critica (AURA_67) */
{
    for (int i = 0; i < 16; i++)
        if (!impacts[i].on) { impacts[i] = (Impact){true, p, 0, 1.0f, face, 2}; return; }
}
static void HitSparks(Vector2 p, Color c, int n, float spd)
{
    for (int i = 0; i < n; i++)
    {
        float a = Rand01() * 6.283f, s = spd * (0.4f + Rand01());
        AddPart(p, (Vector2){cosf(a) * s, sinf(a) * s}, 0.22f + Rand01() * 0.2f, 2 + Rand01() * 3, c, 0);
    }
    AddPart(p, (Vector2){0, 0}, 0.25f, 40, c, 3);
}
/* acerto: estrela de pontas no ponto de contato (kind 4; v.x guarda o giro) */
static void ImpactSpark(Vector2 p, Color c, float size)
{
    AddPart(p, (Vector2){Rand01() * 0.8f, 0}, 0.16f, size, c, 4);
}
/* defesa: clarao vertical na frente do defensor (kind 6) e lascas hexagonais que caem (kind 5) */
static void BlockSpark(Vector2 p, Color c, int dir)
{
    AddPart(p, (Vector2){0, 0}, 0.14f, 34, c, 6);
    for (int i = 0; i < 7; i++)
    {
        float a = (-70 + Rand01() * 110) * DEG2RAD, s = 180 + Rand01() * 220;
        AddPart(p, (Vector2){-dir * cosf(a) * s, sinf(a) * s}, 0.30f + Rand01() * 0.15f, 3 + Rand01() * 3, c, 5);
    }
}

/* ------------------------------------------------------------------ cor alternativa (1 x 1 com o mesmo lutador) */
static bool g_altPal = false; /* ligado enquanto desenha o lutador da direita num espelho */
#define IAF_ELIRA_ALT_TINT ((Color){255, 178, 140, 255})
#define IAF_CLAUDINHO_ALT_TINT ((Color){150, 196, 255, 255}) /* sprite do Claudinho no espelho: tom frio */
#define IAF_GRAV_ALT_TINT ((Color){120, 110, 255, 255})   /* sprite do Gravinho no espelho: arco-iris puxado para o violeta */
static Color AltCol(Color c)
{ /* gira o matiz e mantem brilho/saturacao */
    Vector3 h = ColorToHSV(c);
    Color o = ColorFromHSV(fmodf(h.x + 150.0f, 360.0f), h.y, h.z);
    o.a = c.a;
    return o;
}
static Color FCol(const Fighter *a) { return a->alt ? AltCol(CHCOL[a->ch]) : CHCOL[a->ch]; }

/* ------------------------------------------------------------------ esqueleto das IAs (primitivas) */
typedef struct { float rootY, lean, head, aF, eF, aB, eB, lF, kF, lB, kB; } Pose;
typedef struct { float legU, legL, torso, armU, armL, shW, hipW, headR, limbW; } Dims;
static const Dims DIMS[CH_N] = {
    {50, 50, 70, 40, 40, 24, 18, 21, 15}, /* elira (nao usado) */
    {52, 52, 72, 40, 40, 25, 19, 26, 15},
    {50, 50, 74, 40, 42, 34, 23, 25, 20},
    {55, 54, 70, 40, 38, 22, 16, 23, 13},
    {50, 50, 70, 40, 40, 24, 18, 21, 15}, /* iara (nao usado: so sem o atlas) */
    {50, 50, 70, 40, 40, 24, 18, 21, 15}, /* aura_67 (nao usado: so sem o atlas) */
    {50, 50, 70, 40, 40, 24, 18, 21, 15}, /* lia (nao usado: so sem o atlas) */
    {50, 50, 70, 40, 40, 24, 18, 21, 15}, /* profundinho (nao usado: so sem o atlas) */
};
typedef struct
{
    Vector2 hip, neck, head, shF, shB, elF, elB, haF, haB, hpF, hpB, knF, knB, ftF, ftB;
    Vector2 up, side; /* direcao do tronco e perpendicular "para frente" */
    float s;
    int face;
} Skel;

static Vector2 Seg(Vector2 j, float angDeg, float len, int face)
{
    float a = angDeg * DEG2RAD;
    return (Vector2){j.x + sinf(a) * len * face, j.y + cosf(a) * len};
}
static Skel BuildSkel(CharId ch, float x, float y, int face, float s, Pose p)
{
    const Dims *d = &DIMS[ch];
    Skel k;
    k.s = s; k.face = face;
    k.hip = (Vector2){x, y - (d->legU + d->legL) * s * 0.96f + p.rootY * s};
    float la = p.lean * DEG2RAD;
    k.up = (Vector2){sinf(la) * face, -cosf(la)};
    k.side = (Vector2){-k.up.y * face, k.up.x * face};
    if (k.side.x * face < 0) k.side = Vector2Scale(k.side, -1);
    k.neck = Vector2Add(k.hip, Vector2Scale(k.up, d->torso * s));
    float ha = (p.lean + p.head) * DEG2RAD;
    k.head = Vector2Add(k.neck, Vector2Scale((Vector2){sinf(ha) * face, -cosf(ha)}, (d->headR + 8) * s));
    k.shF = Vector2Add(k.neck, (Vector2){face * d->shW * 0.25f * s, 6 * s});
    k.shB = Vector2Add(k.neck, (Vector2){-face * d->shW * 0.25f * s, 4 * s});
    k.hpF = Vector2Add(k.hip, (Vector2){face * d->hipW * 0.25f * s, 0});
    k.hpB = Vector2Add(k.hip, (Vector2){-face * d->hipW * 0.25f * s, 0});
    k.elF = Seg(k.shF, p.aF, d->armU * s, face);
    k.haF = Seg(k.elF, p.aF + p.eF, d->armL * s, face);
    k.elB = Seg(k.shB, p.aB, d->armU * s, face);
    k.haB = Seg(k.elB, p.aB + p.eB, d->armL * s, face);
    k.knF = Seg(k.hpF, p.lF, d->legU * s, face);
    k.ftF = Seg(k.knF, p.lF - p.kF, d->legL * s, face);
    k.knB = Seg(k.hpB, p.lB, d->legU * s, face);
    k.ftB = Seg(k.knB, p.lB - p.kB, d->legL * s, face);
    return k;
}

/* membro com contorno, cor base e brilho do lado de cima (volume) */
static void LimbT(Vector2 a, Vector2 b, float wa, float wb, Color base, Color hi, Color dark)
{
    Vector2 d = Vector2Normalize(Vector2Subtract(b, a)), n = (Vector2){-d.y, d.x};
    float o = 2.5f;
    Quad(Vector2Add(a, Vector2Scale(n, wa / 2 + o)), Vector2Subtract(a, Vector2Scale(n, wa / 2 + o)), Vector2Subtract(b, Vector2Scale(n, wb / 2 + o)), Vector2Add(b, Vector2Scale(n, wb / 2 + o)), dark);
    DrawCircleV(a, wa / 2 + o, dark);
    DrawCircleV(b, wb / 2 + o, dark);
    Quad(Vector2Add(a, Vector2Scale(n, wa / 2)), Vector2Subtract(a, Vector2Scale(n, wa / 2)), Vector2Subtract(b, Vector2Scale(n, wb / 2)), Vector2Add(b, Vector2Scale(n, wb / 2)), base);
    DrawCircleV(a, wa / 2, base);
    DrawCircleV(b, wb / 2, base);
    Vector2 up = (n.y < 0 || (n.y == 0 && n.x < 0)) ? n : Vector2Scale(n, -1);
    Color sh = ColorLerp(base, dark, 0.4f);
    Quad(Vector2Subtract(a, Vector2Scale(up, wa * 0.5f)), Vector2Subtract(a, Vector2Scale(up, wa * 0.2f)), Vector2Subtract(b, Vector2Scale(up, wb * 0.2f)), Vector2Subtract(b, Vector2Scale(up, wb * 0.5f)), sh);
    Quad(Vector2Add(a, Vector2Scale(up, wa * 0.12f)), Vector2Add(a, Vector2Scale(up, wa * 0.34f)), Vector2Add(b, Vector2Scale(up, wb * 0.34f)), Vector2Add(b, Vector2Scale(up, wb * 0.12f)), Fade(hi, 0.85f));
}
static void Limb(Vector2 a, Vector2 b, float w, Color base, Color hi, Color dark)
{
    w *= 1.45f;
    LimbT(a, b, w * 1.12f, w * 0.82f, base, hi, dark);
}
static void Shoe(Vector2 ankle, int face, float s, float len, Color base, Color hi, Color dark)
{
    Vector2 c = Vector2Add(ankle, (Vector2){face * len * 0.35f * s, 4 * s});
    DrawEllipse((int)c.x, (int)c.y, (int)(len * s + 2.5f), (int)(9 * s + 2.5f), dark);
    DrawEllipse((int)c.x, (int)c.y, (int)(len * s), (int)(9 * s), base);
    DrawEllipse((int)(c.x + face * 3 * s), (int)(c.y - 4 * s), (int)(len * 0.6f * s), (int)(3 * s), Fade(hi, 0.8f));
    DrawRectangle((int)(c.x - len * s), (int)(c.y + 5 * s), (int)(len * 2 * s), (int)(3 * s), ColorLerp(dark, base, 0.3f));
}
static void Ball(Vector2 c, float r, Color base, Color hi, Color dark)
{
    DrawCircleV(c, r + 2.5f, dark);
    DrawCircleV(c, r, base);
    DrawCircleV((Vector2){c.x - r * 0.3f, c.y - r * 0.32f}, r * 0.45f, Fade(hi, 0.8f));
}
/* tronco como trapezio com sombra e brilho */
static void Torso(Skel *k, float shW, float hipW, Color base, Color hi, Color dark, Color shade)
{
    float s = k->s;
    Vector2 n = (Vector2){-k->up.y, k->up.x}; /* perpendicular ao tronco */
    Vector2 a = Vector2Add(k->neck, Vector2Scale(n, shW * s)), b = Vector2Subtract(k->neck, Vector2Scale(n, shW * s));
    Vector2 c = Vector2Subtract(k->hip, Vector2Scale(n, hipW * s)), d = Vector2Add(k->hip, Vector2Scale(n, hipW * s));
    Vector2 up4 = Vector2Scale(k->up, 4 * s);
    Quad(Vector2Add(Vector2Add(a, Vector2Scale(n, 3)), up4), Vector2Add(Vector2Subtract(b, Vector2Scale(n, 3)), up4), Vector2Subtract(Vector2Subtract(c, Vector2Scale(n, 3)), Vector2Scale(k->up, 3)), Vector2Subtract(Vector2Add(d, Vector2Scale(n, 3)), Vector2Scale(k->up, 3)), dark);
    Quad(a, b, c, d, base);
    /* lado de tras sombreado, lado da frente iluminado */
    Vector2 back = (n.x * k->face < 0) ? n : Vector2Scale(n, -1);
    Vector2 a2 = Vector2Add(k->neck, Vector2Scale(back, shW * s)), d2 = Vector2Add(k->hip, Vector2Scale(back, hipW * s));
    Vector2 a3 = Vector2Add(k->neck, Vector2Scale(back, shW * s * 0.45f)), d3 = Vector2Add(k->hip, Vector2Scale(back, hipW * s * 0.45f));
    Quad(a2, a3, d3, d2, shade);
    Vector2 fr = Vector2Scale(back, -1);
    Vector2 h1 = Vector2Add(k->neck, Vector2Scale(fr, shW * s * 0.55f)), h2 = Vector2Add(k->neck, Vector2Scale(fr, shW * s * 0.25f));
    Vector2 h3 = Vector2Add(k->hip, Vector2Scale(fr, hipW * s * 0.25f)), h4 = Vector2Add(k->hip, Vector2Scale(fr, hipW * s * 0.55f));
    Quad(h1, h2, h3, h4, Fade(hi, 0.55f));
}

/* --- CLAUDINHO: casaco terracota, mascara de porcelana, constelacao de raciocinio --- */
static void DrawClaudinho(Skel *k, Pose p, float t, float flash, float vx)
{
    float s = k->s;
    Color coat = {196, 98, 62, 255}, coatHi = {240, 150, 106, 255}, coatDk = {112, 48, 28, 255}, coatSh = {150, 70, 42, 255};
    Color pant = {84, 70, 82, 255}, pantHi = {140, 120, 134, 255}, ink = {26, 16, 16, 255};
    Color cream = {242, 230, 210, 255}, creamHi = {255, 250, 240, 255}, gold = {255, 196, 110, 255};
    if (g_altPal) { coat = AltCol(coat); coatHi = AltCol(coatHi); coatDk = AltCol(coatDk); coatSh = AltCol(coatSh); gold = AltCol(gold); }
    if (flash > 0) { coat = ColorLerp(coat, WHITE, flash); cream = ColorLerp(cream, WHITE, flash); pant = ColorLerp(pant, WHITE, flash); }
    /* constelacao atras da cabeca */
    Vector2 hc = k->head;
    for (int i = 0; i < 6; i++)
    {
        float a = t * 0.9f + i * 1.047f, b = t * 0.9f + (i + 2) * 1.047f;
        Vector2 p1 = (Vector2){hc.x + cosf(a) * 40 * s, hc.y - 6 * s + sinf(a) * 14 * s};
        Vector2 p2 = (Vector2){hc.x + cosf(b) * 40 * s, hc.y - 6 * s + sinf(b) * 14 * s};
        DrawLineEx(p1, p2, 1.5f, Fade(gold, 0.35f));
    }
    for (int i = 0; i < 6; i++)
    {
        float a = t * 0.9f + i * 1.047f;
        Vector2 p1 = (Vector2){hc.x + cosf(a) * 40 * s, hc.y - 6 * s + sinf(a) * 14 * s};
        DrawCircleV(p1, 5 * s, Fade(gold, 0.25f));
        DrawCircleV(p1, 2.6f * s, gold);
    }
    /* perna e braco de tras */
    Limb(k->hpB, k->knB, 16 * s, ColorLerp(pant, ink, 0.3f), pantHi, ink);
    Limb(k->knB, k->ftB, 14 * s, ColorLerp(pant, ink, 0.3f), pantHi, ink);
    Shoe(k->ftB, k->face, s, 17, (Color){50, 36, 34, 255}, (Color){120, 96, 84, 255}, ink);
    Limb(k->shB, k->elB, 15 * s, coatSh, coat, ink);
    Limb(k->elB, k->haB, 13 * s, coatSh, coat, ink);
    Ball(k->haB, 8 * s, ColorLerp(cream, ink, 0.2f), creamHi, ink);
    /* abas do casaco (balancam com o movimento) */
    float sway = sinf(t * 3) * 4 - vx * 0.03f * k->face;
    Vector2 n = (Vector2){-k->up.y, k->up.x};
    Vector2 w1 = Vector2Add(k->hip, Vector2Scale(n, 20 * s)), w2 = Vector2Subtract(k->hip, Vector2Scale(n, 20 * s));
    Vector2 tailEnd = Vector2Add(k->hip, (Vector2){-k->face * (16 + sway) * s, 62 * s});
    Vector2 tailEnd2 = Vector2Add(k->hip, (Vector2){k->face * (8 - sway * 0.5f) * s, 56 * s});
    Tri(w1, w2, Vector2Add(tailEnd, (Vector2){0, 3}), coatDk);
    Tri(w1, w2, tailEnd, coatSh);
    Tri(w1, w2, tailEnd2, coat);
    DrawLineEx(k->hip, tailEnd2, 2, Fade(coatHi, 0.6f));
    Torso(k, 31, 24, coat, coatHi, ink, coatSh);
    /* camisa clara e gola alta */
    Vector2 c0 = Vector2Add(k->neck, Vector2Scale(k->up, -6 * s)), c1 = Vector2Add(k->hip, Vector2Scale(k->up, 30 * s));
    Vector2 fwd = (Vector2){k->face * 1.0f, 0};
    Quad(Vector2Add(c0, Vector2Scale(fwd, 4 * s)), Vector2Add(c0, Vector2Scale(fwd, 13 * s)), Vector2Add(c1, Vector2Scale(fwd, 10 * s)), Vector2Add(c1, Vector2Scale(fwd, 2 * s)), cream);
    DrawCircleV(Vector2Add(c1, Vector2Scale(fwd, 7 * s)), 3 * s, gold); /* botao-nucleo */
    Tri(Vector2Add(k->neck, (Vector2){-k->face * 14 * s, 2 * s}), Vector2Add(k->neck, (Vector2){k->face * 10 * s, 4 * s}), Vector2Add(k->neck, (Vector2){-k->face * 8 * s, -16 * s}), coatDk);
    Tri(Vector2Add(k->neck, (Vector2){-k->face * 12 * s, 0}), Vector2Add(k->neck, (Vector2){k->face * 6 * s, 2 * s}), Vector2Add(k->neck, (Vector2){-k->face * 6 * s, -13 * s}), coat);
    /* cinto */
    DrawLineEx(Vector2Add(k->hip, Vector2Scale(n, 20 * s)), Vector2Subtract(k->hip, Vector2Scale(n, 20 * s)), 6 * s, (Color){70, 40, 30, 255});
    DrawCircleV(Vector2Add(k->hip, (Vector2){k->face * 6 * s, 0}), 4 * s, gold);
    /* perna da frente */
    Limb(k->hpF, k->knF, 16 * s, pant, pantHi, ink);
    Limb(k->knF, k->ftF, 14 * s, pant, pantHi, ink);
    Shoe(k->ftF, k->face, s, 18, (Color){62, 44, 40, 255}, (Color){140, 110, 96, 255}, ink);
    /* cabeca: mascara de porcelana com faixa de visor */
    Ball(hc, 26 * s, cream, creamHi, ink);
    DrawCircleV(Vector2Add(hc, (Vector2){-k->face * 11 * s, -8 * s}), 17 * s, Fade(ColorLerp(cream, coat, 0.5f), 0.55f)); /* cabelo curto/capuz suave */
    Vector2 vc = Vector2Add(hc, (Vector2){k->face * 10 * s, -1 * s});
    DrawEllipse((int)vc.x, (int)vc.y, (int)(16 * s), (int)(7 * s), (Color){52, 34, 34, 255});
    float blink = fmodf(t, 4.2f) < 0.12f ? 0.2f : 1.0f;
    DrawRectangle((int)(vc.x - 2 * s + k->face * 2 * s), (int)(vc.y - 2 * s * blink), (int)(12 * s), (int)(4 * s * blink + 1), gold);
    DrawCircleV(Vector2Add(hc, (Vector2){-k->face * 4 * s, 8 * s}), 3 * s, Fade(coat, 0.5f));
    /* braco da frente */
    Limb(k->shF, k->elF, 15 * s, coat, coatHi, ink);
    Limb(k->elF, k->haF, 13 * s, coat, coatHi, ink);
    DrawCircleV(Vector2Lerp(k->elF, k->haF, 0.82f), 7 * s, cream); /* punho */
    Ball(k->haF, 8.5f * s, cream, creamHi, ink);
    (void)p;
}

/* --- CODINHO: moletom de capuz, rosto-terminal, luvas de teclado --- */
static void Gauntlet(Vector2 c, float s, Color body, Color neon, Color ink, float glow)
{
    Rectangle r = {c.x - 13 * s, c.y - 12 * s, 26 * s, 24 * s};
    DrawRectangleRounded((Rectangle){r.x - 2.5f, r.y - 2.5f, r.width + 5, r.height + 5}, 0.3f, 4, ink);
    DrawRectangleRounded(r, 0.3f, 4, body);
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 2; j++)
        {
            Rectangle kk = {r.x + 3 * s + i * 7.4f * s, r.y + 4 * s + j * 9 * s, 6 * s, 7 * s};
            DrawRectangleRounded(kk, 0.3f, 2, (Color){58, 64, 74, 255});
            DrawRectangle((int)kk.x + 1, (int)kk.y + 1, (int)kk.width - 2, (int)(2 * s), (Color){96, 104, 118, 255});
        }
    DrawRectangle((int)r.x, (int)(r.y + r.height - 3 * s), (int)r.width, (int)(2 * s), Fade(neon, 0.6f + 0.4f * glow));
}
static void DrawCodinho(Skel *k, Pose p, float t, float flash, float vx)
{
    float s = k->s;
    Color hood = {46, 50, 60, 255}, hoodHi = {84, 92, 108, 255}, hoodSh = {32, 34, 42, 255}, ink = {10, 12, 14, 255};
    Color pant = {30, 32, 40, 255}, pantHi = {64, 68, 80, 255}, neon = C_GREEN;
    Color boot = {24, 26, 30, 255}, bootHi = {80, 84, 96, 255};
    if (g_altPal) { neon = AltCol(neon); hood = (Color){58, 44, 62, 255}; hoodHi = (Color){104, 84, 112, 255}; hoodSh = (Color){40, 30, 44, 255}; }
    if (flash > 0) { hood = ColorLerp(hood, WHITE, flash); pant = ColorLerp(pant, WHITE, flash); }
    float glow = 0.5f + 0.5f * sinf(t * 6);
    /* cabo de dados nas costas */
    Vector2 cb0 = Vector2Add(k->neck, (Vector2){-k->face * 20 * s, 10 * s}), cb1 = Vector2Add(k->hip, (Vector2){-k->face * 26 * s, 8 * s});
    DrawLineBezier(cb0, cb1, 6 * s, ink);
    DrawLineBezier(cb0, cb1, 3 * s, Fade(neon, 0.5f));
    Limb(k->hpB, k->knB, 21 * s, ColorLerp(pant, ink, 0.35f), pantHi, ink);
    Limb(k->knB, k->ftB, 18 * s, ColorLerp(pant, ink, 0.35f), pantHi, ink);
    DrawRectangleRounded((Rectangle){k->ftB.x - 12 * s + k->face * 4 * s, k->ftB.y - 8 * s, 26 * s, 14 * s}, 0.4f, 4, boot);
    Limb(k->shB, k->elB, 20 * s, hoodSh, hood, ink);
    Limb(k->elB, k->haB, 18 * s, hoodSh, hood, ink);
    Gauntlet(k->haB, s * 0.95f, (Color){30, 32, 38, 255}, neon, ink, glow);
    Torso(k, 42, 28, hood, hoodHi, ink, hoodSh);
    /* faixa de circuito e bolso */
    Vector2 m0 = Vector2Add(k->neck, Vector2Scale(k->up, -14 * s)), m1 = Vector2Add(k->hip, Vector2Scale(k->up, 14 * s));
    DrawLineEx(Vector2Add(m0, (Vector2){k->face * 6 * s, 0}), Vector2Add(m1, (Vector2){k->face * 6 * s, 0}), 3 * s, Fade(neon, 0.75f));
    DrawCircleV(Vector2Add(m0, (Vector2){k->face * 6 * s, 0}), 3.5f * s, neon);
    Vector2 pk = Vector2Add(k->hip, Vector2Scale(k->up, 18 * s));
    DrawRectangleRounded((Rectangle){pk.x - 18 * s, pk.y - 6 * s, 36 * s, 14 * s}, 0.4f, 4, hoodSh);
    DrawLineEx((Vector2){pk.x - 18 * s, pk.y - 6 * s}, (Vector2){pk.x + 18 * s, pk.y - 6 * s}, 2, hoodHi);
    /* ombreiras */
    Ball(k->shB, 14 * s, hoodSh, hood, ink);
    Limb(k->hpF, k->knF, 21 * s, pant, pantHi, ink);
    Limb(k->knF, k->ftF, 18 * s, pant, pantHi, ink);
    DrawRectangleRounded((Rectangle){k->ftF.x - 12 * s + k->face * 5 * s, k->ftF.y - 8 * s, 28 * s, 15 * s}, 0.4f, 4, boot);
    DrawRectangle((int)(k->ftF.x - 10 * s + k->face * 5 * s), (int)(k->ftF.y - 7 * s), (int)(24 * s), (int)(3 * s), bootHi);
    DrawRectangle((int)(k->ftF.x - 12 * s + k->face * 5 * s), (int)(k->ftF.y + 4 * s), (int)(28 * s), (int)(2 * s), Fade(neon, 0.7f));
    /* capuz + tela */
    Vector2 hc = k->head;
    Ball(Vector2Add(hc, (Vector2){-k->face * 4 * s, -2 * s}), 31 * s, hood, hoodHi, ink);
    Tri(Vector2Add(hc, (Vector2){-k->face * 30 * s, 2 * s}), Vector2Add(hc, (Vector2){-k->face * 6 * s, 22 * s}), Vector2Add(hc, (Vector2){-k->face * 36 * s, 26 * s}), hoodSh);
    Rectangle scr = {hc.x - 17 * s + k->face * 8 * s, hc.y - 15 * s, 34 * s, 30 * s};
    DrawRectangleRounded((Rectangle){scr.x - 2, scr.y - 2, scr.width + 4, scr.height + 4}, 0.35f, 4, ink);
    DrawRectangleRounded(scr, 0.35f, 4, (Color){6, 16, 10, 255});
    const char *face = ">_";
    if (fmodf(t, 1.0f) > 0.5f) face = ">";
    if (flash > 0.2f) face = "x_x";
    Txt(face, scr.x + 5 * s, scr.y + 6 * s, (int)(17 * s), neon);
    DrawRectangle((int)scr.x, (int)(scr.y + scr.height * 0.5f + fmodf(t * 40, scr.height * 0.5f)), (int)scr.width, 1, Fade(neon, 0.18f));
    Limb(k->shF, k->elF, 20 * s, hood, hoodHi, ink);
    Limb(k->elF, k->haF, 18 * s, hood, hoodHi, ink);
    Ball(k->shF, 14 * s, hood, hoodHi, ink);
    Gauntlet(k->haF, s, (Color){36, 40, 46, 255}, neon, ink, glow);
    (void)p; (void)vx;
}

/* --- GRAVINHO: traje branco, visor violeta, aneis orbitais, cachecol que sobe --- */
static void Ring(Vector2 c, float rx, float ry, float rot, Color col, float th, bool front)
{
    Vector2 prev = {0};
    for (int i = 0; i <= 40; i++)
    {
        float a = i / 40.0f * 6.283f;
        float px = cosf(a) * rx, py = sinf(a) * ry;
        Vector2 q = (Vector2){c.x + px * cosf(rot) - py * sinf(rot), c.y + px * sinf(rot) + py * cosf(rot)};
        bool isFront = sinf(a) > 0;
        if (i > 0 && isFront == front) DrawLineEx(prev, q, th, col);
        prev = q;
    }
}
static void DrawGrav(Skel *k, Pose p, float t, float flash, float vx)
{
    float s = k->s;
    Color suit = {226, 230, 242, 255}, suitHi = {255, 255, 255, 255}, suitSh = {160, 168, 200, 255}, ink = {24, 20, 48, 255};
    Color vio = {128, 96, 255, 255}, teal = C_TEAL;
    if (g_altPal) { vio = AltCol(vio); teal = AltCol(teal); suitSh = (Color){200, 176, 160, 255}; }
    if (flash > 0) { suit = ColorLerp(suit, (Color){255, 200, 200, 255}, flash); }
    Vector2 core = Vector2Lerp(k->hip, k->neck, 0.55f);
    /* cachecol flutuando para cima */
    Vector2 prev = Vector2Add(k->neck, (Vector2){-k->face * 6 * s, 0});
    for (int i = 1; i <= 7; i++)
    {
        Vector2 q = Vector2Add(k->neck, (Vector2){-k->face * (i * 13 + vx * 0.02f * k->face * -i) * s, (-i * 11 + sinf(t * 4 + i * 0.8f) * 6) * s});
        DrawLineEx(prev, q, (14 - i * 1.3f) * s, ColorLerp(vio, teal, i / 7.0f));
        prev = q;
    }
    Ring(core, 46 * s, 13 * s, 0.25f * sinf(t * 0.8f), Fade(teal, 0.85f), 3 * s, false);
    Ring(core, 38 * s, 10 * s, -0.4f + 0.2f * cosf(t), Fade(vio, 0.85f), 2.5f * s, false);
    Limb(k->hpB, k->knB, 14 * s, suitSh, suit, ink);
    Limb(k->knB, k->ftB, 12 * s, suitSh, suit, ink);
    Tri(Vector2Add(k->ftB, (Vector2){-9 * s, -4 * s}), Vector2Add(k->ftB, (Vector2){9 * s, -4 * s}), Vector2Add(k->ftB, (Vector2){k->face * 8 * s, 18 * s}), vio);
    Limb(k->shB, k->elB, 13 * s, suitSh, suit, ink);
    Limb(k->elB, k->haB, 11 * s, suitSh, suit, ink);
    Ball(k->haB, 7 * s, ColorLerp(vio, ink, 0.3f), vio, ink);
    Torso(k, 27, 19, suit, suitHi, ink, suitSh);
    /* faixas do traje */
    Vector2 n = (Vector2){-k->up.y, k->up.x};
    DrawLineEx(Vector2Add(k->neck, Vector2Scale(n, 10 * s)), Vector2Add(k->hip, Vector2Scale(n, 6 * s)), 4 * s, vio);
    DrawLineEx(Vector2Subtract(k->neck, Vector2Scale(n, 10 * s)), Vector2Subtract(k->hip, Vector2Scale(n, 6 * s)), 4 * s, Fade(teal, 0.8f));
    DrawCircleV(core, 9 * s, ink);
    DrawCircleV(core, 7 * s, teal);
    DrawCircleV(core, 3.5f * s, WHITE);
    Limb(k->hpF, k->knF, 14 * s, suit, suitHi, ink);
    Limb(k->knF, k->ftF, 12 * s, suit, suitHi, ink);
    Tri(Vector2Add(k->ftF, (Vector2){-9 * s, -4 * s}), Vector2Add(k->ftF, (Vector2){9 * s, -4 * s}), Vector2Add(k->ftF, (Vector2){k->face * 9 * s, 19 * s}), vio);
    /* capacete */
    Vector2 hc = k->head;
    Tri(Vector2Add(hc, (Vector2){-k->face * 14 * s, -10 * s}), Vector2Add(hc, (Vector2){-k->face * 4 * s, -16 * s}), Vector2Add(hc, (Vector2){-k->face * 30 * s, -30 * s}), vio);
    Ball(hc, 23 * s, suit, suitHi, ink);
    Vector2 vc = Vector2Add(hc, (Vector2){k->face * 9 * s, 1 * s});
    DrawEllipse((int)vc.x, (int)vc.y, (int)(14 * s), (int)(11 * s), ink);
    DrawEllipse((int)vc.x, (int)vc.y, (int)(12 * s), (int)(9 * s), vio);
    DrawEllipse((int)(vc.x - 3 * s), (int)(vc.y - 3 * s), (int)(4 * s), (int)(2 * s), Fade(WHITE, 0.8f));
    DrawLineEx(Vector2Add(vc, (Vector2){-4 * s, 3 * s}), Vector2Add(vc, (Vector2){6 * s, 3 * s}), 1.5f, Fade(teal, 0.8f));
    Ring(core, 46 * s, 13 * s, 0.25f * sinf(t * 0.8f), teal, 3 * s, true);
    Ring(core, 38 * s, 10 * s, -0.4f + 0.2f * cosf(t), vio, 2.5f * s, true);
    Limb(k->shF, k->elF, 13 * s, suit, suitHi, ink);
    Limb(k->elF, k->haF, 11 * s, suit, suitHi, ink);
    Ball(k->haF, 7.5f * s, vio, (Color){190, 170, 255, 255}, ink);
    (void)p;
}

/* ------------------------------------------------------------------ poses */
static Pose PIdle(float t)
{
    return (Pose){6 + 2 * sinf(t * 3), 6, 0, 55, 75, 35, 85, 22, 18, -18, 12};
}
static Pose PCrouch(void) { return (Pose){52, 16, 4, 60, 80, 45, 90, 78, 122, 35, 118}; }
static Pose PJump(void) { return (Pose){-6, 4, 0, 100, 50, 60, 70, 70, 100, 30, 110}; }
static float AtkTotal(Fighter *a);
static float AtkExt(Fighter *a, float *windOut)
{
    float st, ac, rc;
    if (a->atk == AT_SPECIAL) { st = SP_ST[a->ch]; ac = SP_AC[a->ch]; rc = SP_RC[a->ch]; }
    else { const Atk *d = &ATK[a->ch][a->atk]; st = d->st; ac = d->ac; rc = d->rc; }
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; } /* segura o impacto */
    float t = a->atkT;
    if (windOut) *windOut = t < st ? t / st : 0;
    if (t < st) return EaseOut(t / st) * 0.35f;
    if (t < st + ac) return 1;
    return 1 - Clamp((t - st - ac) / rc, 0.0f, 1.0f);
}
static Pose PoseFor(Fighter *a)
{
    float t = gt + a->x * 0.01f;
    Pose p = PIdle(t);
    if (a->st == ST_WALK)
    {
        float ph = a->anim * 9;
        p.lF = 18 + 24 * sinf(ph); p.kF = 18 + 22 * fmaxf(0, -sinf(ph));
        p.lB = -14 - 24 * sinf(ph); p.kB = 14 + 22 * fmaxf(0, sinf(ph));
        p.rootY = 6 + 3 * fabsf(cosf(ph));
    }
    if (a->crouch) p = PCrouch();
    if (a->st == ST_DASH)
    { /* investida: corpo inclinado, passada aberta, bracos para tras */
        p.lean += 20; p.lF = 44; p.kF = 26; p.lB = -40; p.kB = 22; p.aF = 20; p.eF = 70; p.aB = -20; p.eB = 40; p.rootY = 10;
    }
    if (a->st == ST_JUMP || (a->st == ST_ATK && a->atk == AT_AIR)) p = PJump();
    if (a->st == ST_BLOCK || (a->guard && a->st != ST_ATK && a->st != ST_HIT))
    {
        p.aF = 78; p.eF = 102; p.aB = 64; p.eB = 112; p.lean -= 8; p.head = 6;
    }
    if (a->st == ST_HIT || a->st == ST_LOSE)
    {
        p.lean = -22; p.head = -18; p.aF = 25; p.eF = 35; p.aB = -25; p.eB = 25; p.lF = 30; p.kF = 30; p.lB = -10; p.kB = 10;
    }
    if (a->st == ST_KO || a->down)
    {
        const Dims *d = &DIMS[a->ch];
        p = (Pose){(d->legU + d->legL) * 0.96f - 14, -86, -10, -70, 20, -110, 10, 86, 6, 80, 12};
        if (a->st != ST_KO && a->downT < 0.25f)
        { /* levantando */
            float r = 1 - a->downT / 0.25f;
            Pose c = PCrouch();
            p.lean = Lerp(-86, c.lean, r); p.rootY = Lerp(p.rootY, c.rootY, r);
        }
    }
    if (a->st == ST_WIN)
    {
        p.aF = 165; p.eF = 15; p.aB = 30; p.eB = 50; p.lean = 0; p.lF = 12; p.lB = -12;
        if (a->ch == CH_CLAUDINHO) { p.aF = 70; p.eF = 95; p.aB = 20; p.eB = 30; }
        if (a->ch == CH_GRAV) { p.aF = 140; p.eF = 10; p.aB = 140; p.eB = 10; p.rootY = -10; }
    }
    if (a->st == ST_ATK)
    {
        float wind;
        float e = AtkExt(a, &wind);
        switch (a->atk)
        {
        case AT_LIGHT:
            p.aF = Lerp(55, 92, e); p.eF = Lerp(75, 0, e); p.lean += 8 * e;
            break;
        case AT_HEAVY:
            if (a->ch == CH_CLAUDINHO)
            {
                p.aF = Lerp(55, 88, e); p.eF = Lerp(75, 4, e); p.aB = Lerp(35, 84, e); p.eB = Lerp(85, 8, e); p.lean += 14 * e; p.lF += 12 * e;
            }
            else if (a->ch == CH_CODINHO)
            {
                if (wind > 0) { p.aF = Lerp(55, 172, wind); p.eF = Lerp(75, 25, wind); p.lean -= 10 * wind; p.aB = Lerp(35, 150, wind); }
                else { p.aF = Lerp(60, 82, e); p.eF = 4; p.aB = 76; p.eB = 10; p.lean = 6 + 24 * e; p.rootY += 10 * e; }
            }
            else
            {
                p.lF = Lerp(22, 106, e); p.kF = Lerp(18, 0, e); p.lean = Lerp(6, -20, e); p.aB = 110; p.eB = 30; p.aF = 40; p.eF = 40;
                p.lB = -8; p.kB = 6;
            }
            break;
        case AT_LOW:
            p = PCrouch();
            p.lF = Lerp(78, 88, e); p.kF = Lerp(122, 0, e); p.lean = 16 + 10 * e; p.aB = 120; p.eB = 30;
            break;
        case AT_FWDH: /* soco longo: o corpo inteiro vai junto */
            if (wind > 0) { p.aF = Lerp(55, 30, wind); p.eF = Lerp(75, 120, wind); p.lean -= 6 * wind; }
            else { p.aF = Lerp(60, 90, e); p.eF = Lerp(60, 0, e); p.aB = 30; p.eB = 90; p.lean = 6 + 20 * e; p.lF = 22 + 22 * e; p.lB = -18 - 14 * e; }
            break;
        case AT_UPPER: /* uppercut: abaixa e sobe com o braco para o alto */
            if (wind > 0) { p = PCrouch(); p.aF = 20; p.eF = 110; p.lean = 18; }
            else { p.aF = Lerp(60, 168, e); p.eF = Lerp(90, 8, e); p.aB = 40; p.eB = 80; p.lean = -10 * e; p.rootY = 6 - 18 * e; p.lF = 30; p.kF = 10; }
            break;
        case AT_AIR:
            p = PJump();
            p.lF = Lerp(70, 50, e); p.kF = Lerp(100, 0, e); p.aF = 120; p.lean = 10;
            break;
        case AT_SPECIAL:
            if (a->ch == CH_CLAUDINHO) { p.aF = 96; p.eF = 30; p.aB = 86; p.eB = 50; p.lean = -2; p.head = 4; }
            else if (a->ch == CH_CODINHO)
            {
                if (wind > 0) { p = PCrouch(); p.lean = 30; p.aF = 20; p.eF = 90; }
                else { p.lean = 30; p.aF = 92; p.eF = 0; p.aB = 40; p.eB = 90; p.lF = 50; p.kF = 20; p.lB = -50; p.kB = 30; p.rootY = 14; }
                if (a->caught) { p.lean = 18; float q = sinf(gt * 40); p.aF = 80 + 15 * q; p.eF = 10; p.aB = 80 - 15 * q; p.eB = 10; }
            }
            else { p.aF = 160; p.eF = 15; p.aB = 145; p.eB = 25; p.lean = -6; p.rootY = -14; }
            break;
        default: break;
        }
    }
    return p;
}

static void DrawPuppet(CharId ch, float x, float y, int face, float s, Pose p, float flash, float vx)
{
    if (ch == CH_GRAV && p.lean > -80) y -= (13 + 4 * sinf(gt * 2.4f)) * s; /* flutua */
    Skel k = BuildSkel(ch, x, y, face, s, p);
    if (ch == CH_CLAUDINHO) DrawClaudinho(&k, p, gt, flash, vx);
    else if (ch == CH_CODINHO) DrawCodinho(&k, p, gt, flash, vx);
    else DrawGrav(&k, p, gt, flash, vx);
}

/* ------------------------------------------------------------------ Elira: escolha do quadro */
static bool OnGround(Fighter *a);
/* quadro de um golpe: preparo usa os quadros [0, a0), ativo usa [a0, a1], recuperacao o resto */
static int AtkIdx(Fighter *a, int n, int a0, int a1, float st, float ac, float rc)
{
    int i;
    float t = a->atkT;
    if (ac < IAF_ELIRA_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ELIRA_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ELIRA_ACTIVE_VISUAL; } /* segura o impacto */
    if (t < st) i = a0 > 0 ? (int)(t / st * a0) : 0;
    else if (t < st + ac) i = a0 + (a1 > a0 ? (int)((t - st) / ac * (a1 - a0 + 1)) : 0);
    else
    {
        int nr = n - 1 - a1;
        i = nr > 0 ? a1 + 1 + (int)((t - st - ac) / rc * nr) : a1;
    }
    return i;
}
static int AtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc) { return EAFrame(anim, AtkIdx(a, EA_COUNT[anim], a0, a1, st, ac, rc)); }
static int AtkFrame2(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc) { return E2Frame(anim, AtkIdx(a, E2_COUNT[anim], a0, a1, st, ac, rc)); }
/* quadros de impacto escolhidos no pacote (o calculo automatico pega o canhao, nao o membro) */
#define EP_PUNCH 4
#define EP_KICK 3
#define EP_UPPER 4 /* uppercut provisorio: inicio da vitoria, canhao subindo */
#define EP_CHARGE_TOP 8 /* disparo carregado: orbe maior na boca do canhao */
/* queda nova (E2_KO), presa a fisica: impacto (0) no acerto; no ar, pes saindo (1) subindo, voo inclinado (2) no
   alto, quase horizontal (3) descendo; no chao, bate de costas (4) no instante do pouso, quica (5), deitada (6) e
   deitada parada (7) enquanto estiver caida. Os quadros no ar guardam a altura da grade da arte; essa altura extra
   some conforme ela desce (yoff), para o pouso nao dar salto. */
static int EliraKoFrame(Fighter *a, float *yoff)
{
    if (!a->down && a->stT < IAF_ELIRA_KO_IMPACT) return E2Frame(E2_KO, 0); /* stT zera no acerto */
    if (!OnGround(a))
    {
        int k = a->vy < -200 ? 1 : (a->vy < 200 ? 2 : 3);
        const EFrame *e = &EF2[E2_FIRST[E2_KO] + k];
        float lift = (e->ay - e->h) * EliraFrameScale(E2Frame(E2_KO, k), 1.0f); /* altura do quadro acima da linha dos pes na grade */
        float h = IAF_GROUND_Y - a->y;
        *yoff = lift * (1.0f - Clamp(h / IAF_ELIRA_KO_APEX, 0.0f, 1.0f));
        return E2Frame(E2_KO, k);
    }
    float g = a->groundT;
    if (g < 0.07f) return E2Frame(E2_KO, 4);  /* bate de costas */
    if (g < 0.14f) return E2Frame(E2_KO, 5);  /* quica */
    if (g < 0.24f) return E2Frame(E2_KO, 6);  /* deitada */
    return E2Frame(E2_KO, 7 + ((int)(g * 5) % 2)); /* deitada, com as estrelas girando (7-8) */
}
/* sprites novos: quadro do estado, ou -1 quando a animacao nao tem arte nova (usa a atual) */
static int EliraFrameIdxV2(Fighter *a, float *yoff)
{
    if (a->st == ST_KO) return EliraKoFrame(a, yoff); /* nocaute: cai e fica deitada */
    if (a->down)
    { /* caida: deitada nova ate o levantar; nos ultimos 0,36 s, o levantar novo em 7 passos iguais: deitada
         (emenda com a deitada da queda, mesmo lugar e tamanho), ergue o tronco, sentada, apoia o canhao,
         ajoelhada, levanta e guarda */
        if (a->downT > 0.36f) return EliraKoFrame(a, yoff);
        return E2Frame(E2_GETUP, (int)((0.36f - a->downT) / 0.36f * E2_COUNT[E2_GETUP]));
    }
    if (a->st == ST_LOSE) return E2Frame(E2_DEFEAT, (int)(a->stT * 10)); /* cai e fica no ultimo quadro */
    if (a->st == ST_WIN) return E2Frame(E2_WIN, (int)(a->stT * 10));
    if (a->st == ST_HIT)
    { /* dano agachada: tranco (1), cabeca para tras (2) ate quase o fim do atordoamento, volta (3) */
        if ((!OnGround(a) || a->vy < 0) && !a->grabbed) return EliraKoFrame(a, yoff); /* lancada: voa como na queda */
        if (a->hitCrouch) return E2Frame(E2_HIT_CROUCH, a->stT < 0.06f ? 1 : (a->stun > 0.08f ? 2 : 3));
        /* dano em pe (stT zera a cada acerto): impacto (1) no instante do acerto, tranco maximo (3) no meio do
           atordoamento, recuperacao (4) no fim; atordoamento curto (fraco = 0,20 s) pula o tranco (2) */
        float tot = a->stT + fmaxf(a->stun, 0), p = tot > 0 ? a->stT / tot : 1;
        if (tot < IAF_ELIRA_HIT_SHORT) return E2Frame(E2_HIT, p < 0.3f ? 0 : (p < 0.65f ? 2 : 3));
        return E2Frame(E2_HIT, p < 0.2f ? 0 : (p < 0.38f ? 1 : (p < 0.7f ? 2 : 3)));
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_ELIRA][a->atk < AT_SPECIAL ? a->atk : 0];
        float t = a->atkT;
        switch (a->atk)
        {
        /* preparo = quadros [0, a0); ativo = [a0, a1] (o de maior alcance, E2_PEAK, no ativo); recuperacao = o resto */
        case AT_LIGHT: return AtkFrame2(a, E2_PUNCH, 3, 3, d->st, d->ac, d->rc);        /* 6 (HD): guarda, recolhe, JAB com a mao livre (3), volta */
        case AT_HEAVY: return AtkFrame2(a, E2_KICK, 3, 4, d->st, d->ac, d->rc);         /* 7: joelho sobe, chute alto (3-4), desce */
        case AT_FWDH: return AtkFrame2(a, E2_PUNCH_HEAVY, 4, 5, d->st, d->ac, d->rc);   /* 8 (HD): gira e puxa (0-3), CANHAO esticado com a onda (4-5), recolhe */
        case AT_UPPER: return AtkFrame2(a, E2_UPPER, 3, 5, d->st, d->ac, d->rc);        /* 8 (HD): agacha (0-2), sobe girando o canhao em arco (3-5), cai */
        case AT_LOW: return AtkFrame2(a, E2_SWEEP, 3, 4, d->st, d->ac, d->rc);          /* 7: perna estica (3-4) e recolhe */
        case AT_AIR: return AtkFrame2(a, E2_AIR, 3, 4, d->st, d->ac, d->rc);            /* 6 (HD): encolhida, prepara (1-2), VOADORA com o pe esticado (3-4), encolhe */
        case AT_SPECIAL:
        { /* 10 (HD): guarda, estica o canhao, CARGA (0-4) no preparo; DISPARO (5-7, o canhao treme segurando o
             raio) enquanto o raio esta na tela; fumaca (8) e guarda (9) na recuperacao */
            float st = SP_ST[CH_ELIRA], ac = SP_AC[CH_ELIRA], rc = SP_RC[CH_ELIRA];
            if (t < st) return E2Frame(E2_SPECIAL, (int)(t / st * 5));
            if (t < st + ac) return E2Frame(E2_SPECIAL, 5 + ((int)((t - st) / 0.06f) % 3));
            return E2Frame(E2_SPECIAL, (t - st - ac) < rc * 0.55f ? 8 : 9);
        }
        default: return -1;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    {
        if (a->crouch) return -1; /* defesa agachada: a atual */
        if (a->shieldHit > 0) return E2Frame(E2_DEF, 3); /* bloqueou: o escudo treme (3 <-> 4) */
        return E2Frame(E2_DEF, 1 + (int)(a->shieldT / 0.04f)); /* ergue o canhao, abre o escudo e fica no ultimo */
    }
    if (a->st == ST_DASH) /* agacha, impulso, desliza (2) com o rastro ciano, freia e volta a guarda */
        return E2Frame(E2_DASH, (int)(a->dashT / IAF_DASH_TIME * E2_COUNT[E2_DASH]));
    if (a->st == ST_JUMP)
    { /* sai do chao com os jatos (1), sobe encolhendo (2-4), no alto (5), desce abrindo as pernas (6) */
        if (a->stT < 0.06f && a->vy < 0) return E2Frame(E2_JUMP, 1);
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return E2Frame(E2_JUMP, 2 + (int)(k * 4.99f));
    }
    if (a->st == ST_WALK && !a->crouch)
    { /* andar novo: para a frente e para tras, em loop */
        int anim = (a->vx * a->face) < 0 ? E2_WALK_B : E2_WALK_F;
        return E2Frame(anim, (int)(a->anim * 12) % E2_COUNT[anim]);
    }
    if (a->crouch)
    { /* abaixa e fica no ultimo quadro (agachada parada) */
        int n = E2_COUNT[E2_CROUCH]; /* o quadro 0 e a guarda em pe */
        return E2Frame(E2_CROUCH, 1 + (int)(a->stT / 0.15f * (n - 1)));
    }
    if (a->st == ST_IDLE) return E2Frame(E2_IDLE, (int)(gt * 9) % E2_COUNT[E2_IDLE]); /* parada HD: respira e pisca */
    return -1;
}
static int EliraFrameIdx(Fighter *a, float *yoff)
{
    *yoff = 0;
    if (EliraV2())
    {
        int f = EliraFrameIdxV2(a, yoff);
        if (f >= 0) return f;
    }
    if (a->st == ST_KO) return EAFrame(EA_KO, (int)(a->stT / 0.045f));
    if (a->down)
    { /* caida: deitada; ao fim, levantando */
        if (a->downT > 0.36f) return EAFrame(EA_KO, EA_COUNT[EA_KO] - 1);
        return EAFrame(EA_GETUP, (int)((1 - a->downT / 0.36f) * EA_COUNT[EA_GETUP]));
    }
    if (a->st == ST_LOSE) return EAFrame(EA_DEFEAT, (int)(a->stT * 12) % EA_COUNT[EA_DEFEAT]);
    if (a->st == ST_WIN) return EAFrame(EA_WIN, (int)(a->stT * 12));
    if (a->st == ST_HIT)
    {
        if (a->hitCrouch) return EAFrame(EA_HIT_CROUCH, a->stT < 0.12f ? 0 : 1);
        return EAFrame(EA_HIT, (int)(a->stT * 26));
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_ELIRA][a->atk < AT_SPECIAL ? a->atk : 0];
        float t = a->atkT;
        switch (a->atk)
        {
        case AT_LIGHT: return AtkFrame(a, EA_PUNCH, EP_PUNCH, EP_PUNCH, d->st, d->ac, d->rc);
        case AT_HEAVY: return AtkFrame(a, EA_KICK, EP_KICK, EP_KICK + 1, d->st, d->ac, d->rc);
        case AT_FWDH: return AtkFrame(a, EA_PUNCH_HEAVY, EA_PEAK[EA_PUNCH_HEAVY], EA_PEAK[EA_PUNCH_HEAVY], d->st, d->ac, d->rc);
        case AT_UPPER:
        { /* provisorio: canhao subindo (inicio da vitoria) e voltando */
            float ac = fmaxf(d->ac, IAF_ELIRA_ACTIVE_VISUAL), rc = fmaxf(d->rc - (ac - d->ac), 0.02f);
            if (t < d->st) return EAFrame(EA_WIN, (int)(t / d->st * EP_UPPER));
            if (t < d->st + ac) return EAFrame(EA_WIN, EP_UPPER);
            return EAFrame(EA_WIN, EP_UPPER - (int)((t - d->st - ac) / rc * EP_UPPER));
        }
        case AT_LOW: return AtkFrame(a, EA_SWEEP, 2, 2, d->st, d->ac, d->rc); /* provisorio: ficha antiga */
        case AT_AIR: return AtkFrame(a, EA_KICK, EP_KICK, EP_KICK + 1, d->st, d->ac, d->rc); /* chute do pacote no ar */
        case AT_SPECIAL:
        { /* Rajada Temporal: o orbe cresce na boca do canhao durante a carga; no disparo sai o nucleo do jogo */
            float st = SP_ST[CH_ELIRA];
            if (t < st) return EAFrame(EA_CHARGED_SHOT, (int)(t / st * (EP_CHARGE_TOP + 1)));
            return EAFrame(EA_CHARGED_SHOT, t < st + 0.08f ? 0 : EA_COUNT[EA_CHARGED_SHOT] - 1);
        }
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* defesa (escudo aprovado): 1o quadro ao entrar, 2o enquanto segura, 3o ao bloquear */
        int anim = a->crouch ? EA_DEF_CROUCH : EA_DEF;
        if (a->shieldHit > 0) return EAFrame(anim, 2);
        return EAFrame(anim, a->shieldT < 0.08f ? 0 : 1);
    }
    if (a->st == ST_DASH) return EAFrame(EA_DASH, (int)(a->dashT / IAF_DASH_TIME * EA_COUNT[EA_DASH]));
    if (a->st == ST_JUMP)
    { /* sobe (quadros 0-6) e desce (7-13) conforme a velocidade */
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return EAFrame(EA_JUMP, 2 + (int)(k * (EA_COUNT[EA_JUMP] - 4)));
    }
    if (a->crouch)
    {
        if (a->stT < 0.2f) return EAFrame(EA_CROUCH, (int)(a->stT / 0.2f * EA_COUNT[EA_CROUCH]));
        return EAFrame(EA_CROUCH_IDLE, (int)(gt * 9) % EA_COUNT[EA_CROUCH_IDLE]);
    }
    if (a->st == ST_WALK)
    {
        bool back = (a->vx * a->face) < 0;
        int anim = back ? EA_WALK_B : EA_WALK_F;
        return EAFrame(anim, (int)(a->anim * 12) % EA_COUNT[anim]);
    }
    return EAFrame(EA_IDLE, (int)(gt * 9) % EA_COUNT[EA_IDLE]); /* a parada do pacote ja respira */
}

/* ------------------------------------------------------------------ Claudinho: atlas de luta
   Gerado fora do repositorio a partir do pacote de sprites (quadros 256x161, pixel art de 2 px).
   Ampliado com filtro POINT: 2x = 4 px de tela por pixel da arte, ~204 px de altura (como a Elira). */
#include "iafight_claudinho.h"
static Texture2D texClaudinho;
#define CL_SCALE 6.0f /* a arte nova e a mascote em 124x80 px nativos: 6x (~144 px de altura parada) */
#define CL_FRONT 130.0f /* do centro ate o cristal do prisma (na frente do corpo): feixe e pulso de luz */
#define CL_CRYSTAL_Y 90.0f /* altura do cristal acima dos pes (px) */
#define CL_IMPACT_TIME 0.30f /* leque de luz do impacto do especial: duracao dos 6 quadros (s) */
#define CL_BEAM_REACH 420.0f /* alcance do pulso de luz do especial sem ataque para refletir (o feixe do desenho vai a ~470 px) */
#define CL_STRIKE_REACH 174.0f /* ponta do pe (chute frontal) no quadro mais esticado */
/* equilibrio do prisma (o especial do Claudinho causava ~6x o dano do especial dos outros) */
#define CL_PRISM_COUNTER_DMG 60.0f /* feixe de resposta quando o prisma apara um golpe */
#define CL_REFLECT_MULT 0.7f       /* dano do projetil refletido em relacao ao original */
static int CAFrame(int anim, int i)
{
    int n = CA_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return CA_FIRST[anim] + i;
}
static int CALoop(int anim, float t) { return CA_FIRST[anim] + ((int)(t / CA_DUR[anim]) % CA_COUNT[anim]); }
/* desenha o quadro f com os pes em (x, yFeet); espelha quando face < 0 */
static void DrawCF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const CFrame *e = &CF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texClaudinho, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texClaudinho, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1] (punho/pe esticado), recuperacao o resto */
static int ClaudinhoAtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc)
{
    int n = CA_COUNT[anim], i;
    float t = a->atkT;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return CAFrame(anim, i);
}
static int IaHitIdx(Fighter *a);      /* definidas mais abaixo, junto dos quadros comuns do Codinho e do Gravinho */
static bool IaLaunched(Fighter *a);
/* queda presa a fisica (8 quadros): tranco no acerto, no ar rodando (1-2), bate no chao no pouso, quica e fica caida */
static int ClaudinhoFallIdx(Fighter *a)
{
    if (!a->down && a->stT < 0.06f) return 0; /* stT zera no acerto */
    if (!OnGround(a)) return a->vy < 0 ? 1 : 2;
    float g = a->groundT;
    return g < 0.07f ? 3 : (g < 0.14f ? 4 : (g < 0.24f ? 5 : (g < 0.34f ? 6 : 7)));
}
static int ClaudinhoFrameIdx(Fighter *a)
{
    if (a->st == ST_KO || IaLaunched(a)) return CAFrame(CA_KNOCKDOWN, ClaudinhoFallIdx(a));
    if (a->down)
    { /* caido; o levantar ocupa os ultimos 0,36 s */
        if (a->downT > 0.36f) return CAFrame(CA_KNOCKDOWN, ClaudinhoFallIdx(a));
        return CAFrame(CA_GETUP, (int)((0.36f - a->downT) / 0.36f * CA_COUNT[CA_GETUP]));
    }
    if (a->st == ST_LOSE) return CAFrame(CA_DEFEAT, (int)(a->stT / CA_DUR[CA_DEFEAT]));
    if (a->st == ST_WIN) return CALoop(CA_VICTORY, a->stT);
    if (a->st == ST_HIT)
    { /* dano em pe (5 quadros): tranco, tranco maximo enquanto dura o atordoamento, volta; agachado (4) como o do Codinho */
        if (a->hitCrouch) return CAFrame(CA_HURT_CROUCH, IaHitIdx(a));
        return CAFrame(CA_HURT, a->stT < 0.04f ? 0 : (a->stT < 0.08f ? 1 : (a->stun > 0.08f ? 2 : (a->stun > 0.04f ? 3 : 4))));
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_CLAUDINHO][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return ClaudinhoAtkFrame(a, CA_JAB, 1, 3, d->st, d->ac, d->rc);     /* 6: dois socos (1 e 3) */
        case AT_HEAVY: return ClaudinhoAtkFrame(a, CA_FKICK, 2, 3, d->st, d->ac, d->rc);   /* 7: chute frontal esticado (2-3) */
        case AT_FWDH: return ClaudinhoAtkFrame(a, CA_HEAVY, 2, 4, d->st, d->ac, d->rc);    /* 8: braco esticado (2-4) */
        case AT_UPPER: return ClaudinhoAtkFrame(a, CA_UPPER, 2, 4, d->st, d->ac, d->rc);   /* 8: agacha, sobe com o braco (2-4) */
        case AT_LOW: return ClaudinhoAtkFrame(a, CA_SWEEP, 2, 4, d->st, d->ac, d->rc);     /* 7: deita e varre (2-4) */
        case AT_AIR: return ClaudinhoAtkFrame(a, CA_AIRKICK, 2, 4, d->st, d->ac, d->rc);   /* 6: encolhe, voadora (2-4) */
        case AT_SPECIAL:
        { /* prisma: a carga (8) forma o cristal enquanto o escudo esta de pe; depois (ou ao refletir) o feixe (quadros 2-7) */
            float st = SP_ST[CH_CLAUDINHO], ac = SP_AC[CH_CLAUDINHO], rc = SP_RC[CH_CLAUDINHO];
            if (a->atkT < st + ac) return CAFrame(CA_CHARGE, (int)(a->atkT / (st + ac) * CA_COUNT[CA_CHARGE]));
            return CAFrame(CA_BLAST, 2 + (int)((a->atkT - st - ac) / rc * (CA_COUNT[CA_BLAST] - 2)));
        }
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* guarda: cruza os bracos (sobe e segura o ultimo quadro); no bloqueio, a faisca */
        if (a->shieldHit > 0 && !a->crouch) return CAFrame(CA_BLOCK_HIT, a->shieldHit > 0.07f ? 1 : 2);
        return CAFrame(a->crouch ? CA_BLOCK_CROUCH : CA_BLOCK, (int)(a->shieldT / 0.05f));
    }
    if (a->st == ST_DASH) return CAFrame(CA_DASH, (int)(a->dashT / IAF_DASH_TIME * CA_COUNT[CA_DASH]));
    if (a->st == ST_JUMP) return CAFrame(CA_JUMP, 1 + (int)((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED) * 4.99f)); /* 1-5: sobe, gira, prepara o pouso */
    if (a->crouch) return CAFrame(CA_CROUCH, (int)(a->stT / 0.035f));
    if (a->st == ST_WALK) return CALoop((a->vx * a->face) < 0 ? CA_WALK_B : CA_WALK_F, a->anim);
    return CALoop(CA_IDLE, gt);
}

/* ------------------------------------------------------------------ Codinho e Gravinho: quadros comuns
   Os dois atlas (sprites novos, feitos no ChatGPT) tem as mesmas animacoes de reacao com o mesmo numero de
   quadros: dano em pe e agachado (4: guarda, tranco, tranco maximo, volta), queda (7: tranco, 2 no ar, bate no
   chao, 2 quicando, caido parado) e levantar (6). Estas funcoes dao o indice DENTRO da animacao. */
static int IaHitIdx(Fighter *a) { return a->stT < 0.05f ? 1 : (a->stun > 0.08f ? 2 : 3); }
/* queda presa a fisica: tranco no acerto, no ar subindo (1) e descendo (2), bate no chao no instante do pouso */
static int IaFallIdx(Fighter *a)
{
    if (!a->down && a->stT < 0.06f) return 0; /* stT zera no acerto */
    if (!OnGround(a)) return a->vy < 0 ? 1 : 2;
    float g = a->groundT;
    return g < 0.07f ? 3 : (g < 0.14f ? 4 : (g < 0.24f ? 5 : 6));
}
static bool IaLaunched(Fighter *a) { return a->st == ST_HIT && (!OnGround(a) || a->vy < 0) && !a->grabbed; }
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1] (o de maior alcance), recuperacao o resto */
static int IaAtkIdx(Fighter *a, int n, int a0, int a1, float st, float ac, float rc)
{
    float t = a->atkT;
    int i;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return i;
}
#define IA_IDLE_DUR 0.10f /* parada: segundos por quadro (8 quadros) */
#define IA_WALK_DUR 0.07f /* andar: segundos por quadro (8 quadros) */
#define IA_SP_FLASH 0.10f /* especial do Gravinho: quadro do disparo na tela (s) */

/* ------------------------------------------------------------------ Gravinho: atlas de luta
   Gerado fora do repositorio (ia_novos_tool/montar.py) a partir das tiras novas do Victor. O atlas guarda
   pixels logicos; o jogo amplia 2x com filtro POINT (~196 px de altura parada, proporcional a Elira/Claudinho/Codinho).
   A flutuacao continua no codigo (GravHover); o brilho embaixo das pontas ja vem no desenho. */
#include "iafight_gravinho.h"
static Texture2D texGrav;
#define AG_SCALE 2.0f
/* equilibrio do Gravinho (simulacao CPU x CPU contra Elira e Claudinho) */
#define AG_WELL_SLAM_DMG 110.0f /* queda no fim do poco gravitacional */
static int AGFrame(int anim, int i)
{
    int n = AA_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return AA_FIRST[anim] + i;
}
static int AGLoop(int anim, float t, float dur) { return AA_FIRST[anim] + ((int)(t / dur) % AA_COUNT[anim]); }
static void DrawAF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const AFrame *e = &AF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texGrav, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texGrav, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* flutuacao: o "A" fica um pouco acima do chao, subindo e descendo (menos caido) */
static float GravHover(Fighter *a)
{
    if (a->st == ST_KO || a->down || a->st == ST_LOSE || IaLaunched(a)) return 0;
    return 13 + 4 * sinf(gt * 2.4f);
}
static int GravAtkFrame(Fighter *a, int anim, int a0, int a1, const Atk *d)
{
    return AGFrame(anim, IaAtkIdx(a, AA_COUNT[anim], a0, a1, d->st, d->ac, d->rc));
}
static int GravFrameIdx(Fighter *a)
{
    if (a->st == ST_KO || IaLaunched(a)) return AGFrame(AA_KO, IaFallIdx(a));
    if (a->down)
    { /* caido; o levantar ocupa os ultimos 0,36 s */
        if (a->downT > 0.36f) return AGFrame(AA_KO, IaFallIdx(a));
        return AGFrame(AA_GETUP, (int)((0.36f - a->downT) / 0.36f * AA_COUNT[AA_GETUP]));
    }
    if (a->st == ST_LOSE) return AGFrame(AA_DEFEAT, (int)(a->stT * 10)); /* murcha e fica no ultimo */
    if (a->st == ST_WIN) return AGFrame(AA_VICTORY, (int)(a->stT * 10));  /* gira e fica de ponta-cabeca */
    if (a->st == ST_HIT) return AGFrame(a->hitCrouch ? AA_HIT_CROUCH : AA_HIT, IaHitIdx(a));
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_GRAV][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return GravAtkFrame(a, AA_JAB, 2, 2, d);     /* 5: recolhe, ESTICA a ponta, recolhe */
        case AT_HEAVY: return GravAtkFrame(a, AA_KICK, 2, 4, d);    /* 7: inclina, chicote alto (2-4), volta */
        case AT_FWDH: return GravAtkFrame(a, AA_HEAVY, 3, 4, d);    /* 7: encolhe, tomba, cabecada (3-4), volta */
        case AT_UPPER: return GravAtkFrame(a, AA_UPPER, 2, 5, d);   /* 8: achata, coluna esticada (2-5), desce */
        case AT_LOW: return GravAtkFrame(a, AA_LOWKICK, 4, 4, d);   /* 7: rola, ponta rente ao chao (4), volta */
        case AT_AIR:
            if (OnGround(a)) /* pisao: tocou o chao ainda no golpe -> pancada no chao com a onda de choque */
            {
                float g = a->groundT;
                return AGFrame(AA_SLAM, g < 0.06f ? 4 : (g < 0.14f ? 5 : (g < 0.24f ? 6 : 7)));
            }
            return GravAtkFrame(a, AA_AIR, 3, 3, d); /* 6: fecha, abre as pontas, mergulho com o cone (3) */
        case AT_SPECIAL:
        { /* 12: sobe e carrega (0-5) no preparo; o DISPARO (6) comeca junto com o poco (t = SP_ST) e fica
             IA_SP_FLASH s; depois segura a aura, dobra puxando (9) e volta */
            float st = SP_ST[CH_GRAV], t = a->atkT, rest = SP_AC[CH_GRAV] + SP_RC[CH_GRAV] - IA_SP_FLASH;
            if (t < st) return AGFrame(AA_SPECIAL, (int)(t / st * 6));
            if (t < st + IA_SP_FLASH) return AGFrame(AA_SPECIAL, 6);
            return AGFrame(AA_SPECIAL, 7 + (int)((t - st - IA_SP_FLASH) / rest * 5));
        }
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* escudo: abre (1-4) e fica erguido; no bloqueio, a faisca no escudo */
        if (a->shieldHit > 0 && !a->crouch) return AGFrame(AA_BLOCK_HIT, a->shieldHit > 0.07f ? 1 : 2);
        return AGFrame(a->crouch ? AA_BLOCK_CROUCH : AA_BLOCK, 1 + (int)(a->shieldT / 0.04f));
    }
    if (a->st == ST_DASH) return AGFrame(AA_DASH, (int)(a->dashT / IAF_DASH_TIME * AA_COUNT[AA_DASH]));
    if (a->st == ST_JUMP) return AGFrame(AA_JUMP, 1 + (int)((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED) * 6));
    if (a->crouch) return AGFrame(AA_CROUCH, (int)(a->stT / 0.035f));
    if (a->st == ST_WALK) return AGLoop((a->vx * a->face) < 0 ? AA_WALK_B : AA_WALK_F, a->anim, IA_WALK_DUR);
    return AGLoop(AA_IDLE, gt, IA_IDLE_DUR);
}

/* ------------------------------------------------------------------ Codinho: atlas de luta
   Gerado fora do repositorio (ia_novos_tool/montar.py) a partir das tiras novas do Victor. O atlas guarda
   pixels logicos; 2x na tela = ~200 px de altura parada, como o antigo (Elira ~218, Claudinho ~204). */
#include "iafight_codinho.h"
static Texture2D texCodinho;
#define XC_SCALE 2.0f
#define XC_FRONT 76.0f /* do centro ate a frente da nuvem: placa de defesa e agarrao do especial */
#define XC_LUNGE_MULT 3.4f /* avanco do corpo nos golpes em relacao aos outros (a luva alcanca pouco) */
#define IAF_CODINHO_ALT_TINT ((Color){150, 255, 185, 255}) /* sprite do Codinho no espelho: luvas e rosto verdes */
static int XAFrame(int anim, int i)
{
    int n = XA_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return XA_FIRST[anim] + i;
}
static int XALoop(int anim, float t, float dur) { return XA_FIRST[anim] + ((int)(t / dur) % XA_COUNT[anim]); }
static void DrawXF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const XFrame *e = &XF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texCodinho, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texCodinho, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
static int CodinhoAtkFrame(Fighter *a, int anim, int a0, int a1, const Atk *d)
{
    return XAFrame(anim, IaAtkIdx(a, XA_COUNT[anim], a0, a1, d->st, d->ac, d->rc));
}
/* explosao verde do golpe final do deploy forcado (efeito sem o Codinho, no ponto do impacto) */
static struct { bool on; float x, y, t0; int face; } cxBoom;
#define CX_BOOM_DUR 0.07f /* segundos por quadro da explosao */
static void DrawCodinhoBoom(void)
{
    if (!cxBoom.on || !texCodinho.id) return;
    int i = (int)((gt - cxBoom.t0) / CX_BOOM_DUR);
    if (i < 0 || i >= XA_COUNT[XA_FX_IMPACT]) { cxBoom.on = false; return; }
    DrawXF(XA_FIRST[XA_FX_IMPACT] + i, cxBoom.x, cxBoom.y, cxBoom.face, XC_SCALE, WHITE, 0);
}
static int CodinhoFrameIdx(Fighter *a)
{
    if (a->st == ST_KO || IaLaunched(a)) return XAFrame(XA_KO, IaFallIdx(a));
    if (a->down)
    { /* caido; o levantar ocupa os ultimos 0,36 s */
        if (a->downT > 0.36f) return XAFrame(XA_KO, IaFallIdx(a));
        return XAFrame(XA_GETUP, (int)((0.36f - a->downT) / 0.36f * XA_COUNT[XA_GETUP]));
    }
    if (a->st == ST_LOSE) return XAFrame(XA_DEFEAT, (int)(a->stT * 10)); /* murcha e cai de joelhos */
    if (a->st == ST_WIN) return XAFrame(XA_VICTORY, (int)(a->stT * 10));  /* socos no ar e pose de campeao */
    if (a->st == ST_HIT) return XAFrame(a->hitCrouch ? XA_HIT_CROUCH : XA_HIT, IaHitIdx(a));
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_CODINHO][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return CodinhoAtkFrame(a, XA_LIGHT, 2, 2, d);     /* 5: gira o ombro, JAB esticado, recolhe */
        case AT_HEAVY: return CodinhoAtkFrame(a, XA_KICK, 2, 4, d);      /* 7: joelho, perna esticada no alto (2-4) */
        case AT_FWDH: return CodinhoAtkFrame(a, XA_LONG, 3, 4, d);       /* 7: passo, direto muito esticado (3-4) */
        case AT_UPPER: return CodinhoAtkFrame(a, XA_UPPER, 3, 5, d);     /* 8: afunda, luva para o alto (3-5), desce */
        case AT_LOW: return CodinhoAtkFrame(a, XA_LOWKICK, 3, 4, d);     /* 7: agacha, varre, perna esticada (3-4) */
        case AT_AIR: return CodinhoAtkFrame(a, XA_AIR, 2, 3, d);         /* 6: encolhe, martelada descendo (2-3) */
        case AT_SPECIAL:
        { /* deploy forcado: compila (carga) no preparo; investida com o direto; preso: jab, direto e dois ganchos
             (um soco por golpe da sequencia), puxa as luvas e o golpe final; depois recua */
            float st = SP_ST[CH_CODINHO], ac = SP_AC[CH_CODINHO], t = a->atkT;
            if (t < st) return XAFrame(XA_CHARGE, 3 + (int)(t / st * 5)); /* o >_ fica verde e a barra enche */
            if (a->caught)
            {
                if (a->spHits < 4) return XAFrame(XA_SPECIAL, 2 * a->spHits + (fmodf(a->spT, 0.09f) < 0.045f ? 0 : 1));
                return XAFrame(XA_SPECIAL, a->spT < 0.43f ? 8 : 9);
            }
            if (t < st + ac) return XAFrame(XA_SPECIAL, 2 + ((int)(t * 12) % 2)); /* investida: direto com rastro */
            if (a->spHits >= 4 && t < st + ac + 0.14f) return XAFrame(XA_SPECIAL, 10); /* golpe final */
            return XAFrame(XA_SPECIAL, 11);
        }
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* guarda fechada: junta as luvas (1-4) e segura; no bloqueio, a faisca nas luvas */
        if (a->shieldHit > 0 && !a->crouch) return XAFrame(XA_GUARD_HIT, a->shieldHit > 0.07f ? 1 : 2);
        return XAFrame(a->crouch ? XA_GUARD_CROUCH : XA_GUARD, 1 + (int)(a->shieldT / 0.04f));
    }
    if (a->st == ST_DASH) return XAFrame(XA_DASH, (int)(a->dashT / IAF_DASH_TIME * XA_COUNT[XA_DASH]));
    if (a->st == ST_JUMP) return XAFrame(XA_JUMP, 1 + (int)((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED) * 6));
    if (a->crouch) return XAFrame(XA_CROUCH, (int)(a->stT / 0.035f));
    if (a->st == ST_WALK) return XALoop((a->vx * a->face) < 0 ? XA_WALK_B : XA_WALK_F, a->anim, IA_WALK_DUR);
    return XALoop(XA_IDLE, gt, IA_IDLE_DUR);
}

/* ------------------------------------------------------------------ Iara: atlas de luta (personagem de colab)
   Sereia do jogo parceiro: nao tem pernas, flutua numa poca e os chutes sao golpes de cauda. O atlas
   (iafight_iara.h, gerado fora do repositorio a partir das tiras da Iara) e gerado na escala da luta
   (IAF_IARA_ESCALA): desenhada em 1x com filtro POINT; o cartao COLAB usa um retrato pre-escalado. Sem rasteira no pacote: o golpe baixo
   e a pose agachada com um chicote de agua desenhado rente ao chao (IaraDrawLowWhip). */
#include "iafight_iara.h"
static Texture2D texIara;
#define IR_FRONT IRK(70.0f) /* do centro (meio da poca) ate a frente das maos: onda do especial */
#define IR_DRAW (IAF_IARA_ESCALA / IR_ATLAS_ESCALA) /* 1 quando o atlas foi gerado na escala da luta (nitido) */
#define IAF_IARA_ALT_TINT ((Color){200, 160, 255, 255}) /* espelho: agua puxada para o violeta */
static int IRFrame(int anim, int i)
{
    int n = IR_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return IR_FIRST[anim] + i;
}
static int IRLoop(int anim, float t, float fps) { return IR_FIRST[anim] + ((int)(t * fps) % IR_COUNT[anim]); }
static void DrawIRF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const IFrame *e = &IRF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texIara, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texIara, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* efeitos (onda e impacto do especial): ancorados no centro */
static void DrawIRFC(int f, Vector2 c, int face, float sc, Color tint)
{
    const IFrame *e = &IRF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float ax = face > 0 ? e->ax : e->w - e->ax;
    if (face < 0) src.width = -src.width;
    DrawTexturePro(texIara, src, (Rectangle){roundf(c.x - ax * sc), roundf(c.y - e->ay * sc), e->w * sc, e->h * sc}, (Vector2){0, 0}, 0, tint);
}
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1], recuperacao o resto */
static int IaraAtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc)
{
    int n = IR_COUNT[anim], i;
    float t = a->atkT;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return IRFrame(anim, i);
}
/* especial (Canto do Rio): no preparo ela canta e vira a forma monstruosa (60%) e carrega a agua (40%); o
   quadro do grito (IR_PEAK) sai junto com a onda do jogo (t = SP_ST); depois o recuo e a volta a forma normal */
#define IR_SP_TRANS 0.6f
#define IR_SP_FLASH 0.10f
static int IaraSpecialFrame(float t, float st, float rest)
{
    int pk = IR_PEAK[IR_SPECIAL], n = IR_COUNT[IR_SPECIAL];
    if (t < st * IR_SP_TRANS) return IRFrame(IR_TRANSFORM, (int)(t / (st * IR_SP_TRANS) * IR_COUNT[IR_TRANSFORM]));
    if (t < st) return IRFrame(IR_SPECIAL, 1 + (int)((t - st * IR_SP_TRANS) / (st * (1 - IR_SP_TRANS)) * (pk - 1)));
    if (t < st + IR_SP_FLASH) return IRFrame(IR_SPECIAL, pk);
    return IRFrame(IR_SPECIAL, pk + 1 + (int)((t - st - IR_SP_FLASH) / rest * (n - pk - 1)));
}
/* queda presa a fisica: arremessada (1) subindo, de costas (2) descendo; no chao o respingo (3) no pouso e
   deitada (4-6) */
static int IaraKoFrame(Fighter *a)
{
    if (!a->down && a->st == ST_KO && a->stT < 0.06f) return IRFrame(IR_KO, 0);
    if (!OnGround(a)) return IRFrame(IR_KO, a->vy < 0 ? 1 : 2);
    float g = a->groundT;
    return IRFrame(IR_KO, g < 0.10f ? 3 : (g < 0.18f ? 4 : (g < 0.26f ? 5 : 6)));
}
static int IaraFrameIdx(Fighter *a)
{
    if (a->st == ST_KO) return IaraKoFrame(a);
    if (a->down)
    { /* caida: deitada; no fim, levantando */
        if (a->downT > 0.36f) return IaraKoFrame(a);
        return IRFrame(IR_GETUP, (int)((1 - a->downT / 0.36f) * IR_COUNT[IR_GETUP]));
    }
    if (a->st == ST_LOSE) return IRFrame(IR_LOSE, (int)(a->stT * 8)); /* afunda na poca e fica */
    if (a->st == ST_WIN) return IRFrame(IR_WIN, (int)(a->stT * 9));   /* sobe na coluna de agua e fica */
    if (a->st == ST_HIT)
    {
        if ((!OnGround(a) || a->vy < 0) && !a->grabbed) return IRFrame(IR_KO, a->vy < 0 ? 1 : 2); /* lancada */
        float tot = a->stT + fmaxf(a->stun, 0), p = tot > 0 ? a->stT / tot : 1;
        if (a->hitCrouch) return IRFrame(IR_HIT_CROUCH, p < 0.25f ? 1 : (p < 0.75f ? 2 : 3));
        return IRFrame(IR_HIT, p < 0.25f ? 1 : (p < 0.75f ? 2 : 3)); /* tranco, tranco maximo, volta */
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_IARA][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT:
        { /* 5: guarda, ombro, GARRA (com os riscos), recolhe, guarda. O quadro do ombro (1), com o braco atras da
             cabeca e o corpo inclinado para tras, parece um tranco de dano: o preparo fica na guarda (0) */
            int f = IaraAtkFrame(a, IR_JAB, 2, 2, d->st, d->ac, d->rc);
            return f == IRFrame(IR_JAB, 1) ? IRFrame(IR_JAB, 0) : f;
        }
        case AT_HEAVY: return IaraAtkFrame(a, IR_TAIL, 3, 4, d->st, d->ac, d->rc);   /* 7: cauda para tras, chicote alto (3-4) */
        case AT_FWDH: return IaraAtkFrame(a, IR_LONG, 3, 4, d->st, d->ac, d->rc);    /* 7: recua, mechas lancadas (3-4) */
        case AT_UPPER: return IaraAtkFrame(a, IR_UPPER, 3, 5, d->st, d->ac, d->rc);  /* 8: afunda, jato, garra no alto (3-5) */
        case AT_AIR: return IaraAtkFrame(a, IR_AIR, 2, 3, d->st, d->ac, d->rc);      /* 6: cauda recolhida, chicote para baixo */
        case AT_LOW: return IRFrame(IR_CROUCH, IR_COUNT[IR_CROUCH] - 1);             /* agachada; o chicote e desenhado */
        case AT_SPECIAL: return IaraSpecialFrame(a->atkT, SP_ST[CH_IARA], SP_AC[CH_IARA] + SP_RC[CH_IARA] - IR_SP_FLASH);
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* defesa: cruza os bracos e a parede de agua sobe da poca; bloqueou: o respingo na parede */
        if (a->crouch) return IRFrame(IR_BLOCK_CROUCH, 1 + (int)(a->shieldT / 0.05f));
        if (a->shieldHit > 0) return IRFrame(IR_BLOCK_HIT, 1);
        return IRFrame(IR_BLOCK, 1 + (int)(a->shieldT / 0.05f));
    }
    if (a->st == ST_DASH) return IRFrame(IR_DASH, (int)(a->dashT / IAF_DASH_TIME * IR_COUNT[IR_DASH]));
    if (a->st == ST_JUMP)
    { /* salta da poca (1), sobe (2-3), alto (4), desce com a cauda para baixo (5-6) */
        if (a->stT < 0.06f && a->vy < 0) return IRFrame(IR_JUMP, 1);
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return IRFrame(IR_JUMP, 2 + (int)(k * 4.99f));
    }
    if (a->crouch) return IRFrame(IR_CROUCH, (int)(a->stT / 0.04f));
    if (a->st == ST_WALK) return IRLoop((a->vx * a->face) < 0 ? IR_WALK_B : IR_WALK_F, a->anim, 12);
    return IRLoop(IR_IDLE, gt, 8);
}
/* golpe baixo improvisado: chicote de agua que sai da cauda e varre rente ao chao ate a ponta do golpe */
static void IaraDrawLowWhip(Fighter *a, float jx)
{
    if (a->st != ST_ATK || a->atk != AT_LOW) return;
    const Atk *d = &ATK[CH_IARA][AT_LOW];
    float t = a->atkT, grow = Clamp(t / (d->st + d->ac * 0.5f), 0.0f, 1.0f);
    float fade = t < d->st + d->ac ? 1.0f : 1 - Clamp((t - d->st - d->ac) / d->rc, 0.0f, 1.0f);
    if (fade <= 0) return;
    Color deep = {17, 96, 106, 255}, mid = {59, 122, 129, 255}, foam = {214, 236, 238, 255};
    float x0 = a->x + jx + a->face * IRK(18), len = (d->rx - IRK(18)) * EaseOut(grow);
    const int N = 14;
    Vector2 prev = {x0, a->y - IRK(14)};
    for (int i = 1; i <= N; i++)
    {
        float u = i / (float)N;
        float h = IRK(14 + 22 * sinf(u * PI) * (1 - u * 0.4f) + 4 * sinf(gt * 30 + u * 9)); /* arco baixo que ondula */
        Vector2 p = {x0 + a->face * len * u, a->y - h};
        DrawLineEx(prev, p, IRK(16 - 8 * u), Fade(deep, 0.85f * fade));
        DrawLineEx(prev, p, IRK(9 - 4 * u), Fade(mid, 0.9f * fade));
        DrawLineEx((Vector2){prev.x, prev.y - 4}, (Vector2){p.x, p.y - 4}, 2.5f, Fade(foam, 0.7f * fade * u));
        prev = p;
    }
    if (grow >= 1 && fade > 0.5f)
        for (int k = 0; k < 3; k++) /* respingo na ponta */
            DrawCircleV((Vector2){prev.x + a->face * (6 + k * 7), prev.y - 8 - k * 6 + 3 * sinf(gt * 40 + k)}, 3.5f - k, Fade(foam, fade));
}

/* ------------------------------------------------------------------ AURA_67: atlas de luta (personagem de colab)
   Caveira vermelha do jogo parceiro (antes CAVEIRA): sem corpo, a cabeca e os dois bracos de osso flutuam soltos.
   O atlas (iafight_aura67.h, gerado fora do repositorio a partir das tiras da AURA_67) ja vem na escala da luta:
   desenho em 1x com filtro POINT. As sombras desenhadas nas tiras sairam (o jogo desenha a sua). */
#include "iafight_aura67.h"
static Texture2D texAura;
#define IAF_AURA_ALT_TINT ((Color){150, 190, 255, 255}) /* espelho: osso puxado para o roxo */
static int AUFrame(int anim, int i)
{
    int n = AU_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return AU_FIRST[anim] + i;
}
static int AULoop(int anim, float t, float fps) { return AU_FIRST[anim] + ((int)(t * fps) % AU_COUNT[anim]); }
static void DrawUF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const UFrame *e = &AUF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texAura, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texAura, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* efeito (impacto das garras do especial): ancorado no centro */
static void DrawUFC(int f, Vector2 c, int face, float sc, Color tint)
{
    const UFrame *e = &AUF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float ax = face > 0 ? e->ax : e->w - e->ax;
    if (face < 0) src.width = -src.width;
    DrawTexturePro(texAura, src, (Rectangle){roundf(c.x - ax * sc), roundf(c.y - e->ay * sc), e->w * sc, e->h * sc}, (Vector2){0, 0}, 0, tint);
}
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1], recuperacao o resto */
static int AuraAtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc)
{
    int n = AU_COUNT[anim], i;
    float t = a->atkT;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return AUFrame(anim, i);
}
/* Falha Critica: no preparo ela se desfaz em glitch (carga 0-7); na janela ativa reaparece colada no oponente e
   roda as garras (especial 0-5) e a mordida (parte 2, 0-3), com os acertos nos quadros de impacto; volta (parte 2, 4-5) */
#define AU_SP_SEQ 10                                   /* quadros da sequencia: especial 0-5 + parte 2 0-3 */
static const int AU_SP_HIT[4] = {3, 5, 7, 9};          /* garra da frente, garra de tras, as duas, mordida */
static int AuraSpecialFrame(float t)
{
    float st = SP_ST[CH_AURA], ac = SP_AC[CH_AURA], rc = SP_RC[CH_AURA];
    if (t < st) return AUFrame(AU_CHARGE, (int)(t / st * AU_COUNT[AU_CHARGE]));
    if (t < st + ac)
    {
        int k = (int)((t - st) / ac * AU_SP_SEQ);
        return k < AU_COUNT[AU_SPECIAL] ? AUFrame(AU_SPECIAL, k) : AUFrame(AU_SPECIAL2, k - AU_COUNT[AU_SPECIAL]);
    }
    return AUFrame(AU_SPECIAL2, 4 + (int)((t - st - ac) / rc * 2));
}
/* sumida no glitch (fim da carga ate reaparecer): nada a acerta */
static bool AuraGhost(const Fighter *a)
{
    return a->ch == CH_AURA && a->st == ST_ATK && a->atk == AT_SPECIAL && a->atkT > SP_ST[CH_AURA] * 0.6f && a->atkT < SP_ST[CH_AURA] + 0.03f;
}
/* queda presa a fisica: tranco (0), arremessada (1-2), bate no chao (3) e caida (4-6) */
static int AuraKoFrame(Fighter *a)
{
    if (!a->down && a->st == ST_KO && a->stT < 0.06f) return AUFrame(AU_KO, 0);
    if (!OnGround(a)) return AUFrame(AU_KO, a->vy < 0 ? 1 : 2);
    float g = a->groundT;
    return AUFrame(AU_KO, g < 0.10f ? 3 : (g < 0.18f ? 4 : (g < 0.26f ? 5 : 6)));
}
static int AuraFrameIdx(Fighter *a)
{
    if (a->st == ST_KO) return AuraKoFrame(a);
    if (a->down)
    { /* caida; no fim os ossos voltam e ela se remonta */
        if (a->downT > 0.36f) return AuraKoFrame(a);
        return AUFrame(AU_GETUP, (int)((1 - a->downT / 0.36f) * AU_COUNT[AU_GETUP]));
    }
    if (a->st == ST_LOSE) return AUFrame(AU_LOSE, (int)(a->stT * 8)); /* os bracos caem e ela se desfaz pela metade */
    if (a->st == ST_WIN) return AUFrame(AU_WIN, (int)(a->stT * 9));   /* sobe rindo e fica */
    if (a->st == ST_HIT)
    {
        if ((!OnGround(a) || a->vy < 0) && !a->grabbed) return AUFrame(AU_KO, a->vy < 0 ? 1 : 2); /* lancada */
        float tot = a->stT + fmaxf(a->stun, 0), p = tot > 0 ? a->stT / tot : 1;
        /* o 2o quadro do dano e o flash branco: so no comeco do tranco */
        if (a->hitCrouch) return AUFrame(AU_HIT_CROUCH, p < 0.25f ? 1 : (p < 0.75f ? 2 : 3));
        return AUFrame(AU_HIT, p < 0.18f ? 1 : (p < 0.75f ? 2 : 3));
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_AURA][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return AuraAtkFrame(a, AU_JAB, 2, 2, d->st, d->ac, d->rc);     /* 5: puxa a mao, GARRA esticada (2), recolhe */
        case AT_HEAVY: return AuraAtkFrame(a, AU_BITE, 3, 4, d->st, d->ac, d->rc);    /* 7: recua e abre a boca, MORDE (3-4) */
        case AT_FWDH: return AuraAtkFrame(a, AU_LONG, 3, 4, d->st, d->ac, d->rc);     /* 7: o braco solta em corrente, mao longe (3-4) */
        case AT_UPPER: return AuraAtkFrame(a, AU_UPPER, 3, 5, d->st, d->ac, d->rc);   /* 8: desce, garras sobem (3-5) */
        case AT_LOW: return AuraAtkFrame(a, AU_LOW, 3, 4, d->st, d->ac, d->rc);       /* 7: agachada, garra varre o chao (3-4) */
        case AT_AIR: return AuraAtkFrame(a, AU_AIR, 2, 3, d->st, d->ac, d->rc);       /* 6: mergulha de cabeca (2-3) */
        case AT_SPECIAL: return AuraSpecialFrame(a->atkT);
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* defesa: bracos cruzados em X na frente da caveira; bloqueou: a faisca nos ossos */
        if (a->crouch) return AUFrame(AU_BLOCK_CROUCH, 1 + (int)(a->shieldT / 0.05f));
        if (a->shieldHit > 0) return AUFrame(AU_BLOCK_HIT, 1);
        return AUFrame(AU_BLOCK, 1 + (int)(a->shieldT / 0.05f));
    }
    if (a->st == ST_DASH) return AUFrame(AU_DASH, (int)(a->dashT / IAF_DASH_TIME * AU_COUNT[AU_DASH]));
    if (a->st == ST_JUMP)
    { /* empurra o ar (1), sobe de bracos abertos (2-4), desce de bracos para cima (5-6) */
        if (a->stT < 0.06f && a->vy < 0) return AUFrame(AU_JUMP, 1);
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return AUFrame(AU_JUMP, 2 + (int)(k * 4.99f));
    }
    if (a->crouch) return AUFrame(AU_CROUCH, (int)(a->stT / 0.04f));
    if (a->st == ST_WALK) return AULoop((a->vx * a->face) < 0 ? AU_WALK_B : AU_WALK_F, a->anim, 12);
    return AULoop(AU_IDLE, gt, 8);
}

/* ------------------------------------------------------------------ LIA: atlas de luta (personagem de colab)
   Garota Y2K do jogo parceiro: luta com o fichario rosa, o chute de tenis, o fio do fone do MP3 e o CD. O atlas
   (iafight_lia.h, gerado fora do repositorio a partir das tiras da LIA) ja vem na escala da luta: desenho em 1x,
   filtro POINT. Todas as folhas no modelo chibi da parada.
   PAPO ENCANTADO: carga, discurso e balao (projetil); se o balao acerta, o oponente fica ENCANTADO (parado) e ela
   faz sozinha a finalizacao (fichariada giratoria), com a->caught = modo finalizacao. */
#include "iafight_lia.h"
static Texture2D texLia;
#define IAF_LIA_ALT_TINT ((Color){170, 215, 255, 255}) /* espelho: rosa puxado para o azul */
#define LI_CHARM_T 2.0f   /* tempo encantado (s) */
#define LI_FINAL_T 0.90f  /* duracao da finalizacao (s) */
#define LI_FINAL_HIT 0.58f /* quando a fichariada giratoria acerta (quadro 5) */
static int LIFrame(int anim, int i)
{
    int n = LI_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return LI_FIRST[anim] + i;
}
static int LILoop(int anim, float t, float fps) { return LI_FIRST[anim] + ((int)(t * fps) % LI_COUNT[anim]); }
static void DrawLF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const LFrame *e = &LIF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texLia, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texLia, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* efeitos (balao e encantado): ancorados no centro */
static void DrawLFC(int f, Vector2 c, int face, float sc, Color tint)
{
    const LFrame *e = &LIF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float ax = face > 0 ? e->ax : e->w - e->ax;
    if (face < 0) src.width = -src.width;
    DrawTexturePro(texLia, src, (Rectangle){roundf(c.x - ax * sc), roundf(c.y - e->ay * sc), e->w * sc, e->h * sc}, (Vector2){0, 0}, 0, tint);
}
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1], recuperacao o resto */
static int LiaAtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc)
{
    int n = LI_COUNT[anim], i;
    float t = a->atkT;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return LIFrame(anim, i);
}
/* Papo Encantado: carga (abre o celular, 0-7) no preparo; o discurso (0-7) no resto, com o balao saindo no inicio.
   Finalizacao (caught): fecha o celular (0-1), avanca girando o fichario (2-4), acerta (5) e volta (6-7) */
static int LiaSpecialFrame(Fighter *a)
{
    float t = a->atkT, st = SP_ST[CH_LIA], rest = SP_AC[CH_LIA] + SP_RC[CH_LIA];
    if (a->caught) return LIFrame(LI_FINAL, (int)(t / LI_FINAL_T * LI_COUNT[LI_FINAL]));
    if (t < st) return LIFrame(LI_CHARGE, (int)(t / st * LI_COUNT[LI_CHARGE]));
    return LIFrame(LI_SPEECH, (int)((t - st) / rest * LI_COUNT[LI_SPEECH]));
}
/* queda presa a fisica: tranco (0), lancada (1-2), cai de costas (3-4), quica (5) e deitada (6-7) */
static int LiaKoFrame(Fighter *a)
{
    if (!a->down && a->st == ST_KO && a->stT < 0.06f) return LIFrame(LI_KO, 0);
    if (!OnGround(a)) return LIFrame(LI_KO, a->vy < 0 ? 1 : 2);
    float g = a->groundT;
    return LIFrame(LI_KO, g < 0.08f ? 3 : (g < 0.16f ? 4 : (g < 0.24f ? 5 : (g < 0.32f ? 6 : 7))));
}
static int LiaFrameIdx(Fighter *a)
{
    if (a->st == ST_KO) return LiaKoFrame(a);
    if (a->down)
    { /* caida; no fim se levanta (apoia os cotovelos, senta, pega o fichario, levanta) */
        if (a->downT > 0.36f) return LiaKoFrame(a);
        return LIFrame(LI_GETUP, (int)((1 - a->downT / 0.36f) * LI_COUNT[LI_GETUP]));
    }
    if (a->st == ST_LOSE) return LIFrame(LI_LOSE, (int)(a->stT * 8)); /* ajoelhada abracando o fichario e fica */
    if (a->st == ST_WIN) return LILoop(LI_WIN, a->stT, 8);            /* selfie em loop */
    if (a->st == ST_HIT)
    {
        if ((!OnGround(a) || a->vy < 0) && !a->grabbed) return LIFrame(LI_KO, a->vy < 0 ? 1 : 2); /* lancada */
        float tot = a->stT + fmaxf(a->stun, 0), p = tot > 0 ? a->stT / tot : 1;
        if (a->hitCrouch) return LIFrame(LI_HIT_CROUCH, p < 0.25f ? 1 : (p < 0.75f ? 2 : 3));
        return LIFrame(LI_HIT, p < 0.2f ? 1 : (p < 0.5f ? 2 : (p < 0.8f ? 3 : 4))); /* jogada para tras, desliza, volta brava */
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_LIA][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return LiaAtkFrame(a, LI_JAB, 2, 3, d->st, d->ac, d->rc);   /* 6: puxa o fichario, FICHARIADA (2-3), volta */
        case AT_HEAVY: return LiaAtkFrame(a, LI_KICK, 2, 3, d->st, d->ac, d->rc);  /* 7: gira o quadril, CHUTE alto (2-3) */
        case AT_FWDH: return LiaAtkFrame(a, LI_LONG, 4, 4, d->st, d->ac, d->rc);   /* 8: tira o MP3, ESTALA o fio (4), enrola */
        case AT_UPPER: return LiaAtkFrame(a, LI_UPPER, 3, 5, d->st, d->ac, d->rc); /* 8: agacha, fichario de baixo para cima (3-5) */
        case AT_LOW: return LiaAtkFrame(a, LI_LOW, 3, 4, d->st, d->ac, d->rc);     /* 7: abaixa, RASTEIRA com o tenis (3-4) */
        case AT_AIR: return LiaAtkFrame(a, LI_AIR, 3, 4, d->st, d->ac, d->rc);     /* 6: puxa o CD e lanca em diagonal (3-4) */
        case AT_SPECIAL: return LiaSpecialFrame(a);
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* ergue o fichario como escudo (0-2) e segura (3); agachada: atras do fichario; bloqueou: defesa_impacto */
        if (a->crouch) return LIFrame(LI_BLOCK_CROUCH, (int)(a->shieldT / 0.05f)); /* agachada atras do fichario */
        if (a->shieldHit > 0) return LIFrame(LI_BLOCK_HIT, 1 + (int)((0.15f - a->shieldHit) / 0.05f)); /* o fichario treme e volta */
        return LIFrame(LI_BLOCK, (int)(a->shieldT / 0.05f));
    }
    if (a->st == ST_DASH) return LIFrame(LI_DASH, (int)(a->dashT / IAF_DASH_TIME * LI_COUNT[LI_DASH]));
    if (a->st == ST_JUMP)
    { /* salta com o punho erguido (1-2), encolhe no alto (3-4), desce (5-6) */
        if (a->stT < 0.06f && a->vy < 0) return LIFrame(LI_JUMP, 1);
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return LIFrame(LI_JUMP, 2 + (int)(k * 4.99f));
    }
    if (a->crouch) return LIFrame(LI_CROUCH, (int)(a->stT / 0.04f));
    if (a->st == ST_WALK) return LILoop((a->vx * a->face) < 0 ? LI_WALK_B : LI_WALK_F, a->anim, 12);
    return LILoop(LI_IDLE, gt, 8);
}
/* coracoes girando sobre a cabeca de quem esta encantado (logo acima da caixa do corpo) */
static Rectangle Hurt(Fighter *a);
static void DrawCharm(Fighter *a)
{
    if (a->charmT <= 0 || !texLia.id) return;
    float k = Clamp(a->charmT / 0.25f, 0.0f, 1.0f);
    Rectangle h = Hurt(a);
    DrawLFC(LILoop(LI_CHARM, gt, 12), (Vector2){a->x, h.y - 18 + 4 * sinf(gt * 5)}, 1, 1.0f, Fade(WHITE, k));
}

/* ------------------------------------------------------------------ PROFUNDINHO: atlas de luta (lutador principal)
   Baleia azul mestre de kung fu: socos em corrente, chute lateral, palmas com a meia-lua de agua, palma do geiser,
   rasteira e chute voador. O atlas (iafight_profundinho.h, gerado fora do repositorio a partir das tiras do PROFUNDINHO)
   ja vem na escala da luta: desenho em 1x, filtro POINT. Na derrota ele NAO cai: desmaia em pe, ainda em guarda.
   DRAGAO DAS PROFUNDEZAS: medita (carga), parte numa voadora e solta o dragao de agua, um projetil grande que
   avanca a frente dele e morde (2 acertos; o ultimo derruba). Como projetil, o prisma do Claudinho reflete. */
#include "iafight_profundinho.h"
static Texture2D texProf;
#define IAF_PROF_ALT_TINT ((Color){140, 255, 215, 255}) /* espelho: azul puxado para o verde-agua */
#define DS_DRAGON_LIFE 0.78f  /* tempo do dragao avancando (s); depois se desfaz em ondas */
#define DS_DRAGON_FADE 0.16f  /* o dragao se desfazendo (quadros 6-7), sem acertar */
#define DS_DRAGON_VX 780.0f   /* velocidade do dragao (px/s): ~610 px de alcance */
#define DS_FLY_VX 620.0f      /* velocidade da voadora atras do dragao (px/s) */
static int DSFrame(int anim, int i)
{
    int n = DS_COUNT[anim];
    if (i < 0) i = 0;
    if (i >= n) i = n - 1;
    return DS_FIRST[anim] + i;
}
static int DSLoop(int anim, float t, float fps) { return DS_FIRST[anim] + ((int)(t * fps) % DS_COUNT[anim]); }
static void DrawDF(int f, float x, float yFeet, int face, float sc, Color tint, float flash)
{
    const DFrame *e = &DSF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float left = face > 0 ? x - e->ax * sc : x - (e->w - e->ax) * sc;
    if (face < 0) src.width = -src.width;
    Rectangle dst = {roundf(left), roundf(yFeet - e->ay * sc), e->w * sc, e->h * sc};
    DrawTexturePro(texProf, src, dst, (Vector2){0, 0}, 0, tint);
    if (flash > 0)
    {
        BeginBlendMode(BLEND_ADDITIVE);
        DrawTexturePro(texProf, src, dst, (Vector2){0, 0}, 0, Fade(WHITE, flash));
        EndBlendMode();
    }
}
/* efeitos (dragao e mordida): ancorados no centro */
static void DrawDFC(int f, Vector2 c, int face, float sc, Color tint)
{
    const DFrame *e = &DSF[f];
    Rectangle src = {e->x, e->y, e->w, e->h};
    float ax = face > 0 ? e->ax : e->w - e->ax;
    if (face < 0) src.width = -src.width;
    DrawTexturePro(texProf, src, (Rectangle){roundf(c.x - ax * sc), roundf(c.y - e->ay * sc), e->w * sc, e->h * sc}, (Vector2){0, 0}, 0, tint);
}
/* golpe: preparo usa os quadros [0, a0), ativo [a0, a1], recuperacao o resto */
static int ProfAtkFrame(Fighter *a, int anim, int a0, int a1, float st, float ac, float rc)
{
    int n = DS_COUNT[anim], i;
    float t = a->atkT;
    if (ac < IAF_ACTIVE_VISUAL) { rc = fmaxf(rc - (IAF_ACTIVE_VISUAL - ac), 0.02f); ac = IAF_ACTIVE_VISUAL; }
    if (t < st) i = (int)(t / st * a0);
    else if (t < st + ac) i = a0 + (int)((t - st) / ac * (a1 - a0 + 1));
    else i = a1 + 1 + (int)((t - st - ac) / rc * (n - 1 - a1));
    return DSFrame(anim, i);
}
/* Dragao das Profundezas: medita e a agua sobe (carga, 0-7); na janela ativa, impulso (1) e a voadora (2-5);
   na recuperacao aterrissa derrapando (6) e volta a guarda (7) */
static int ProfSpecialFrame(Fighter *a)
{
    float t = a->atkT, st = SP_ST[CH_PROF], ac = SP_AC[CH_PROF], rc = SP_RC[CH_PROF];
    if (t < st) return DSFrame(DS_CHARGE, (int)(t / st * DS_COUNT[DS_CHARGE]));
    if (t < st + ac) return DSFrame(DS_FLYKICK, 1 + (int)((t - st) / ac * 5));
    return DSFrame(DS_FLYKICK, (t - st - ac) < rc * 0.6f ? 6 : 7);
}
/* queda presa a fisica: tranco (0), lancado (1), rola como uma bola (2-4) e fica deitado com as bolhas (5-7) */
static int ProfKoFrame(Fighter *a)
{
    if (!OnGround(a)) return DSFrame(DS_KO, a->vy < 0 ? 1 : 2);
    float g = a->groundT;
    if (g < 0.08f) return DSFrame(DS_KO, 3);
    if (g < 0.16f) return DSFrame(DS_KO, 4);
    if (g < 0.26f) return DSFrame(DS_KO, 5);
    return DSFrame(DS_KO, 6 + ((int)(g * 3) % 2)); /* bolhinhas tontas */
}
static int ProfFrameIdx(Fighter *a)
{
    if (a->st == ST_KO || a->st == ST_LOSE) return DSFrame(DS_LOSE, (int)(a->stT * 8)); /* desmaia EM PE e fica no ultimo quadro */
    if (a->down)
    { /* derrubado; no fim faz o kip-up do kung fu e ajeita a faixa */
        if (a->downT > 0.36f) return ProfKoFrame(a);
        return DSFrame(DS_GETUP, (int)((1 - a->downT / 0.36f) * DS_COUNT[DS_GETUP]));
    }
    if (a->st == ST_WIN) return DSFrame(DS_WIN, (int)(a->stT * 8)); /* reverencia do kung fu; o ultimo quadro fica */
    if (a->st == ST_HIT)
    {
        if ((!OnGround(a) || a->vy < 0) && !a->grabbed) return DSFrame(DS_KO, a->vy < 0 ? 1 : 2); /* lancado */
        float tot = a->stT + fmaxf(a->stun, 0), p = tot > 0 ? a->stT / tot : 1;
        if (a->hitCrouch) return DSFrame(DS_HIT_CROUCH, p < 0.25f ? 1 : (p < 0.75f ? 2 : 3));
        return DSFrame(DS_HIT, p < 0.2f ? 0 : (p < 0.5f ? 1 : (p < 0.8f ? 2 : 3))); /* amassa, jatinho de susto, recua */
    }
    if (a->st == ST_ATK)
    {
        const Atk *d = &ATK[CH_PROF][a->atk < AT_SPECIAL ? a->atk : 0];
        switch (a->atk)
        {
        case AT_LIGHT: return ProfAtkFrame(a, DS_JAB, 1, 4, d->st, d->ac, d->rc);   /* 6: socos em CORRENTE (1-4), guarda */
        case AT_HEAVY: return ProfAtkFrame(a, DS_KICK, 3, 3, d->st, d->ac, d->rc);  /* 7: ergue a perna (0-2), CHUTE LATERAL (3), recolhe */
        case AT_FWDH: return ProfAtkFrame(a, DS_LONG, 3, 4, d->st, d->ac, d->rc);   /* 8: puxa as palmas (0-2), PALMAS e meia-lua (3-4), desfaz */
        case AT_UPPER: return ProfAtkFrame(a, DS_UPPER, 3, 4, d->st, d->ac, d->rc); /* 8: agacha (0-2), PALMA ascendente e GEISER (3-4), desce */
        case AT_LOW: return ProfAtkFrame(a, DS_LOW, 3, 4, d->st, d->ac, d->rc);     /* 7: abaixa (0-2), RASTEIRA (3-4), volta agachado */
        case AT_AIR: return ProfAtkFrame(a, DS_AIR, 3, 4, d->st, d->ac, d->rc);     /* 6: CHUTE VOADOR em diagonal (3-4) */
        case AT_SPECIAL: return ProfSpecialFrame(a);
        default: break;
        }
    }
    if (a->shieldOn || a->st == ST_BLOCK)
    { /* cruza as nadadeiras (0-1) e segura (2-3); no impacto, o respingo da defesa_impacto (1-2) */
        if (a->crouch) return DSFrame(DS_BLOCK_CROUCH, (int)(a->shieldT / 0.05f));
        if (a->shieldHit > 0) return DSFrame(DS_BLOCK_HIT, a->shieldHit > 0.08f ? 1 : 2);
        return DSFrame(DS_BLOCK, 1 + (int)(a->shieldT / 0.05f));
    }
    if (a->st == ST_DASH) return DSFrame(DS_DASH, (int)(a->dashT / IAF_DASH_TIME * DS_COUNT[DS_DASH]));
    if (a->st == ST_JUMP)
    { /* sai do chao esticado (1), cambalhota como uma bola (2-4) e abre na pose de garca (5) */
        if (a->stT < 0.06f && a->vy < 0) return DSFrame(DS_JUMP, 1);
        float k = Clamp((a->vy + IAF_JUMP_SPEED) / (2 * IAF_JUMP_SPEED), 0.0f, 1.0f);
        return DSFrame(DS_JUMP, 2 + (int)(k * 3.99f));
    }
    if (a->crouch) return DSFrame(DS_CROUCH, (int)(a->stT / 0.04f));
    if (a->st == ST_WALK) return DSLoop((a->vx * a->face) < 0 ? DS_WALK_B : DS_WALK_F, a->anim, 12);
    return DSLoop(DS_IDLE, gt, 8);
}
/* quadro do dragao: surge do redemoinho (0), avanca em S (1-4), MORDE no acerto (5), se desfaz (6-7) */
static int ProfDragonFrame(float t, bool biting)
{
    if (t >= DS_DRAGON_LIFE) return DSFrame(DS_DRAGON, 6 + (int)((t - DS_DRAGON_LIFE) / DS_DRAGON_FADE * 2));
    if (biting) return DSFrame(DS_DRAGON, 5);
    if (t < 0.08f) return DSFrame(DS_DRAGON, 0);
    return DSFrame(DS_DRAGON, 1 + ((int)((t - 0.08f) * 10) % 4));
}

/* ------------------------------------------------------------------ desenho de um lutador */
/* rastro do golpe: arco translucido na cor do lutador, varrendo o caminho do membro que golpeia
   (angulos em graus a partir da frente; positivo = para baixo) */
static void DrawAttackTrail(Fighter *a, float jx)
{
    if (a->st != ST_ATK || a->atk < AT_LIGHT || a->atk > AT_UPPER) return;
    const Atk *d = &ATK[a->ch][a->atk];
    float act = fmaxf(d->ac, IAF_ACTIVE_VISUAL), t = a->atkT - d->st, lead = 0.04f, life = act + 0.10f;
    if (t < -lead || t > life) return;
    float k = t < 0 ? (t + lead) / lead : 1 - Clamp((t - act) / (life - act), 0.0f, 1.0f); /* entra rapido, some no fim */
    float prog = Clamp((t + lead) / (act + lead), 0.0f, 1.0f);
    float cy, r, a0, a1;
    switch (a->atk)
    {
    case AT_LIGHT: cy = a->y - d->top + d->h * 0.5f; r = d->rx * 0.62f; a0 = -16; a1 = 16; break;
    case AT_HEAVY:
        if (a->ch == CH_CODINHO && texCodinho.id) { cy = a->y - 95; r = d->rx * 0.7f; a0 = 30; a1 = -6; } /* chute alto do sprite */
        else if (a->ch == CH_CODINHO) { cy = a->y - 120; r = d->rx * 0.8f; a0 = -80; a1 = 35; }  /* martelada descendo */
        else if (a->ch == CH_CLAUDINHO) { cy = a->y - 130; r = d->rx * 0.62f; a0 = -14; a1 = 14; } /* empurrao reto */
        else { cy = a->y - 105; r = d->rx * 0.72f; a0 = 70; a1 = -55; }                          /* chute subindo */
        break;
    case AT_LOW: cy = a->y - 70; r = d->rx * 0.68f; a0 = 20; a1 = 62; break;
    case AT_FWDH: cy = a->y - d->top + d->h * 0.5f; r = d->rx * 0.66f; a0 = -10; a1 = 10; break; /* reto e longo */
    case AT_UPPER: cy = a->y - 90; r = 110 + d->rx * 0.2f; a0 = 50; a1 = -85; break;              /* sobe em arco */
    default: cy = a->y - d->top + 20; r = d->rx * 0.7f; a0 = -25; a1 = 60; break; /* chute aereo, para baixo */
    }
    Color c = FCol(a);
    Vector2 o = {a->x + jx + a->face * 8, cy}, prev = {0}, tip = {0};
    float cur = Lerp(a0, a1, prog);
    const int N = 16;
    for (int i = 0; i <= N; i++)
    {
        float u = i / (float)N, an = Lerp(a0, cur, u) * DEG2RAD;
        Vector2 p = {o.x + a->face * cosf(an) * r, o.y + sinf(an) * r};
        if (i > 0)
        {
            DrawLineEx(prev, p, 4 + 12 * u, Fade(c, k * 0.6f * (0.25f + 0.75f * u)));
            DrawLineEx(prev, p, 1.5f + 3 * u, Fade(WHITE, k * 0.45f * u));
        }
        prev = p;
        tip = p;
    }
    DrawCircleV(tip, 4 + 3 * k, Fade(WHITE, k * 0.5f));
}

static void DrawShadow(float x, float w)
{
    DrawEllipse((int)x, (int)IAF_GROUND_Y + 2, (int)w, 9, Fade(BLACK, 0.45f));
}
/* poses do agarrao com os quadros que cada lutador ja tem: segura com o fraco esticado, arremessa com o soco longo */
static void GrabPose(Fighter *g)
{
    const Atk *l = &ATK[g->ch][AT_LIGHT], *h = &ATK[g->ch][AT_FWDH];
    float t = g->atkT;
    if (t < IAF_GRAB_HOLD) { g->atk = AT_LIGHT; g->atkT = l->st + l->ac * 0.5f; }
    else { g->atk = AT_FWDH; g->atkT = h->st + (t - IAF_GRAB_HOLD) / IAF_GRAB_RECOVER * (h->ac + h->rc); }
}
static void DrawFighter(Fighter *a)
{
    Fighter gp;
    if (a->st == ST_ATK && a->atk == AT_GRAB) { gp = *a; GrabPose(&gp); a = &gp; }
    float flash = a->flash > 0 ? Clamp(a->flash / 0.12f, 0.0f, 1.0f) * 0.8f : 0;
    float alt = IAF_GROUND_Y - a->y;
    float jx = a->hitShake > 0 ? (Rand01() - 0.5f) * 2 * IAF_HIT_SHAKE_PX : 0; /* tremor no impacto */
    DrawShadow(a->x, (a->ch == CH_CLAUDINHO && texClaudinho.id ? 100 : (a->ch == CH_GRAV && texGrav.id ? 84 : (a->ch == CH_CODINHO && texCodinho.id ? 84 : (a->ch == CH_IARA && texIara.id ? IRK(62) : (a->ch == CH_AURA && texAura.id ? 66 : (a->ch == CH_LIA && texLia.id ? 58 : (a->ch == CH_PROF && texProf.id ? 66 : 46))))))) - fminf(alt, 200) * 0.12f);
    if (a->ch == CH_IARA && texIara.id && alt > 30 && a->st != ST_KO)
    { /* no ar a poca fica no chao: aneis de agua embaixo dela */
        float k = Clamp(1 - alt / 420, 0.3f, 1.0f);
        DrawEllipseLines((int)a->x, (int)IAF_GROUND_Y, (int)IRK(54 * k), (int)IRK(9 * k), Fade(CHCOL[CH_IARA], 0.8f));
        DrawEllipseLines((int)a->x, (int)IAF_GROUND_Y, (int)IRK(34 * k), (int)IRK(6 * k), Fade(CHCOL[CH_IARA], 0.5f));
    }
    if (a->inv > 0 && fmodf(a->inv, 0.1f) < 0.05f && a->st != ST_KO) return;
    if (a->st == ST_DASH)
    { /* rastro: copias apagadas para tras (sprites) e linhas de velocidade (todos) */
        Color c = FCol(a);
        for (int k = 3; k >= 1; k--)
        {
            float gx = a->x - a->face * k * 34, al = 0.32f / k;
            if (a->ch == CH_ELIRA) { float yo; DrawEF(EliraFrameIdx(a, &yo), gx, a->y, a->face, 1.0f, Fade(c, al), 0); }
            else if (a->ch == CH_CLAUDINHO && texClaudinho.id) DrawCF(ClaudinhoFrameIdx(a), gx, a->y, a->face, CL_SCALE, Fade(c, al), 0);
            else if (a->ch == CH_GRAV && texGrav.id) DrawAF(GravFrameIdx(a), gx, a->y - GravHover(a), a->face, AG_SCALE, Fade(c, al), 0);
            else if (a->ch == CH_CODINHO && texCodinho.id) DrawXF(CodinhoFrameIdx(a), gx, a->y, a->face, XC_SCALE, Fade(c, al), 0);
            else if (a->ch == CH_IARA && texIara.id) DrawIRF(IaraFrameIdx(a), gx, a->y, a->face, IR_DRAW, Fade(c, al), 0);
            else if (a->ch == CH_AURA && texAura.id) DrawUF(AuraFrameIdx(a), gx, a->y, a->face, 1.0f, Fade(c, al), 0);
            else if (a->ch == CH_LIA && texLia.id) DrawLF(LiaFrameIdx(a), gx, a->y, a->face, 1.0f, Fade(c, al), 0);
            else if (a->ch == CH_PROF && texProf.id) DrawDF(ProfFrameIdx(a), gx, a->y, a->face, 1.0f, Fade(c, al), 0);
        }
        for (int l = 0; l < 6; l++)
        {
            float ly = a->y - 30 - l * 30, len = 60 + 40 * ((l * 37) % 5) / 4.0f;
            float x0 = a->x - a->face * 40;
            DrawLineEx((Vector2){x0, ly}, (Vector2){x0 - a->face * len, ly}, 3, Fade(c, 0.45f));
        }
    }
    if (a->ch == CH_ELIRA)
    {
        float yoff;
        int f = EliraFrameIdx(a, &yoff);
        float x = a->x + jx, fl = flash;
        if ((a->shieldOn || a->st == ST_BLOCK) && a->shieldHit > 0)
        { /* bloqueio: tremor e flash branco por cima do 3o quadro */
            float k = Clamp(a->shieldHit / 0.15f, 0.0f, 1.0f);
            x += (Rand01() - 0.5f) * 8 * k;
            fl = fmaxf(fl, 0.3f * k);
        }
        Color tint = a->alt ? IAF_ELIRA_ALT_TINT : WHITE;
        if (a->st == ST_ATK && (a->atk == AT_LIGHT || a->atk == AT_HEAVY || a->atk == AT_FWDH || a->atk == AT_UPPER || a->atk == AT_LOW || a->atk == AT_AIR))
        { /* a arte mexe pouco o corpo: no impacto ela vai 6 px a frente e deixa 2 copias apagadas para tras */
            const Atk *d = &ATK[CH_ELIRA][a->atk];
            float t = a->atkT - d->st, act = fmaxf(d->ac, IAF_ELIRA_ACTIVE_VISUAL);
            if (t >= 0 && t < act + 0.06f)
            {
                float k = t < act ? 1.0f : 1 - (t - act) / 0.06f;
                for (int g = 2; g >= 1; g--) DrawEF(f, x - a->face * g * 14 * k, a->y + yoff, a->face, 1.0f, Fade(FCol(a), 0.34f * k / g), 0);
                x += a->face * 6 * k;
            }
        }
        DrawEF(f, x, a->y + yoff, a->face, 1.0f, tint, fl);
    }
    else if (a->ch == CH_CLAUDINHO && texClaudinho.id) DrawCF(ClaudinhoFrameIdx(a), a->x + jx, a->y, a->face, CL_SCALE, a->alt ? IAF_CLAUDINHO_ALT_TINT : WHITE, flash);
    else if (a->ch == CH_GRAV && texGrav.id) DrawAF(GravFrameIdx(a), a->x + jx, a->y - GravHover(a), a->face, AG_SCALE, a->alt ? IAF_GRAV_ALT_TINT : WHITE, flash);
    else if (a->ch == CH_CODINHO && texCodinho.id) DrawXF(CodinhoFrameIdx(a), a->x + jx, a->y, a->face, XC_SCALE, a->alt ? IAF_CODINHO_ALT_TINT : WHITE, flash);
    else if (a->ch == CH_IARA && texIara.id)
    {
        IaraDrawLowWhip(a, jx); /* o chicote sai de tras da cauda */
        DrawIRF(IaraFrameIdx(a), a->x + jx, a->y, a->face, IR_DRAW, a->alt ? IAF_IARA_ALT_TINT : WHITE, flash);
    }
    else if (a->ch == CH_AURA && texAura.id) DrawUF(AuraFrameIdx(a), a->x + jx, a->y, a->face, 1.0f, a->alt ? IAF_AURA_ALT_TINT : WHITE, flash);
    else if (a->ch == CH_LIA && texLia.id)
    {
        DrawLF(LiaFrameIdx(a), a->x + jx, a->y, a->face, 1.0f, a->alt ? IAF_LIA_ALT_TINT : WHITE, flash);
    }
    else if (a->ch == CH_PROF && texProf.id) DrawDF(ProfFrameIdx(a), a->x + jx, a->y, a->face, 1.0f, a->alt ? IAF_PROF_ALT_TINT : WHITE, flash);
    else
    {
        Pose p = PoseFor(a);
        g_altPal = a->alt;
        DrawPuppet(a->ch, a->x + jx, a->y, a->face, 1.0f, p, flash, a->vx);
        g_altPal = false;
    }
    if (!(a->ch == CH_CLAUDINHO && texClaudinho.id) && !(a->ch == CH_GRAV && texGrav.id) && !(a->ch == CH_IARA && texIara.id) && !(a->ch == CH_AURA && texAura.id) && !(a->ch == CH_LIA && texLia.id) && !(a->ch == CH_PROF && texProf.id)) DrawAttackTrail(a, jx); /* os golpes do Gravinho, da Iara, da AURA_67, da LIA e do PROFUNDINHO ja trazem o rastro no desenho */
    /* defesa das IAs: placa hexagonal na frente (a Elira e o Gravinho tem quadros proprios) */
    if (a->st == ST_BLOCK && a->ch != CH_ELIRA && !(a->ch == CH_CLAUDINHO && texClaudinho.id) && !(a->ch == CH_GRAV && texGrav.id) && !(a->ch == CH_IARA && texIara.id) && !(a->ch == CH_AURA && texAura.id) && !(a->ch == CH_LIA && texLia.id) && !(a->ch == CH_PROF && texProf.id)) /* a Iara ergue a parede de agua; a AURA_67 cruza os ossos; a LIA ergue o fichario; o PROFUNDINHO cruza as nadadeiras */
    {
        Color c = FCol(a);
        float cy = a->crouch ? a->y - 60 : a->y - 120, cx = a->x + a->face * 52;
        if (a->ch == CH_CLAUDINHO && texClaudinho.id) { cy = a->crouch ? a->y - 68 : a->y - 105; cx = a->x + a->face * 130; } /* na frente do braco erguido */
        if (a->ch == CH_CODINHO && texCodinho.id) { cy = a->crouch ? a->y - 80 : a->y - 112; cx = a->x + a->face * (XC_FRONT + 22); } /* na frente das luvas */
        DrawPoly((Vector2){cx, cy}, 6, 40, 0, Fade(c, 0.18f));
        DrawPolyLinesEx((Vector2){cx, cy}, 6, 40, 0, 3, Fade(c, 0.85f));
        DrawPolyLinesEx((Vector2){cx, cy}, 6, 28, 0, 1.5f, Fade(c, 0.5f));
    }
    /* Claudinho: o cristal e o feixe ja vem no desenho; so o leque de luz do impacto (6 quadros) e desenhado a parte */
    if (a->ch == CH_CLAUDINHO && texClaudinho.id && a->st == ST_ATK && a->atk == AT_SPECIAL)
    {
        float since = a->atkT - (SP_ST[CH_CLAUDINHO] + SP_AC[CH_CLAUDINHO]);
        if (since >= 0 && since < CL_IMPACT_TIME)
            DrawCF(CAFrame(CA_IMPACT, (int)(since / CL_IMPACT_TIME * CA_COUNT[CA_IMPACT])), a->x + jx, a->y, a->face, CL_SCALE, a->alt ? IAF_CLAUDINHO_ALT_TINT : WHITE, 0);
    }
    /* Claudinho (sem o atlas): prisma refletor desenhado no codigo */
    if (a->ch == CH_CLAUDINHO && !texClaudinho.id && a->st == ST_ATK && a->atk == AT_SPECIAL)
    {
        float t = a->atkT, st = SP_ST[CH_CLAUDINHO], ac = SP_AC[CH_CLAUDINHO];
        float vis = t < st ? t / st : (t < st + ac ? 1 : 1 - (t - st - ac) / SP_RC[CH_CLAUDINHO]);
        float cx = a->x + a->face * CL_FRONT, cy = a->y - 120;
        Color amb = C_AMBER;
        Vector2 pts[6];
        for (int i = 0; i < 6; i++)
        {
            float an = i * 1.0472f + 0.5236f;
            pts[i] = (Vector2){cx + cosf(an) * 34, cy + sinf(an) * 92};
        }
        for (int i = 0; i < 6; i++) Tri((Vector2){cx, cy}, pts[i], pts[(i + 1) % 6], Fade((Color){255, 220, 170, 255}, 0.18f * vis));
        for (int i = 0; i < 6; i++) DrawLineEx(pts[i], pts[(i + 1) % 6], 3, Fade(amb, vis));
        for (int i = 0; i < 6; i++) DrawLineEx((Vector2){cx, cy}, pts[i], 1, Fade(amb, 0.5f * vis));
        /* faixas refratadas */
        Color bands[4] = {{255, 120, 90, 255}, {255, 210, 110, 255}, {140, 230, 200, 255}, {150, 160, 255, 255}};
        for (int i = 0; i < 4; i++)
        {
            float yy = cy - 30 + i * 20 + sinf(gt * 5 + i) * 4;
            DrawLineEx((Vector2){cx + a->face * 10, yy}, (Vector2){cx + a->face * (60 + i * 10), yy - 18 + i * 12}, 2, Fade(bands[i], 0.6f * vis));
        }
    }
    if (a->beamT > 0)
    { /* feixe de resposta do prisma */
        Vector2 o = (Vector2){a->x + a->face * CL_FRONT, a->y - (texClaudinho.id ? CL_CRYSTAL_Y : 120.0f)};
        Color bands[3] = {{255, 140, 100, 255}, {255, 220, 130, 255}, {255, 255, 255, 255}};
        for (int i = 0; i < 3; i++)
            DrawLineEx(Vector2Add(o, (Vector2){0, (i - 1) * 6}), Vector2Add(a->beamTo, (Vector2){0, (i - 1) * 10}), (10 - i * 3) * (a->beamT / 0.35f) + 1, Fade(bands[i], a->beamT / 0.35f));
    }
}

/* ------------------------------------------------------------------ cenario: arena do nucleo
   (desenho da arena e do HUD em iafight_arena.h, incluido mais abaixo, depois do estado da luta) */

/* ------------------------------------------------------------------ jogo: estado */
typedef enum { SC_MODE, SC_SELECT, SC_ARENA, SC_VERSUS, SC_FIGHT, SC_RESULT, SC_FINAL, SC_CONTROLS } IafScreen;
typedef enum { RS_INTRO, RS_FIGHT, RS_KO, RS_TIMEUP } RState;
static IafScreen iafScreen = SC_SELECT;
static int sel = 0, playerCh = CH_ELIRA;
static int ladder[3], ladderPos = 0;
static int roundNo = 1, wins[2];
static float roundTimer = IAF_ROUND_TIME, rsT = 0;
static RState rstate = RS_INTRO;
static float scT = 0;
static bool lastWon = false, paused = false;
static int pauseSel = 0;
static void DrawIafCyberCard(Rectangle r, Color accent, bool on, float tickMax);

/* No navegador o menu de pausa nao tem "FECHAR O JOGO" (ultimo botao). */
#if defined(PLATFORM_WEB)
#define IAF_PAUSE_BTNS 4
#else
#define IAF_PAUSE_BTNS 5
#endif
#define IAF_PAUSE_PANEL_H (516.0f - (5 - IAF_PAUSE_BTNS) * 64.0f)
static Rectangle IafPauseBtn(int idx)
{
    return (Rectangle){430.0f, 228.0f + idx * 64.0f, 420.0f, 52.0f};
}
static int roundWinner = -1;

typedef struct { float t, hold; int mode; bool reacted, low; IafInput once; float skill; bool chainTried, techTried; } Ai;
enum { AI_IDLE, AI_FWD, AI_BACK, AI_BLOCK, AI_JUMPIN };
static Ai ai[2];
static bool cpu[2] = {false, true};
/* TREINO: o jogador escolhe o lutador e o boneco; vida infinita, carga cheia, cronometro parado */
static bool trainMode = false;
static int trainPick = 0;           /* selecao do treino: 0 = lutador, 1 = boneco */
static int trainDummy = CH_CLAUDINHO;  /* lutador do boneco */
static int soloPick = 0;            /* selecao 1 x CPU: 0 = 1P, 1 = CPU (oponente inicial) */
static int cpuCh = CH_CLAUDINHO;       /* lutador inicial da CPU no arcade */
static float soloReadyT = 0;        /* > 0: mostra o P2/CPU/BONECO sorteado antes de ir para a arena */
static int dummyMode = 0;           /* boneco: 0 parado, 1 defende sempre, 2 pula, 3 luta (a IA joga com ele) */
#define DUMMY_MODES 4
static const char *DUMMY_TXT[DUMMY_MODES] = {"PARADO", "DEFENDE SEMPRE", "PULA", "LUTA (IA)"};
static float trainLast = 0, trainComboDmg = 0; /* dano do ultimo golpe e do combo atual do jogador */
static int trainComboHits = 0;
static bool trainLastBlocked = false;
static bool showBoxes = false;      /* F1 / SELECT na luta (em qualquer modo): caixas de colisao */

static float AtkTotal(Fighter *a)
{
    if (a->atk == AT_SPECIAL && a->ch == CH_LIA && a->caught) return LI_FINAL_T; /* finalizacao do Papo Encantado */
    if (a->atk == AT_SPECIAL) return SP_ST[a->ch] + SP_AC[a->ch] + SP_RC[a->ch];
    if (a->atk == AT_GRAB) return IAF_GRAB_HOLD + IAF_GRAB_RECOVER;
    const Atk *d = &ATK[a->ch][a->atk];
    return d->st + d->ac + d->rc;
}
static Rectangle Hurt(Fighter *a)
{
    float w = a->ch == CH_CODINHO ? 84 : (a->ch == CH_ELIRA ? 90 : 70), h = a->crouch ? (a->ch == CH_ELIRA ? 128 : 128) : (a->ch == CH_ELIRA ? 205 : 200); /* Elira (guarda de 214): como a LIA, quase a altura toda */
    float lift = 0; /* a caixa sobe junto com o desenho que flutua */
    if (a->ch == CH_CLAUDINHO) { w = 186; h = a->crouch ? 108 : 150; } /* mascote 6x: tronco ~180 px de largura, ~145 de altura */
    if (a->ch == CH_GRAV) { w = 148; h = a->crouch ? 124 : 164; lift = GravHover(a); } /* "A" em escala 2x (~180x164 na tela), flutuando ~13 px */
    if (a->ch == CH_CODINHO) { w = 130; h = a->crouch ? 150 : 198; }  /* nuvem do sprite (~157 de largura; as bordas fofas nao contam) */
    if (a->ch == CH_IARA) { w = IRK(100); h = IRK(a->crouch ? 130 : 205); } /* tronco, cauda e poca (~210 x IAF_IARA_ESCALA com o cabelo) */
    if (a->ch == CH_LIA) { w = 90; h = a->crouch ? 168 : 215; }
    if (a->ch == CH_PROF) { w = 96; h = a->crouch ? 150 : 200; } /* corpo redondo, sem as pontas da faixa (guarda de 200) */ /* corpo sem o cabelo solto atras (guarda de 214) */
    if (a->ch == CH_AURA) { w = 96; h = a->crouch ? 146 : 214; } /* caveira (~110 de largura) e os bracos embaixo, do topo (228) ao chao */
    if (a->down || a->st == ST_KO) h = 40;
    return (Rectangle){a->x - w / 2, a->y - lift - h, w, h};
}
/* meia largura do corpo para nao se sobreporem: o tronco do sprite (colunas com pelo menos 35% da
   altura), sem canhao, bracos e cabelo, que podem passar na frente do oponente */
static float BodyHalf(Fighter *a) { return a->ch == CH_CLAUDINHO ? 90.0f : (a->ch == CH_GRAV ? 72.0f : (a->ch == CH_CODINHO ? 70.0f : (a->ch == CH_IARA ? IRK(50.0f) : (a->ch == CH_AURA ? 54.0f : (a->ch == CH_LIA ? 48.0f : (a->ch == CH_PROF ? 50.0f : 45.0f)))))); } /* Elira: 45 (guarda de 214) */
static bool Overlap(Rectangle a, Rectangle b) { return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height; }
static bool OnGround(Fighter *a) { return a->y >= IAF_GROUND_Y - 0.5f; }
static void SetState(Fighter *a, FState s) { a->st = s; a->stT = 0; }

static void ResetFighter(Fighter *a, CharId ch, float x, int face)
{
    memset(a, 0, sizeof(*a));
    a->ch = ch; a->x = x; a->y = IAF_GROUND_Y; a->face = face; a->hp = a->hpShown = IAF_HP_MAX;
    a->st = ST_IDLE;
}
static void ClearFx(void)
{
    memset(proj, 0, sizeof(proj));
    memset(parts, 0, sizeof(parts));
    memset(impacts, 0, sizeof(impacts));
    memset(&well, 0, sizeof(well));
    cxBoom.on = false;
    memset(bufT, 0, sizeof(bufT));
    for (int k = 0; k < 2; k++) pressAge[k][0] = pressAge[k][1] = 9;
    hitstop = 0; shake = 0;
}

/* ------------------------------------------------------------------ dano */
static int Idx(Fighter *a) { return a == &fz[0] ? 0 : 1; }
static void KO(Fighter *d, int dir)
{
    if (trainMode) { d->hp = IAF_HP_MAX; return; } /* treino: vida infinita */
    d->hp = 0;
    SetState(d, ST_KO);
    d->vx = dir * 380; d->vy = -520; d->crouch = false; d->guard = false;
    if (d->ch == CH_PROF) { d->vx = dir * 140; d->vy = fmaxf(d->vy, 0); d->down = false; } /* o PROFUNDINHO nao cai: cambaleia e desmaia em pe */
    hitstop = 0.18f; shake = 0.4f;
    PlaySfx(SFX_KO);
}
static bool PrismActive(Fighter *d)
{
    if (d->ch != CH_CLAUDINHO || d->st != ST_ATK || d->atk != AT_SPECIAL || d->countered) return false;
    return d->atkT >= SP_ST[CH_CLAUDINHO] * 0.5f && d->atkT < SP_ST[CH_CLAUDINHO] + SP_AC[CH_CLAUDINHO];
}
static bool ApplyHit(Fighter *att, Fighter *def, float dmg, float stun, float push, int type, Vector2 at, bool unblockable, bool launch);
static bool g_projHit = false; /* acerto do nucleo da rajada (durante ApplyHit) */
/* pausa de impacto (congela os dois lutadores) conforme o tipo de golpe */
static float HitstopFor(Fighter *att)
{
    if (g_projHit) return IAF_HITSTOP_SPECIAL;
    if (att->st != ST_ATK) return IAF_HITSTOP_LIGHT;
    if (att->atk == AT_HEAVY || att->atk == AT_FWDH || att->atk == AT_UPPER || att->atk == AT_GRAB) return IAF_HITSTOP_HEAVY;
    if (att->atk == AT_SPECIAL) return IAF_HITSTOP_SPECIAL;
    return IAF_HITSTOP_LIGHT;
}
static void PrismCounter(Fighter *cl, Fighter *att)
{
    cl->countered = true;
    cl->beamT = 0.35f;
    cl->beamTo = (Vector2){att->x, att->y - 110};
    cl->atkT = SP_ST[CH_CLAUDINHO] + SP_AC[CH_CLAUDINHO]; /* vai para a recuperacao */
    PlaySfx(SFX_SP_FIRE);
    AddText((Vector2){cl->x, cl->y - 250}, "REFLEXÃO!", C_AMBER, 26);
    ApplyHit(cl, att, CL_PRISM_COUNTER_DMG, 0.6f, 420, 0, (Vector2){att->x, att->y - 110}, true, true);
}
static bool ApplyHit(Fighter *att, Fighter *def, float dmg, float stun, float push, int type, Vector2 at, bool unblockable, bool launch)
{
    if (def->st == ST_KO || def->down || def->inv > 0 || AuraGhost(def)) return false;
    bool held = well.on && well.caught && def == &fz[1 - well.owner];
    if (!OnGround(def) && !held && def->juggle >= 3) return false; /* no maximo 3 golpes por queda */
    if (PrismActive(def) && (att->x - def->x) * def->face > 0) { PrismCounter(def, att); return false; }
    bool blocked = !unblockable && def->guard && (type == 0 || (type == 1 && def->crouch) || (type == 2 && !def->crouch));
    int dir = att->x < def->x ? 1 : -1;
    if (blocked)
    {
        PlaySfx(SFX_BLOCK);
        def->hp -= dmg * 0.12f;
        SetState(def, ST_BLOCK);
        def->stun = stun * 0.65f;
        def->vx = dir * push * 0.8f;
        def->meter = fminf(IAF_METER_MAX, def->meter + 4);
        def->shieldHit = 0.15f;
        if (trainMode && att == &fz[0]) { trainLast = dmg * 0.12f; trainLastBlocked = true; }
        if (def->ch != CH_ELIRA) BlockSpark(at, FCol(def), dir); /* a faisca do escudo da Elira ja vem no quadro */
        hitstop = fmaxf(hitstop, HitstopFor(att) * 0.7f);
        def->hitShake = hitstop;
        if (def->hp <= 0) KO(def, dir);
        return false;
    }
    att->combo = (att->comboT > 0) ? att->combo + 1 : 1;
    att->comboT = 0.9f;
    if (att->combo >= IAF_COMBO_SCALE_FROM)
    { /* combo longo: do 4o acerto em diante cada golpe tira menos (acumula), com piso */
        float f = powf(1.0f - IAF_COMBO_SCALE_STEP, (float)(att->combo - IAF_COMBO_SCALE_FROM + 1));
        dmg *= fmaxf(f, IAF_COMBO_SCALE_MIN);
    }
    def->hp -= dmg;
    def->flash = def->ch == CH_ELIRA ? 0 : 0.12f; /* quadros de dano da Elira ja trazem o efeito */
    def->hitCrouch = def->crouch;
    def->crouch = false;
    def->guard = false;
    SetState(def, ST_HIT);
    def->stun = stun;
    def->vx = dir * push;
    def->perfect = 0;
    if (launch || !OnGround(def)) { def->vy = -560; def->down = false; def->stun = stun + 0.3f; def->juggle++; }
    def->meter = fminf(IAF_METER_MAX, def->meter + 6);
    att->meter = fminf(IAF_METER_MAX, att->meter + dmg * 0.09f);
    if (trainMode && att == &fz[0])
    { /* treino: dano do golpe e do combo */
        trainLast = dmg; trainLastBlocked = false;
        trainComboDmg = att->combo > 1 ? trainComboDmg + dmg : dmg;
        trainComboHits = att->combo;
    }
    /* o contador de acertos aparece no HUD, ao lado da barra de quem ataca (DrawComboTag) */
    if (def->ch != CH_ELIRA)
    { /* sem efeito por cima dos quadros de reacao da Elira */
        if (att->ch == CH_ELIRA) AddImpact(at, 1.6f + dmg / 120.0f, dir);
        HitSparks(at, att->ch == CH_ELIRA ? C_CYAN : FCol(att), 10 + (int)(dmg / 10), 420);
    }
    /* estrela de impacto no ponto do acerto (menor sobre a Elira, cujos quadros de dano ja tem efeito) */
    ImpactSpark(at, att->ch == CH_ELIRA ? C_CYAN : FCol(att), (28 + dmg * 0.22f) * (def->ch == CH_ELIRA ? 0.6f : 1.0f) * (att->ch == CH_ELIRA ? 1.3f : 1.0f));
    hitstop = fmaxf(hitstop, HitstopFor(att));
    PlaySfx(HitstopFor(att) >= IAF_HITSTOP_HEAVY ? SFX_HEAVY : SFX_LIGHT);
    def->hitShake = hitstop;
    shake = fmaxf(shake, dmg / 600.0f);
    def->charmT = 0;        /* golpe que entra desfaz o encanto */
    def->charmPend = false; /* a LIA apanhando perde a finalizacao do Papo Encantado */
    if (def->hp <= 0) KO(def, dir);
    return true;
}

/* ------------------------------------------------------------------ especiais */
/* RAJADA TEMPORAL (raio): na janela ativa sai da boca do canhao um raio grosso e reto ate a borda da arena, no lado
   para onde a Elira olha. Acerta quem estiver na linha a cada EL_BEAM_TICK (EL_BEAM_HITS acertos de EL_BEAM_DMG;
   com o desconto de combo, o total fica abaixo dos 3 x 55 da rajada antiga); defendido, cada acerto tira 12%.
   O prisma do Claudinho ANULA o raio: o feixe para no prisma e nao acerta. Projeteis inimigos na linha se desfazem. */
#define EL_BEAM_TICK 0.10f
#define EL_BEAM_HITS 5
#define EL_BEAM_DMG 27.0f
#define EL_BEAM_MX 124.0f   /* boca do raio: px a frente dos pes (quadros 6-8 do especial) */
#define EL_BEAM_MY 122.0f   /* boca do raio: px acima dos pes */
#define EL_BEAM_H 102.0f    /* grossura do raio (da cabeca a cintura) */
typedef struct { bool on; float x0, x1, y, t; int face, hits; bool blocked, endHidden; } Beam; /* endHidden: o impacto esta perto da ponta */
static Beam beam[2];
static void UpdateBeam(Fighter *a, Fighter *o, float dt)
{
    Beam *b = &beam[Idx(a)];
    float st = SP_ST[CH_ELIRA], t = a->atkT - st;
    b->on = true; b->face = a->face; b->t = t;
    b->x0 = a->x + a->face * EL_BEAM_MX;
    b->y = a->y - EL_BEAM_MY;
    b->x1 = a->face > 0 ? IAF_WALL_R + 60 : IAF_WALL_L - 60;
    b->blocked = false;
    Rectangle ho = Hurt(o);
    bool inLine = (o->x - a->x) * a->face > 0 && ho.y < b->y + EL_BEAM_H / 2 && ho.y + ho.height > b->y - EL_BEAM_H / 2;
    b->endHidden = inLine && fabsf(o->x - b->x1) < 260; /* um so efeito na ponta: o impacto, sem a estrela */
    if (inLine && PrismActive(o) && (a->x - o->x) * o->face > 0)
    { /* prisma: o raio para nele, sem acertar */
        b->x1 = o->x - a->face * (BodyHalf(o) + 10);
        b->blocked = true;
        if ((int)(t * 60) % 3 == 0) HitSparks((Vector2){b->x1, b->y}, C_AMBER, 4, 260);
    }
    /* projeteis inimigos na linha se desfazem */
    for (int i = 0; i < IAF_MAX_PROJ; i++)
    {
        Proj *p = &proj[i];
        if (!p->on || p->owner == Idx(a)) continue;
        if ((p->x - b->x0) * a->face > 0 && (b->x1 - p->x) * a->face > 0 && fabsf(p->y - b->y) < EL_BEAM_H / 2 + 30)
        { p->on = false; AddImpact((Vector2){p->x, p->y}, 2.2f, a->face); }
    }
    if (b->blocked || b->hits >= EL_BEAM_HITS || t < b->hits * EL_BEAM_TICK) return;
    b->hits++;
    if (!inLine || o->st == ST_KO || o->down) return;
    bool last = b->hits == EL_BEAM_HITS;
    Vector2 at = {o->x - a->face * (ho.width * 0.5f - 10), b->y};
    float hs = hitstop;
    ApplyHit(a, o, EL_BEAM_DMG, last ? 0.45f : 0.24f, last ? 320 : 30, 0, at, false, false);
    hitstop = fmaxf(hs, fminf(hitstop, 0.05f)); /* pausa curta por acerto: o raio nao trava a luta */
    AddImpactBeam(at, a->face);
    (void)dt;
}
/* desenho do raio, continuo e sem emendas: a fatia vertical do raio_meio (sem o clarao) esticada da boca do canhao
   ate a ponta, na altura e no centro do comeco do raio do quadro; o comeco entra em degrade por cima do quadro e um
   clarao cobre a boca do canhao; faiscas e faixas de brilho correm por cima; espessura e brilho pulsam de leve */
static const float EL_BEAM_TH[3] = {101, 109, 106}; /* grossura do comeco do raio nos quadros de disparo 6-8 */
static float Hash01(int i) { unsigned h = (unsigned)i * 2654435761u; h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15; return (h & 0xffff) / 65535.0f; }
static void DrawBeamBody(float x0, float x1, float y, float th, int face, float t, float alpha)
{
    const EFrame *e = &EF2[E2_FIRST[E2_BEAM_MID]];
    Rectangle src = {e->x + 2, e->y, e->w - 4, e->h}; /* colunas do meio da fatia */
    float len = fabsf(x1 - x0), lft = fminf(x0, x1);
    const float FADE = 70; /* comeco em degrade suave (coluna a coluna) por cima do raio do quadro */
    for (int d = 0; d < (int)FADE; d++)
    {
        float u = (d + 0.5f) / FADE, k = u * u * (3 - 2 * u); /* smoothstep */
        float sx = face > 0 ? x0 + d : x0 - d - 1;
        DrawTexturePro(texElira2, src, (Rectangle){sx, y - th / 2, 1, th}, (Vector2){0, 0}, 0, Fade(WHITE, alpha * k));
    }
    float bx = face > 0 ? x0 + FADE : lft;
    DrawTexturePro(texElira2, src, (Rectangle){bx, y - th / 2, fmaxf(len - FADE, 0), th}, (Vector2){0, 0}, 0, Fade(WHITE, alpha));
    BeginBlendMode(BLEND_ADDITIVE);
    /* faixas de brilho correndo para a frente */
    for (int k = 0; k < 3; k++)
    {
        float c = fmodf(t * 1500 + k * 420, len + 300) - 150, w = 120;
        float cx = face > 0 ? x0 + c : x0 - c;
        Color cw = Fade(WHITE, 0.28f * alpha), c0 = Fade(WHITE, 0);
        DrawRectangleGradientH((int)(cx - w), (int)(y - th * 0.30f), (int)w, (int)(th * 0.60f), face > 0 ? c0 : cw, face > 0 ? cw : c0);
        DrawRectangleGradientH((int)cx, (int)(y - th * 0.30f), (int)w, (int)(th * 0.60f), face > 0 ? cw : c0, face > 0 ? c0 : cw);
    }
    /* faiscas: pontos brancos e ciano que correm dentro do raio */
    for (int i = 0; i < 46; i++)
    {
        float sp = 700 + Hash01(i * 3) * 900, d = fmodf(Hash01(i) * len + t * sp, len);
        float sy = y + (Hash01(i * 7 + 1) - 0.5f) * th * 0.86f, sz = 1.5f + Hash01(i * 5) * 2.5f;
        float sx = face > 0 ? x0 + d : x0 - d;
        Color c = Hash01(i * 11) < 0.5f ? Fade(WHITE, 0.85f * alpha) : Fade(C_CYAN, 0.9f * alpha);
        DrawRectangleRec((Rectangle){sx - sz, sy - 0.5f, sz * 2, 1.5f}, c);
        DrawRectangleRec((Rectangle){sx - 0.5f, sy - sz, 1.5f, sz * 2}, c);
    }
    EndBlendMode();
}
static void DrawBeams(void)
{
    for (int k = 0; k < 2; k++)
    {
        Beam *b = &beam[k];
        Fighter *f = &fz[k]; /* interrompida (apanhou, fim do round): o raio some */
        if (b->on && !(f->ch == CH_ELIRA && f->st == ST_ATK && f->atk == AT_SPECIAL && f->atkT >= SP_ST[CH_ELIRA] && f->atkT < SP_ST[CH_ELIRA] + SP_AC[CH_ELIRA])) b->on = false;
        if (!b->on) continue;
        if (!texElira2.id)
        { /* sem o atlas novo: um feixe desenhado */
            DrawRectangleRec((Rectangle){fminf(b->x0, b->x1), b->y - EL_BEAM_H / 2, fabsf(b->x1 - b->x0), EL_BEAM_H}, Fade(C_CYAN, 0.7f));
            continue;
        }
        float alpha = /* entra cheio (o comeco do quadro ja aparece cheio) e some no fim */ Clamp((SP_AC[CH_ELIRA] - b->t) / 0.08f, 0.0f, 1.0f);
        /* boca e grossura do comeco do raio no quadro de disparo que esta na tela (5-7) */
        float yo, mx = b->x0, my = b->y, th = EL_BEAM_H;
        int fi = EliraFrameIdx(f, &yo), q = fi - EF2_BASE - E2_FIRST[E2_SPECIAL];
        if (fi >= EF2_BASE && q >= 5 && q <= 7)
        {
            const EFrame *e = &EF2[fi - EF2_BASE];
            mx = f->x + f->face * (e->mx - e->ax); my = f->y + yo - (e->ay - e->my); th = EL_BEAM_TH[q - 5];
        }
        th *= 1.0f + 0.05f * sinf(b->t * 40); /* pulso de espessura */
        float x0 = mx - f->face * 70; /* o comeco entra 70 px por cima do raio do quadro, em degrade */
        DrawBeamBody(x0, b->x1, my, th, f->face, b->t, alpha);
        if (!b->blocked && !b->endHidden)
        { /* estrela da ponta, centrada na borda */
            const EFrame *ef = &EF2[E2_FIRST[E2_BEAM_END] + ((int)(b->t * 14) % E2_COUNT[E2_BEAM_END])];
            Rectangle src = {ef->x, ef->y, ef->w, ef->h};
            float ax = f->face > 0 ? ef->ax : ef->w - ef->ax;
            if (f->face < 0) src.width = -src.width;
            DrawTexturePro(texElira2, src, (Rectangle){roundf(b->x1 - ax), roundf(my - ef->ay), ef->w, ef->h}, (Vector2){0, 0}, 0, Fade(WHITE, alpha));
        }
        /* clarao na boca do canhao: esconde a emenda, pulsando */
        BeginBlendMode(BLEND_ADDITIVE);
        float r = th * (0.55f + 0.08f * sinf(b->t * 55));
        DrawCircleGradient((Vector2){mx, my}, r, Fade(WHITE, 0.75f * alpha), Fade(C_CYAN, 0));
        DrawCircleGradient((Vector2){mx, my}, r * 0.45f, Fade(WHITE, 0.9f * alpha), Fade(WHITE, 0));
        EndBlendMode();
        if (showBoxes) DrawRectangleLinesEx((Rectangle){fminf(b->x0, b->x1), b->y - EL_BEAM_H / 2, fabsf(b->x1 - b->x0), EL_BEAM_H}, 2, RED);
    }
}
/* Canto do Rio: onda que rola rente ao chao, mais lenta que o nucleo da Elira; atravessa e acerta 3 vezes */
static void SpawnWave(Fighter *a)
{
    for (int i = 0; i < IAF_MAX_PROJ; i++)
        if (!proj[i].on)
        {
            proj[i] = (Proj){true, a->x + a->face * IR_FRONT, a->y - IRK(62), a->face * 520.0f, Idx(a), false, 50.0f, 0, 0, 3, true, false, false};
            return;
        }
}
#define AU_SP_REACH 620.0f /* distancia maxima do salto da Falha Critica (px) */
/* Papo Encantado: balao de fala que voa reto na altura do peito; 1 acerto que encanta (ver UpdateProjectiles) */
/* Dragao das Profundezas: o dragao de agua (grande) avanca reto na frente da voadora; 2 mordidas, a 2a derruba */
#define DS_WATER ((Color){143, 216, 255, 255})
static void SpawnDragon(Fighter *a)
{
    for (int i = 0; i < IAF_MAX_PROJ; i++)
        if (!proj[i].on)
        {
            proj[i] = (Proj){true, a->x + a->face * 255, a->y - 118, a->face * DS_DRAGON_VX, Idx(a), false, 72.0f, 0, 0, 2, false, false, true};
            return;
        }
}
static void SpawnBalloon(Fighter *a)
{
    for (int i = 0; i < IAF_MAX_PROJ; i++)
        if (!proj[i].on)
        {
            proj[i] = (Proj){true, a->x + a->face * 70, a->y - 150, a->face * 430.0f, Idx(a), false, 20.0f, 0, 0, 1, false, true, false};
            return;
        }
}
static void UpdateSpecial(Fighter *a, Fighter *o, float dt)
{
    float t = a->atkT, st = SP_ST[a->ch], ac = SP_AC[a->ch];
    switch (a->ch)
    {
    case CH_ELIRA:
        if (t < st && t > st * 0.4f && (int)(t * 60) % 3 == 0) /* carga: particulas sugadas para a ponta do canhao (vida curta: somem no disparo) */
        {
            Vector2 m = {a->x + a->face * EL_BEAM_MX, a->y - EL_BEAM_MY};
            float an = Rand01() * 6.283f, r = 50 + Rand01() * 40;
            AddPart((Vector2){m.x + cosf(an) * r, m.y + sinf(an) * r}, (Vector2){-cosf(an) * r * 6, -sinf(an) * r * 6}, 0.15f, 2 + Rand01() * 2, Rand01() < 0.7f ? C_CYAN : C_WHITE, 1);
        }
        if (t >= st && !a->spawned) { a->spawned = true; beam[Idx(a)].hits = 0; PlaySfx(SFX_SP_FIRE); a->vx = -a->face * 60; AddText((Vector2){a->x, a->y - 260}, "RAJADA TEMPORAL!", C_CYAN, 22); }
        if (t >= st && t < st + ac) UpdateBeam(a, o, dt);
        else beam[Idx(a)].on = false;
        break;
    case CH_CLAUDINHO:
        if (t >= st + ac && !a->spawned && !a->countered)
        { /* sem ataque para refletir: pulso curto de luz */
            a->spawned = true;
            HitSparks((Vector2){a->x + a->face * CL_FRONT, a->y - (texClaudinho.id ? CL_CRYSTAL_Y : 120.0f)}, C_AMBER, 14, 300);
            PlaySfx(SFX_SP_FIRE);
            if ((texClaudinho.id ? ((o->x - a->x) * a->face > -40 && fabsf(o->x - a->x) < CL_BEAM_REACH) : fabsf(o->x - a->x) < CL_FRONT + 96) && fabsf(o->y - a->y) < 140) ApplyHit(a, o, 60, 0.35f, 260, 0, (Vector2){o->x, o->y - 120}, false, false);
        }
        break;
    case CH_CODINHO:
        if (t >= st && t < st + ac && !a->caught)
        {
            a->vx = a->face * 1150;
            if ((int)(t * 60) % 2 == 0)
            {
                static const char *G[] = {"{}", "=>", "0x", ";;", "//", "&&", "[]", "!="};
                for (int i = 0; i < IAF_MAX_PARTS; i++)
                    if (parts[i].life <= 0)
                    {
                        parts[i] = (Part){(Vector2){a->x - a->face * 40, a->y - 60 - Rand01() * 120}, (Vector2){-a->face * 80, -20}, 0.45f, 0.45f, 16 + Rand01() * 8, C_GREEN, 2, ""};
                        strncpy(parts[i].txt, G[GetRandomValue(0, 7)], 11);
                        break;
                    }
            }
            Rectangle hb = {a->x + (a->face > 0 ? 0 : -90), a->y - 190, 90, 170};
            if (Overlap(hb, Hurt(o)) && !o->down && o->st != ST_KO && o->inv <= 0)
            {
                a->vx = 0;
                if (PrismActive(o)) { PrismCounter(o, a); break; }
                if (o->guard)
                {
                    ApplyHit(a, o, 30, 0.3f, 300, 0, (Vector2){o->x - a->face * 20, o->y - 120}, false, false);
                    a->atkT = st + ac; /* parou no bloqueio */
                }
                else { a->caught = true; a->spHits = 0; a->spT = 0; PlaySfx(SFX_SP_FIRE); }
            }
        }
        if (a->caught)
        {
            a->vx = 0;
            a->atkT = fminf(a->atkT, st + ac - 0.01f); /* segura a janela enquanto a sequencia roda */
            a->spT += dt;
            o->x = a->x + a->face * fmaxf(104, BodyHalf(a) + BodyHalf(o) + 4); /* preso na frente da nuvem, sem atravessar */
            if (o->x > IAF_WALL_R) { a->x -= o->x - IAF_WALL_R; o->x = IAF_WALL_R; } /* na parede, quem recua e o Codinho */
            if (o->x < IAF_WALL_L) { a->x += IAF_WALL_L - o->x; o->x = IAF_WALL_L; }
            if (o->st == ST_HIT) o->stun = fmaxf(o->stun, 0.2f);
            static const char *W[] = {"COMPILA", "LINKA", "TESTA", "EMPACOTA"};
            if (a->spT > 0.09f * (a->spHits + 1) && a->spHits < 4)
            {
                AddText((Vector2){o->x, o->y - 220 - a->spHits * 8}, W[a->spHits], C_GREEN, 18);
                ApplyHit(a, o, 32, 0.4f, 0, 0, (Vector2){o->x - a->face * 20, o->y - 100 - a->spHits * 18}, true, false);
                a->spHits++;
            }
            else if (a->spHits >= 4 && a->spT > 0.5f)
            {
                AddText((Vector2){o->x, o->y - 260}, "DEPLOY!", C_GREEN, 30);
                cxBoom.on = true; cxBoom.x = o->x - a->face * 20; cxBoom.y = o->y - 115; cxBoom.t0 = gt; cxBoom.face = a->face;
                ApplyHit(a, o, 70, 0.6f, 460, 0, (Vector2){o->x - a->face * 20, o->y - 120}, true, true);
                a->caught = false;
                a->atkT = st + ac;
            }
            if (o->st == ST_KO) { a->caught = false; a->atkT = st + ac; }
        }
        break;
    case CH_IARA:
        if (t < st && (int)(t * 60) % 3 == 0) /* canto: bolhas sobem da poca */
            AddPart((Vector2){a->x + (Rand01() - 0.5f) * 90, a->y - 10}, (Vector2){(Rand01() - 0.5f) * 40, -160 - Rand01() * 120}, 0.5f, 2 + Rand01() * 3, Rand01() < 0.5f ? CHCOL[CH_IARA] : C_WHITE, 1);
        if (t >= st && !a->spawned)
        {
            a->spawned = true;
            SpawnWave(a);
            PlaySfx(SFX_SP_FIRE);
            a->vx = -a->face * 90; /* recuo do grito */
            AddText((Vector2){a->x, a->y - 240}, "CANTO DO RIO!", CHCOL[CH_IARA], 22);
        }
        break;
    case CH_AURA:
        if (t < st && t > st * 0.3f && (int)(t * 60) % 2 == 0) /* desfazendo: pixels vermelhos soltos */
            AddPart((Vector2){a->x + (Rand01() - 0.5f) * 110, a->y - 40 - Rand01() * 170}, (Vector2){(Rand01() - 0.5f) * 160, -40 - Rand01() * 60}, 0.35f, 2 + Rand01() * 3, Rand01() < 0.7f ? CHCOL[CH_AURA] : C_WHITE, 1);
        if (t >= st && !a->spawned)
        { /* reaparece colada no oponente, do mesmo lado (sem atravessar), ate AU_SP_REACH de distancia */
            a->spawned = true; a->spHits = 0;
            int dir = o->x >= a->x ? 1 : -1;
            float gap = BodyHalf(a) + BodyHalf(o) + 18, want = o->x - dir * gap;
            if (fabsf(want - a->x) > AU_SP_REACH) want = a->x + dir * AU_SP_REACH;
            for (int k = 0; k < 8; k++) /* rastro de glitch onde ela estava */
                AddPart((Vector2){a->x + (Rand01() - 0.5f) * 90, a->y - 30 - Rand01() * 180}, (Vector2){dir * (200 + Rand01() * 300), 0}, 0.25f, 3 + Rand01() * 3, CHCOL[CH_AURA], 1);
            a->x = Clamp(want, IAF_WALL_L, IAF_WALL_R);
            a->face = dir; a->vx = 0;
            PlaySfx(SFX_SP_FIRE);
            AddText((Vector2){a->x, a->y - 250}, "FALHA CRÍTICA!", CHCOL[CH_AURA], 22);
        }
        if (a->spawned && t < st + ac && a->spHits < 4 && t >= st + (AU_SP_HIT[a->spHits] + 0.5f) / AU_SP_SEQ * ac)
        {
            int h = a->spHits++;
            float dx = (o->x - a->x) * a->face;
            bool near = dx > -20 && dx < BodyHalf(a) + BodyHalf(o) + 130 && fabsf(o->y - a->y) < 220;
            if (!near || o->down || o->st == ST_KO) { if (h == 0) a->atkT = st + ac; break; } /* errou: volta */
            static const float D[4] = {30, 30, 36, 74};
            Vector2 at = {o->x - a->face * 24, o->y - (h == 3 ? 150 : 110 - h * 10)};
            bool wasGuard = o->guard;
            ApplyHit(a, o, D[h], h == 3 ? 0.6f : 0.4f, h == 3 ? 440 : 40, 0, at, h > 0, h == 3);
            if (h == 0 && wasGuard) { a->atkT = st + ac; break; } /* defendeu a 1a garra: a sequencia para */
            if (o->st == ST_HIT && h < 3) o->stun = fmaxf(o->stun, 0.25f);
            AddImpactClaw(at, a->face);
        }
        break;
    case CH_LIA:
        if (!a->caught)
        { /* discurso: abre o celular (carga) e o balao sai no inicio da fala */
            if (t < st && t > st * 0.5f && (int)(t * 60) % 4 == 0)
                AddPart((Vector2){a->x + (Rand01() - 0.5f) * 80, a->y - 20 - Rand01() * 150}, (Vector2){(Rand01() - 0.5f) * 40, -90}, 0.45f, 3, Rand01() < 0.6f ? CHCOL[CH_LIA] : C_WHITE, 1);
            if (t >= st && !a->spawned)
            {
                a->spawned = true;
                SpawnBalloon(a);
                PlaySfx(SFX_SP_FIRE);
                AddText((Vector2){a->x, a->y - 270}, "PAPO ENCANTADO!", CHCOL[CH_LIA], 22);
            }
        }
        else
        { /* finalizacao: fecha o celular, avanca girando o fichario ate o oponente e acerta a fichariada giratoria */
            float gap = BodyHalf(a) + BodyHalf(o) + 26, d = (o->x - a->x) * a->face - gap;
            if (t > 0.15f && t < LI_FINAL_HIT) a->vx = d > 0 ? a->face * fminf(1700.0f, d / fmaxf(LI_FINAL_HIT - t, 0.05f)) : 0;
            else a->vx = 0;
            if (t >= LI_FINAL_HIT && !a->spawned)
            {
                a->spawned = true;
                if (d < 90 && fabsf(o->y - a->y) < 160 && !o->down && o->st != ST_KO)
                {
                    bool charmed = o->charmT > 0;
                    AddText((Vector2){o->x, o->y - 270}, "FICHARIADA!", CHCOL[CH_LIA], 26);
                    ApplyHit(a, o, 92, 0.6f, 460, 0, (Vector2){o->x - a->face * 20, o->y - 150}, charmed, true);
                    HitSparks((Vector2){o->x - a->face * 20, o->y - 150}, CHCOL[CH_LIA], 24, 520);
                }
            }
        }
        break;
    case CH_PROF:
        if (t < st && t > st * 0.35f && (int)(t * 60) % 3 == 0) /* meditando: a agua sobe em espiral e bolhas */
            AddPart((Vector2){a->x + (Rand01() - 0.5f) * 110, a->y - 8}, (Vector2){(Rand01() - 0.5f) * 50, -150 - Rand01() * 120}, 0.5f, 2 + Rand01() * 3, Rand01() < 0.6f ? DS_WATER : C_WHITE, 1);
        if (t >= st && !a->spawned)
        { /* parte na voadora e o dragao de agua sai a frente dele */
            a->spawned = true;
            SpawnDragon(a);
            PlaySfx(SFX_SP_FIRE);
            AddText((Vector2){a->x, a->y - 250}, "DRAGÃO DAS PROFUNDEZAS!", CHCOL[CH_PROF], 22);
        }
        if (t >= st && t < st + ac)
        { /* voadora: avanca atras do dragao ate encostar no oponente */
            float gap = BodyHalf(a) + BodyHalf(o) + 20, d = (o->x - a->x) * a->face - gap;
            a->vx = d > 0 ? a->face * fminf(DS_FLY_VX, d / dt) : 0;
            if ((int)(t * 60) % 2 == 0) AddPart((Vector2){a->x - a->face * 60, a->y - 30 - Rand01() * 60}, (Vector2){-a->face * 160, -40}, 0.35f, 2 + Rand01() * 3, DS_WATER, 1);
        }
        else if (t >= st + ac) a->vx *= 0.85f; /* aterrissa derrapando */
        break;
    case CH_GRAV:
        if (t >= st && !a->spawned)
        {
            a->spawned = true;
            float dx = o->x - a->x;
            float wx = (fabsf(dx) < 520 && dx * a->face > 0) ? o->x : a->x + a->face * 330;
            if (wx < IAF_WALL_L + 40) wx = IAF_WALL_L + 40;
            if (wx > IAF_WALL_R - 40) wx = IAF_WALL_R - 40;
            well = (Well){true, wx, IAF_GROUND_Y - 170, 0, 1.25f, Idx(a), false, false};
            PlaySfx(SFX_SP_FIRE);
            /* aberto com o oponente caido/atordoado: o poco nao prende (evita emendar queda -> poco -> queda) */
            if (o->down || o->st == ST_HIT || o->st == ST_KO) well.resisted = true;
            AddText((Vector2){a->x, a->y - 250}, "POÇO GRAVITACIONAL!", C_VIOLET, 22);
        }
        break;
    default: break;
    }
}
static void UpdateWell(float dt)
{
    if (!well.on) return;
    Fighter *a = &fz[well.owner], *o = &fz[1 - well.owner];
    well.t += dt;
    for (int i = 0; i < 3; i++)
    {
        float an = Rand01() * 6.283f, r = 90 + Rand01() * 60;
        Vector2 p = (Vector2){well.x + cosf(an) * r, well.y + sinf(an) * r};
        AddPart(p, Vector2Scale(Vector2Subtract((Vector2){well.x, well.y}, p), 2.2f), 0.4f, 2.5f, Rand01() < 0.5f ? C_VIOLET : C_TEAL, 1);
    }
    /* nao captura quem ja esta atordoado (evita emendar pocos sem fim) */
    if (!well.caught && !well.resisted && well.t < well.life - 0.3f && o->st != ST_KO && !o->down && o->st != ST_HIT && o->inv <= 0)
    {
        float dx = well.x - o->x;
        if (fabsf(dx) < 240)
        {
            if (PrismActive(o)) { well.resisted = true; well.life = well.t + 0.25f; AddText((Vector2){o->x, o->y - 240}, "ANULADO", C_AMBER, 20); }
            else if (o->guard && OnGround(o)) { well.resisted = true; ApplyHit(a, o, 25, 0.3f, 0, 0, (Vector2){o->x, o->y - 100}, false, false); }
            else { well.caught = true; ApplyHit(a, o, 20, 0.5f, 0, 0, (Vector2){o->x, o->y - 100}, true, false); }
        }
        else o->x += (dx > 0 ? 1 : -1) * 140 * dt; /* puxa de longe */
    }
    if (well.caught && o->st != ST_KO)
    {
        o->x = Lerp(o->x, well.x, Clamp(dt * 6, 0.0f, 1.0f));
        o->y = Lerp(o->y, well.y + 90, Clamp(dt * 5, 0.0f, 1.0f));
        o->vx = 0; o->vy = 0;
        SetState(o, ST_HIT);
        o->stun = 0.3f;
    }
    if (well.t >= well.life)
    {
        if (well.caught && o->st != ST_KO)
        {
            HitSparks((Vector2){well.x, well.y}, C_VIOLET, 30, 500);
            AddText((Vector2){well.x, well.y - 120}, "QUEDA LIVRE!", C_VIOLET, 24);
            ApplyHit(a, o, AG_WELL_SLAM_DMG, 0.7f, 120, 0, (Vector2){o->x, o->y - 100}, true, true);
            o->vy = 900; /* derrubada para baixo */
        }
        well.on = false;
    }
}

/* ------------------------------------------------------------------ atualizacao de um lutador */
/* combo pela janela de cancelamento: o oponente segue atordoado ate o golpe seguinte sair (o fraco atordoa
   pouco, entao sem isso o 2o fraco apertado no fim da janela e o forte final nao pegariam) */
static void ChainStun(Fighter *a, Fighter *o)
{
    if (o->st == ST_HIT) o->stun = fmaxf(o->stun, ATK[a->ch][a->atk].st + IAF_CHAIN_STUN_PAD);
}
static void StartAtk(Fighter *a, AtkKind k)
{
    a->atk = k; a->atkT = 0; a->hitDone = false; a->spawned = false; a->caught = false; a->countered = false;
    a->spHits = 0; /* so o desenho do especial do Codinho le depois da sequencia */
    a->chain = k == AT_LIGHT ? 1 : 0; a->cancelT = 0;
    if (a->st != ST_JUMP) a->vx = 0;
    SetState(a, ST_ATK);
}
/* ------------------------------------------------------------------ agarrao
   Fraco + forte juntos (ou LT / L2) colado: nao pode ser defendido. Segura por IAF_GRAB_HOLD s (quem foi
   agarrado escapa apertando fraco + forte juntos nesse tempo) e arremessa o oponente para tras, derrubado.
   Poses: quem agarra usa o quadro esticado do fraco e depois o soco longo; quem e agarrado, o de dano. */
static bool CanGrab(Fighter *a, Fighter *o)
{
    if (!OnGround(a) || !OnGround(o) || o->st == ST_KO || o->st == ST_HIT || o->st == ST_WIN || o->st == ST_LOSE) return false;
    if (o->down || o->inv > 0 || o->grabbed || (well.on && well.caught)) return false;
    return fabsf(o->x - a->x) <= BodyHalf(a) + BodyHalf(o) + IAF_GRAB_RANGE;
}
static void StartGrab(Fighter *a, Fighter *o)
{
    StartAtk(a, AT_GRAB);
    a->vx = 0; a->crouch = false;
    a->face = o->x > a->x ? 1 : -1;
    o->grabbed = true;
    o->atk = AT_NONE; o->caught = false;
    SetState(o, ST_HIT);
    o->stun = 9; o->vx = 0; o->vy = 0;
    o->crouch = o->guard = o->shieldOn = o->hitCrouch = false;
    PlaySfx(SFX_LIGHT);
    AddText((Vector2){(a->x + o->x) / 2, a->y - 260}, "AGARRÃO!", C_AMBER, 26);
}
static void UpdateGrab(Fighter *a, Fighter *o)
{
    if (a->atkT < IAF_GRAB_HOLD)
    { /* segurando: o oponente fica colado na frente */
        if (o->grabbed) { o->x = a->x + a->face * (BodyHalf(a) + BodyHalf(o)); o->vx = 0; }
        return;
    }
    if (a->hitDone || !o->grabbed) return;
    a->hitDone = true;
    o->grabbed = false;
    o->stun = 0;
    ApplyHit(a, o, IAF_GRAB_DMG, 0.5f, IAF_GRAB_PUSH, 0, (Vector2){o->x - a->face * 20, o->y - 120}, true, true);
    if (o->st == ST_HIT) { o->vy = -IAF_GRAB_VY; o->vx = a->face * IAF_GRAB_PUSH; } /* para tras, e cai derrubado */
}
/* quem foi agarrado (k) apertou fraco + forte juntos a tempo: os dois se soltam */
static void GrabEscape(int k)
{
    Fighter *d = &fz[k], *a = &fz[1 - k];
    int dir = d->x > a->x ? 1 : -1;
    d->grabbed = false;
    SetState(d, ST_HIT); d->stun = 0.2f; d->vx = dir * 320;
    a->atk = AT_NONE;
    SetState(a, ST_HIT); a->stun = 0.2f; a->vx = -dir * 320;
    memset(bufT[k], 0, sizeof bufT[k]);
    PlaySfx(SFX_BLOCK);
    AddText((Vector2){(a->x + d->x) / 2, d->y - 260}, "ESCAPOU!", C_CYAN, 26);
}
static void UpdateFighter(Fighter *a, Fighter *o, IafInput in, float dt)
{
    if (a->grabbed && !(o->st == ST_ATK && o->atk == AT_GRAB)) { a->grabbed = false; a->stun = fminf(a->stun, 0.15f); } /* quem agarrava foi interrompido */
    a->stT += dt; a->anim += dt;
    if (a->flash > 0) a->flash -= dt;
    if (a->inv > 0) a->inv -= dt;
    if (a->beamT > 0) a->beamT -= dt;
    if (a->comboT > 0) a->comboT -= dt; else a->combo = 0;
    if (a->shieldHit > 0) a->shieldHit -= dt;
    a->meter = fminf(IAF_METER_MAX, a->meter + dt * 1.2f);
    if (a->charmT > 0) { a->charmT -= dt; in = (IafInput){0}; } /* ENCANTADO: parado, sem agir */
    if (a->charmPend && o->charmT <= 0) a->charmPend = false;  /* o encanto passou sem a finalizacao */
    if (a->ch == CH_LIA && a->charmPend && OnGround(a) && (a->st == ST_IDLE || a->st == ST_WALK || a->st == ST_CROUCH || a->st == ST_BLOCK))
    { /* Papo Encantado: livre, ela finaliza sozinha */
        a->charmPend = false; a->crouch = false;
        a->face = o->x > a->x ? 1 : -1;
        StartAtk(a, AT_SPECIAL);
        a->caught = true;
    }
    bool ground = OnGround(a);
    int toward = o->x > a->x ? 1 : -1;
    bool canAct = a->st == ST_IDLE || a->st == ST_WALK || a->st == ST_CROUCH || (a->st == ST_BLOCK && a->stun <= 0);
    if (ground && (canAct || a->st == ST_JUMP)) a->face = toward;
    bool holdBack = (a->face > 0 && in.left) || (a->face < 0 && in.right);
    bool holdFwd = (a->face > 0 && in.right) || (a->face < 0 && in.left);
    /* dash: dois toques para frente dentro da janela, ou o botao de dash */
    bool fwdP = (a->face > 0 && in.rightP) || (a->face < 0 && in.leftP);
    bool backP = (a->face > 0 && in.leftP) || (a->face < 0 && in.rightP);
    bool dashReq = in.dashP;
    if (fwdP) { if (a->tapT > 0) dashReq = true; a->tapT = dashReq ? 0 : IAF_DASH_TAP; }
    else if (backP) a->tapT = 0;
    else if (a->tapT > 0) a->tapT -= dt;

    switch (a->st)
    {
    case ST_KO:
        a->vx *= 1 - 3 * dt;
        break;
    case ST_WIN:
    case ST_LOSE:
        a->vx = 0;
        break;
    case ST_HIT:
        a->stun -= dt;
        if (ground) a->vx *= 1 - 8 * dt;
        if (a->stun <= 0 && ground)
        {
            if (a->stT > 0.05f && (a->downT > 0 || a->vy > 0)) { }
            SetState(a, ST_IDLE);
        }
        break;
    case ST_BLOCK:
        a->stun -= dt;
        a->vx *= 1 - 9 * dt;
        if (a->stun <= 0) { SetState(a, ST_IDLE); }
        break;
    case ST_DASH: /* investida para frente, sem atacar */
        a->dashT += dt;
        a->vx = a->face * IAF_DASH_DIST / IAF_DASH_TIME;
        if (a->dashT >= IAF_DASH_TIME) { a->vx = 0; SetState(a, ST_IDLE); }
        break;
    case ST_ATK:
    {
        if (in.grabP && a->atk != AT_GRAB && a->atkT <= IAF_GRAB_TOGETHER + 0.02f && !a->hitDone && CanGrab(a, o)) { StartGrab(a, o); break; } /* o 2o botao veio logo depois */
        if (a->cancelT > 0)
        { /* combo: fraco que acertou cancela no 2o fraco; o 2o fraco cancela no forte */
            a->cancelT -= dt;
            if (a->chain == 1 && in.lightP) { StartAtk(a, AT_LIGHT); a->chain = 2; ChainStun(a, o); break; }
            if (a->chain == 2 && in.heavyP) { StartAtk(a, in.up ? AT_UPPER : (holdFwd ? AT_FWDH : AT_HEAVY)); a->chain = 3; ChainStun(a, o); break; }
        }
        a->atkT += dt;
        if (ground && (a->atk == AT_LIGHT || a->atk == AT_HEAVY || a->atk == AT_LOW || a->atk == AT_FWDH || a->atk == AT_UPPER))
        { /* avanco do corpo durante o preparo e o ativo do golpe */
            const Atk *d = &ATK[a->ch][a->atk];
            float win = d->st + d->ac, t0 = a->atkT - dt;
            float adv = a->atk == AT_LIGHT ? IAF_LUNGE_LIGHT : (a->atk == AT_HEAVY ? IAF_LUNGE_HEAVY : (a->atk == AT_FWDH ? IAF_LUNGE_FWDH : (a->atk == AT_UPPER ? IAF_LUNGE_LIGHT : IAF_LUNGE_LOW)));
            if (a->ch == CH_CODINHO) adv *= XC_LUNGE_MULT; /* pressao curta: entra no golpe com o corpo todo */
            if (a->ch == CH_ELIRA) adv *= IAF_ELIRA_LUNGE_MUL; /* arte com pouco movimento: avanca mais */
            if (t0 < win) a->x += a->face * adv * fminf(dt, win - t0) / win;
        }
        if (ground && a->ch == CH_CLAUDINHO && (a->atk == AT_HEAVY || (a->atk == AT_FWDH && !texClaudinho.id)) && OnGround(o) && o->st != ST_KO) /* o soco longo do desenho novo estica ~530 px: nao recua */
        { /* o punho/pe do sprite vai ate CL_STRIKE_REACH: colado, o Claudinho recua no preparo para o golpe
             terminar dentro do corpo do oponente em vez de atravessa-lo (na parede, quem recua e o oponente) */
            const Atk *d = &ATK[a->ch][a->atk];
            float need = CL_STRIKE_REACH - BodyHalf(o) - 6, dist = (o->x - a->x) * a->face;
            if (dist > 0 && dist < need && a->atkT < d->st + d->ac)
            {
                float left = d->st - a->atkT, gap = need - dist;
                float mv = left > dt ? gap * dt / left : gap;
                float back = a->x - a->face * mv;
                if (back < IAF_WALL_L || back > IAF_WALL_R)
                {
                    float can = a->face > 0 ? a->x - IAF_WALL_L : IAF_WALL_R - a->x;
                    a->x -= a->face * can;
                    o->x += a->face * (mv - can);
                    o->x = Clamp(o->x, IAF_WALL_L, IAF_WALL_R);
                }
                else a->x = back;
            }
        }
        if (a->atk == AT_SPECIAL) UpdateSpecial(a, o, dt);
        else if (a->atk == AT_GRAB) UpdateGrab(a, o);
        else
        {
            const Atk *d = &ATK[a->ch][a->atk];
            if (a->atkT >= d->st && a->atkT < d->st + d->ac && !a->hitDone)
            {
                float x0 = a->x + a->face * 10, x1 = a->x + a->face * d->rx;
                float top = (a->atk == AT_AIR) ? a->y - d->top : a->y - d->top;
                Rectangle hb = {fminf(x0, x1), top, fabsf(x1 - x0), d->h};
                if (Overlap(hb, Hurt(o)))
                {
                    a->hitDone = true;
                    Vector2 at = (Vector2){o->x - a->face * (Hurt(o).width * 0.5f - 7), top + d->h * 0.5f}; /* na borda de quem apanha */
                    bool up = a->atk == AT_UPPER;
                    float sc = a->chain == 2 ? IAF_CHAIN_SCALE2 : (a->chain == 3 ? IAF_CHAIN_SCALE3 : 1.0f); /* dano do combo escalonado */
                    bool hit = ApplyHit(a, o, d->dmg * sc, d->stun, d->push, d->type, at, false, up || (a->atk == AT_HEAVY && a->ch == CH_CLAUDINHO && !OnGround(o)));
                    if (hit && (a->chain == 1 || a->chain == 2)) a->cancelT = IAF_CHAIN_WINDOW;
                    if (hit && a->chain == 3) AddText((Vector2){o->x, o->y - 250}, "COMBO!", C_AMBER, 30);
                    if (hit && up && o->juggle <= 1) o->vy = -IAF_UPPER_LAUNCH; /* lancamento inicial: sobe mais sem travar oponente no ar */
                }
            }
        }
        if (a->st == ST_ATK && a->atkT >= AtkTotal(a))
        {
            if (a->atk == AT_AIR && !ground) { a->st = ST_JUMP; }
            else SetState(a, ST_IDLE);
            a->atk = AT_NONE;
        }
        /* pousou: o aereo acaba; a pisada do Gravinho (que mergulha) termina a recuperacao no chao, senao
           pular e pisar colado acertava a cada 8 quadros, antes de o oponente sair do atordoamento */
        if (a->atk == AT_AIR && ground && a->vy >= 0 && a->stT > 0.05f && !(a->ch == CH_GRAV && a->atkT < AtkTotal(a))) { SetState(a, ST_IDLE); a->atk = AT_NONE; }
        else if (a->atk == AT_AIR && ground && a->vy >= 0) a->vx = 0; /* pisada: parada no chao ate recuperar */
        if (a->atk != AT_SPECIAL && a->atk != AT_AIR && ground) a->vx *= 1 - 10 * dt;
        if (a->atk == AT_SPECIAL && a->ch != CH_CODINHO) a->vx *= 1 - 10 * dt;
        if (a->atk == AT_SPECIAL && a->ch == CH_CODINHO && a->atkT > SP_ST[CH_CODINHO] + SP_AC[CH_CODINHO]) a->vx *= 1 - 12 * dt;
    }
    break;
    case ST_JUMP:
        if (in.heavyP && a->stT < IAF_UPPER_CANCEL && !a->airAtkUsed)
        { /* cima + forte quase juntos: o pulo que acabou de sair vira uppercut */
            a->y = IAF_GROUND_Y; a->vy = 0;
            StartAtk(a, AT_UPPER);
            break;
        }
        if ((in.lightP || in.heavyP) && !a->airAtkUsed)
        {
            a->airAtkUsed = true; a->atk = AT_AIR; a->atkT = 0; a->hitDone = false; a->st = ST_ATK; a->stT = 0;
            if (a->ch == CH_GRAV) a->vy = fmaxf(a->vy, IAF_GRAV_SLAM_VY); /* ground slam: mergulha com a gravidade */
        }
        break;
    default: /* parado / andando / agachado */
        a->crouch = ground && in.down;
        if (in.grabP && CanGrab(a, o)) { StartGrab(a, o); break; } /* fora de alcance, sai o golpe fraco */
        if (in.specialP && a->meter >= IAF_SPECIAL_COST && !(a->ch == CH_GRAV && well.on)) { a->meter -= IAF_SPECIAL_COST; a->crouch = false; StartAtk(a, AT_SPECIAL); PlaySfx(SFX_SP_CHARGE); break; }
        if (in.lightP) { StartAtk(a, a->crouch ? AT_LOW : AT_LIGHT); break; }
        if (in.heavyP)
        { /* agachado: rasteira; cima: uppercut; frente: soco longo; parado: forte */
            StartAtk(a, a->crouch ? AT_LOW : (in.up ? AT_UPPER : (holdFwd ? AT_FWDH : AT_HEAVY)));
            break;
        }
        if (dashReq && ground && !a->crouch)
        {
            a->dashT = 0;
            a->vx = a->face * IAF_DASH_DIST / IAF_DASH_TIME;
            SetState(a, ST_DASH);
            PlaySfx(SFX_DASH);
            break;
        }
        if (in.upP && ground)
        {
            a->crouch = false;
            a->vy = -IAF_JUMP_SPEED;
            a->vx = holdFwd ? a->face * 300.0f : (holdBack ? -a->face * 260.0f : 0);
            a->airAtkUsed = false; a->hoverT = 0;
            SetState(a, ST_JUMP);
            break;
        }
        if (a->crouch) { if (a->st != ST_CROUCH) SetState(a, ST_CROUCH); a->vx = 0; }
        else if (holdFwd || holdBack)
        {
            float sp = a->ch == CH_GRAV ? 290 : (a->ch == CH_CODINHO ? 300 : (a->ch == CH_AURA ? 285 : (a->ch == CH_LIA ? 262 : (a->ch == CH_PROF ? 265 : 255)))); /* a AURA_67 flutua mais solta; a LIA anda de passarela; o PROFUNDINHO em passos curtos de kung fu */
            a->vx = holdFwd ? a->face * sp : -a->face * sp * 0.8f;
            if (a->st != ST_WALK) SetState(a, ST_WALK);
        }
        else { a->vx = 0; if (a->st != ST_IDLE) SetState(a, ST_IDLE); }
        break;
    }
    /* defesa: segurar para tras no chao, sem estar atacando/apanhando */
    a->guard = ground && holdBack && (a->st == ST_IDLE || a->st == ST_WALK || a->st == ST_CROUCH || a->st == ST_BLOCK);
    { /* defesa por proximidade: segurando para tras com golpe/projetil/poco vindo, ela para e abre a defesa */
        bool threatNear = (o->st == ST_ATK && fabsf(o->x - a->x) < 330) || (well.on && well.owner != Idx(a));
        for (int i = 0; i < IAF_MAX_PROJ && !threatNear; i++)
            if (proj[i].on && proj[i].owner != Idx(a) && (a->x - proj[i].x) * proj[i].vx > 0 && fabsf(a->x - proj[i].x) < 380) threatNear = true;
        bool on = a->guard && (threatNear || a->st == ST_BLOCK);
        if (on)
        {
            if (!a->shieldOn) a->shieldT = 0;
            a->shieldT += dt;
            if (a->st == ST_WALK) { a->vx = 0; SetState(a, ST_IDLE); }
        }
        a->shieldOn = on;
    }
    if (a->st != ST_IDLE && a->st != ST_WALK && a->st != ST_CROUCH && a->st != ST_BLOCK && !(a->st == ST_ATK && a->atk == AT_LOW)) a->crouch = false;
    if (a->st == ST_ATK && a->atk == AT_LOW) a->crouch = true;

    /* fisica */
    bool held = well.on && well.caught && a == &fz[1 - well.owner];
    if (!held)
    {
        float g = IAF_GRAVITY;
        if (a->ch == CH_GRAV && a->st == ST_JUMP && !ground && in.up && a->vy > 0 && a->hoverT < 0.9f) { g = IAF_GRAVITY * 0.12f; a->hoverT += dt; } /* plana */
        if (!ground || a->vy < 0) a->vy += g * dt;
        if (a->ch == CH_GRAV && a->st == ST_JUMP && !ground && in.up && a->vy > 120 && a->hoverT < 0.9f) a->vy = 120;
        a->x += a->vx * dt;
        a->y += a->vy * dt;
        if (a->y >= IAF_GROUND_Y)
        {
            a->juggle = 0;
            bool wasAir = a->vy > 300;
            a->y = IAF_GROUND_Y;
            if (a->st == ST_KO) { a->vy = 0; a->vx *= 0.5f; }
            else if (a->st == ST_HIT && wasAir && a->stT > 0.05f) { a->down = true; PlaySfx(SFX_FALL); a->downT = 0.75f; a->vy = 0; shake = fmaxf(shake, 0.15f); HitSparks((Vector2){a->x, IAF_GROUND_Y}, C_DIM, 8, 200); }
            else a->vy = 0;
            if (a->st == ST_JUMP) { SetState(a, ST_IDLE); a->vx = 0; }
        }
    }
    if (a->down)
    {
        a->downT -= dt;
        a->vx *= 1 - 6 * dt;
        if (a->st == ST_HIT) a->stun = fmaxf(a->stun, 0.05f);
        if (a->downT <= 0) { a->down = false; a->inv = 0.35f; SetState(a, ST_IDLE); a->stun = 0; }
    }
    if (a->x < IAF_WALL_L) a->x = IAF_WALL_L;
    if (a->x > IAF_WALL_R) a->x = IAF_WALL_R;
    a->hpShown = a->hpShown > a->hp ? fmaxf(a->hp, a->hpShown - 260 * dt * (a->flash > 0 ? 0 : 1)) : a->hp;
    a->groundT = OnGround(a) ? a->groundT + dt : 0;
}

static void UpdateProjectiles(float dt)
{
    for (int i = 0; i < IAF_MAX_PROJ; i++)
    {
        Proj *p = &proj[i];
        if (!p->on) continue;
        p->t += dt;
        p->x += p->vx * dt;
        if (p->hitCd > 0) p->hitCd -= dt;
        if (p->x < -80 || p->x > SCREEN_WIDTH + 80) { p->on = false; continue; }
        if (p->dragon)
        { /* dragao: rastro de gotas na cauda; passado o tempo, se desfaz em ondas (sem acertar) e some */
            if ((int)(p->t * 60) % 2 == 0) AddPart((Vector2){p->x - (p->vx > 0 ? 230 : -230), p->y + 40 + (Rand01() - 0.5f) * 60}, (Vector2){-p->vx * 0.15f, -50}, 0.4f, 2 + Rand01() * 3, Rand01() < 0.7f ? DS_WATER : C_WHITE, 1);
            if (p->t >= DS_DRAGON_LIFE) { p->vx *= 1 - 6 * dt; if (p->t >= DS_DRAGON_LIFE + DS_DRAGON_FADE) p->on = false; continue; }
        }
        else if ((int)(p->t * 60) % 2 == 0) AddPart((Vector2){p->x - (p->vx > 0 ? 40 : -40), p->y + (Rand01() - 0.5f) * 30 + (p->wave ? 40 : 0)}, (Vector2){-p->vx * 0.2f, p->wave ? -60 : 0}, 0.35f, 3, p->wave ? (Color){214, 236, 238, 255} : (p->charm ? CHCOL[CH_LIA] : C_CYAN), 1);
        Fighter *o = &fz[1 - p->owner];
        float r = p->wave ? IRK(38) : 38; /* a onda acompanha o tamanho da Iara */
        /* choque entre projeteis */
        for (int j = 0; j < IAF_MAX_PROJ; j++)
        {
            Proj *q = &proj[j];
            if (j == i || !q->on || q->owner == p->owner) continue;
            float cw = (p->dragon || q->dragon) ? 150 : 40, chh = (p->dragon || q->dragon) ? 110 : 40; /* o dragao e grande */
            if (fabsf(q->x - p->x) < cw && fabsf(q->y - p->y) < chh)
            {
                AddImpact((Vector2){(p->x + q->x) / 2, p->y}, 2.2f, 1);
                p->on = false; q->on = false;
            }
        }
        if (!p->on) continue;
        Rectangle hb = {p->x - r, p->y - r, r * 2, r * 2};
        if (p->dragon) hb = p->vx > 0 ? (Rectangle){p->x - 60, p->y - 105, 330, 225} : (Rectangle){p->x - 270, p->y - 105, 330, 225}; /* cabeca e corpo da frente, ate o chao */
        if (p->hitCd <= 0 && Overlap(hb, Hurt(o)) && o->st != ST_KO && !o->down)
        {
            if (PrismActive(o) && (p->vx > 0) != (o->face > 0))
            { /* reflete */
                p->owner = 1 - p->owner;
                p->vx = -p->vx * 1.2f;
                p->dmg *= CL_REFLECT_MULT;
                p->reflected = true;
                p->hitCd = 0.1f;
                HitSparks((Vector2){p->x, p->y}, C_AMBER, 14, 300);
                AddText((Vector2){o->x, o->y - 250}, "REFLETIDO!", C_AMBER, 24);
                o->meter = fminf(IAF_METER_MAX, o->meter + 10);
                continue;
            }
            Fighter *a = &fz[p->owner];
            g_projHit = true;
            Vector2 at = {p->x, p->y};
            if (p->dragon) at = (Vector2){o->x - (p->vx > 0 ? 30 : -30), o->y - 120}; /* a mordida no corpo do oponente */
            bool bite = p->dragon && p->hits == 1; /* a 2a mordida joga longe */
            ApplyHit(a, o, p->dmg, p->charm ? 0.2f : 0.35f, p->charm ? 40 : (bite ? 420 : 120), 0, at, false, bite);
            if (p->dragon) AddImpactBite(at, p->vx > 0 ? 1 : -1);
            g_projHit = false;
            if (p->charm && !p->reflected && o->st == ST_HIT && o->hp > 0)
            { /* Papo Encantado: o balao entrou (nao foi defendido nem refletido): encanta e a LIA vai finalizar */
                o->charmT = LI_CHARM_T;
                a->charmPend = true;
                AddText((Vector2){o->x, o->y - 260}, "ENCANTO!", CHCOL[CH_LIA], 24);
                HitSparks((Vector2){p->x, p->y}, CHCOL[CH_LIA], 18, 320);
            }
            p->hits--;
            p->hitCd = 0.16f;
            if (p->hits <= 0)
            {
                p->on = false;
                if (p->wave && texIara.id) AddImpactWave((Vector2){p->x, p->y}, p->vx > 0 ? 1 : -1);
                else if (p->charm) HitSparks((Vector2){p->x, p->y}, CHCOL[CH_LIA], 12, 260); /* o balao estoura em coracoes */
                else if (p->dragon) { p->on = true; p->t = fmaxf(p->t, DS_DRAGON_LIFE); } /* mordeu: o dragao se desfaz em ondas */
                else AddImpact((Vector2){p->x, p->y}, 3.4f, p->vx > 0 ? 1 : -1);
            }
        }
    }
}

static void UpdateParts(float dt)
{
    for (int k = 0; k < 2; k++)
        if (fz[k].hitShake > 0) fz[k].hitShake -= dt; /* corre mesmo durante a pausa de impacto */
    for (int i = 0; i < IAF_MAX_PARTS; i++)
    {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        p->life -= dt;
        p->p = Vector2Add(p->p, Vector2Scale(p->v, dt));
        if (p->kind == 0) p->v = Vector2Scale(p->v, 1 - 4 * dt);
        if (p->kind == 5) p->v.y += 900 * dt; /* lascas caem */
    }
    for (int i = 0; i < 16; i++)
        if (impacts[i].on) { impacts[i].t += dt; if (impacts[i].t > 0.32f) impacts[i].on = false; }
}
static void DrawParts(void)
{
    for (int i = 0; i < IAF_MAX_PARTS; i++)
    {
        Part *p = &parts[i];
        if (p->life <= 0) continue;
        float k = p->life / p->max;
        if (p->kind == 0)
        {
            Vector2 d = Vector2Scale(Vector2Normalize(p->v), 6 + p->size * 2);
            DrawLineEx(Vector2Subtract(p->p, d), p->p, p->size, Fade(p->c, k));
        }
        else if (p->kind == 1) DrawCircleV(p->p, p->size, Fade(p->c, k));
        else if (p->kind == 2) TxtO(p->txt, p->p.x, p->p.y, (int)p->size, Fade(p->c, fminf(1, k * 2)), Fade(C_INK, fminf(1, k * 2)));
        else if (p->kind == 3) { float r = p->size * (1.4f - k); DrawRing(p->p, r - 3, r, 0, 360, 32, Fade(p->c, k * 0.8f)); }
        else if (p->kind == 4)
        { /* estrela de impacto: 8 pontas que crescem e afinam */
            float q = 1 - k, rot = p->v.x;
            for (int s = 0; s < 8; s++)
            {
                float an = rot + s * 0.785f, len = p->size * ((s % 2 ? 0.55f : 1.0f) * (0.6f + 0.6f * q)), w = (s % 2 ? 3.0f : 5.0f) * k + 1;
                Vector2 d = {cosf(an), sinf(an)}, n = {-d.y, d.x};
                Vector2 tip = Vector2Add(p->p, Vector2Scale(d, len));
                Vector2 b0 = Vector2Add(Vector2Add(p->p, Vector2Scale(d, p->size * 0.12f)), Vector2Scale(n, w));
                Vector2 b1 = Vector2Subtract(Vector2Add(p->p, Vector2Scale(d, p->size * 0.12f)), Vector2Scale(n, w));
                Tri(b0, b1, tip, Fade(p->c, k));
                Tri(Vector2Add(p->p, Vector2Scale(n, w * 0.5f)), Vector2Subtract(p->p, Vector2Scale(n, w * 0.5f)), Vector2Add(p->p, Vector2Scale(d, len * 0.6f)), Fade(WHITE, k));
            }
            DrawCircleV(p->p, p->size * 0.22f * k + 2, Fade(WHITE, k));
        }
        else if (p->kind == 7)
        { /* clarao do canhao */
            float q = 1 - k;
            DrawCircleV(p->p, p->size * (0.55f + 0.3f * q), Fade(p->c, 0.45f * k));
            for (int s = 0; s < 4; s++)
            {
                float an = s * 1.5708f + 0.785f;
                Vector2 d = {cosf(an), sinf(an)};
                DrawLineEx(Vector2Add(p->p, Vector2Scale(d, p->size * 0.3f)), Vector2Add(p->p, Vector2Scale(d, p->size * (0.8f + 0.5f * q))), 3 * k + 1, Fade(WHITE, k));
            }
            DrawLineEx(Vector2Add(p->p, (Vector2){-p->size * 1.1f, 0}), Vector2Add(p->p, (Vector2){p->size * 1.1f, 0}), 4 * k + 1, Fade(WHITE, k));
            DrawCircleV(p->p, p->size * 0.32f * k + 2, Fade(WHITE, k));
            DrawRing(p->p, p->size * (0.6f + q), p->size * (0.6f + q) + 2, 0, 360, 28, Fade(p->c, k));
        }
        else if (p->kind == 5) DrawPoly(p->p, 6, p->size, p->life * 900, Fade(ColorLerp(p->c, WHITE, 0.4f), k));
        else if (p->kind == 6)
        { /* clarao vertical do bloqueio */
            float h = p->size * (1.2f + (1 - k) * 0.8f);
            DrawRectangleRec((Rectangle){p->p.x - 5 * k - 1, p->p.y - h, 10 * k + 2, h * 2}, Fade(p->c, 0.5f * k));
            DrawRectangleRec((Rectangle){p->p.x - 1.5f, p->p.y - h * 0.8f, 3, h * 1.6f}, Fade(WHITE, k));
        }
    }
    for (int i = 0; i < 16; i++)
        if (impacts[i].on)
        {
            if (impacts[i].kind == 1) { DrawIRFC(IRFrame(IR_IMPACT, (int)(impacts[i].t / 0.32f * IR_COUNT[IR_IMPACT])), impacts[i].p, impacts[i].face, IR_DRAW, WHITE); continue; }
            if (impacts[i].kind == 4) { if (texElira2.id) DrawEFC(E2Frame(E2_BEAM_HIT, (int)(impacts[i].t / 0.32f * E2_COUNT[E2_BEAM_HIT])), impacts[i].p, impacts[i].face, 1.0f, WHITE); continue; }
            if (impacts[i].kind == 3) { DrawDFC(DSFrame(DS_BITE, (int)(impacts[i].t / 0.32f * DS_COUNT[DS_BITE])), impacts[i].p, impacts[i].face, 1.0f, WHITE); continue; }
            if (impacts[i].kind == 2) { DrawUFC(AUFrame(AU_IMPACT, (int)(impacts[i].t / 0.32f * AU_COUNT[AU_IMPACT])), impacts[i].p, impacts[i].face, 1.0f, WHITE); continue; }
            int f = (int)(impacts[i].t / 0.32f * 4);
            DrawEFC(EAFrame(EA_IMPACT, f), impacts[i].p, impacts[i].face, impacts[i].sc * 0.4f, WHITE);
        }
}
static void DrawProjectiles(void)
{
    for (int i = 0; i < IAF_MAX_PROJ; i++)
    {
        Proj *p = &proj[i];
        if (!p->on) continue;
        int face = p->vx > 0 ? 1 : -1;
        Color tint = p->reflected ? (Color){255, 210, 140, 255} : WHITE;
        if (p->dragon && texProf.id)
        { /* dragao de agua: avanca em S, morde no acerto e se desfaz; levemente translucido */
            DrawDFC(ProfDragonFrame(p->t, p->hitCd > 0.04f), (Vector2){p->x, p->y + 4 * sinf(p->t * 8)}, face, 1.0f, Fade(tint, 0.92f));
            continue;
        }
        if (p->charm && texLia.id)
        { /* balao de fala da LIA: balanca em loop */
            DrawLFC(LILoop(LI_BALLOON, p->t, 10), (Vector2){p->x, p->y + 5 * sinf(p->t * 9)}, face, 1.0f, tint);
            continue;
        }
        if (p->wave && texIara.id)
        { /* onda da Iara: rola em loop, com um rastro apagado */
            int f = IRLoop(IR_PROJ, p->t, 12);
            for (int k = 2; k >= 1; k--) DrawIRFC(f, (Vector2){p->x - face * k * IRK(30), p->y}, face, IR_DRAW, Fade(tint, 0.22f / k));
            DrawIRFC(f, (Vector2){p->x, p->y}, face, IR_DRAW, tint);
            continue;
        }
        {
            for (int k = 3; k >= 1; k--) DrawEFC(EAFrame(EA_PROJ, 3), (Vector2){p->x - face * k * 26, p->y}, face, 1.2f - k * 0.12f, Fade(tint, 0.25f));
            DrawEFC(EAFrame(EA_PROJ, 2 + ((int)(p->t * 12) % 2)), (Vector2){p->x, p->y}, face, 1.3f, tint);
            /* anel de relogio: marca a "Rajada Temporal" */
            for (int k = 0; k < 12; k++)
            {
                float an = k * 0.5236f - p->t * 6 * face;
                float r0 = 44, r1 = k % 3 == 0 ? 56 : 51;
                DrawLineEx((Vector2){p->x + cosf(an) * r0, p->y + sinf(an) * r0}, (Vector2){p->x + cosf(an) * r1, p->y + sinf(an) * r1}, 3, Fade(p->reflected ? C_AMBER : C_CYAN, 0.9f));
            }
            DrawRing((Vector2){p->x, p->y}, 42, 44, 0, 360, 40, Fade(C_CYAN, 0.5f));
        }
    }
}
static void DrawWell(void)
{
    if (!well.on) return;
    float k = Clamp(well.t / 0.2f, 0.0f, 1.0f) * Clamp((well.life - well.t) / 0.15f + 0.2f, 0.0f, 1.0f);
    Vector2 c = (Vector2){well.x, well.y};
    for (int i = 0; i < 5; i++)
    {
        float r = fmodf(140 - well.t * 160 + i * 28, 140);
        DrawRing(c, r, r + 2.5f, 0, 360, 48, Fade(i % 2 ? C_VIOLET : C_TEAL, k * (r / 140) * 0.8f));
    }
    Ring(c, 70 * k, 18 * k, gt * 2, Fade(C_TEAL, k), 3, false);
    if (texGrav.id)
    { /* vortice do atlas do Gravinho (8 quadros em loop), crescendo ao abrir */
        int f = AGLoop(AA_WELL, well.t, 0.07f);
        const AFrame *e = &AF[f];
        float sc = AG_SCALE * fmaxf(k, 0.2f);
        DrawAF(f, c.x - (e->w * 0.5f - e->ax) * sc, c.y - (e->h * 0.5f - e->ay) * sc, 1, sc, Fade(WHITE, fminf(1.0f, k * 1.4f)), 0);
    }
    else
    {
        DrawCircleV(c, 46 * k, Fade((Color){40, 20, 90, 255}, 0.9f));
        DrawCircleV(c, 34 * k, (Color){10, 6, 26, 255});
        DrawRing(c, 34 * k, 38 * k, 0, 360, 40, Fade(C_VIOLET, k));
    }
    Ring(c, 70 * k, 18 * k, gt * 2, Fade(C_TEAL, k), 3, true);
    Ring(c, 58 * k, 14 * k, -gt * 3 + 1, Fade(C_VIOLET, k), 2.5f, true);
}

/* ------------------------------------------------------------------ CPU */
static bool ProjThreat(int me)
{
    Fighter *a = &fz[me];
    for (int i = 0; i < IAF_MAX_PROJ; i++)
        if (proj[i].on && proj[i].owner != me && (a->x - proj[i].x) * proj[i].vx > 0 && fabsf(a->x - proj[i].x) < 340) return true;
    return false;
}
static IafInput CpuInput(int me, float dt)
{
    Fighter *a = &fz[me], *o = &fz[1 - me];
    Ai *s = &ai[me];
    IafInput in = {0};
    float dx = o->x - a->x, dist = fabsf(dx);
    int tw = dx > 0 ? 1 : -1;
    s->t -= dt;
    bool threat = o->st == ST_ATK && dist < 240 && o->atkT < AtkTotal(o) * 0.6f;
    if (a->cancelT > 0 && !s->chainTried)
    { /* fraco acertou: as vezes segue o combo */
        s->chainTried = true;
        if (Rand01() < 0.2f + s->skill * 0.5f) { if (a->chain == 1) s->once.lightP = true; else s->once.heavyP = true; }
    }
    if (a->cancelT <= 0) s->chainTried = false;
    if (a->grabbed && !s->techTried && a->stT > 0.08f)
    { /* agarrada: as vezes escapa */
        s->techTried = true;
        if (Rand01() < s->skill * 0.4f) s->once.grabP = true;
    }
    if (!a->grabbed) s->techTried = false;
    /* anti-aereo: oponente caindo por cima e perto -> uppercut (uma tentativa por pulo) */
    static bool aaTried[2];
    if (OnGround(o)) aaTried[me] = false;
    else if (!aaTried[me] && OnGround(a) && o->vy > -150 && dist < BodyHalf(a) + 150 && (a->st == ST_IDLE || a->st == ST_WALK))
    {
        aaTried[me] = true;
        if (Rand01() < s->skill * 0.6f) { s->once.heavyP = true; s->once.up = true; s->t = 0.3f; }
    }
    bool pthreat = ProjThreat(me);
    if (well.on && well.owner != me && !well.caught) threat = true;
    if ((threat || pthreat) && !s->reacted)
    {
        s->reacted = true;
        float r = Rand01();
        if (a->ch == CH_CLAUDINHO && a->meter >= IAF_SPECIAL_COST && r < 0.4f) { s->once.specialP = true; }
        else if (r < s->skill) { s->mode = AI_BLOCK; s->t = 0.4f; s->low = (o->atk == AT_LOW); }
        else if (pthreat && r < s->skill + 0.25f) { s->once.upP = true; s->mode = AI_FWD; s->t = 0.5f; }
    }
    if (!threat && !pthreat) s->reacted = false;
    if (s->t <= 0)
    {
        float r = Rand01();
        s->low = false;
        s->mode = AI_IDLE;
        s->t = 0.15f + Rand01() * 0.25f;
        bool sp = a->meter >= IAF_SPECIAL_COST;
        bool prism = (a->ch == CH_ELIRA || a->ch == CH_IARA || a->ch == CH_LIA || a->ch == CH_PROF) && o->ch == CH_CLAUDINHO && o->meter >= IAF_SPECIAL_COST; /* a rajada e a onda voltariam refletidas */
        if (dist > 420)
        {
            if (sp && a->ch == CH_ELIRA && !prism && r < 0.7f) s->once.specialP = true;
            else if (sp && a->ch == CH_IARA && !prism && r < 0.6f) s->once.specialP = true; /* onda de longe */
            else if (sp && a->ch == CH_AURA && r < 0.45f && dist < AU_SP_REACH) s->once.specialP = true; /* some e reaparece colada */
            else if (sp && a->ch == CH_LIA && !prism && r < 0.55f) s->once.specialP = true; /* balao de longe */
            else if (sp && a->ch == CH_PROF && !prism && r < 0.5f && dist < 640) s->once.specialP = true; /* o dragao alcanca ~600 px */
            else if (sp && a->ch == CH_GRAV && r < 0.35f && dist < 560) s->once.specialP = true;
            else if (sp && a->ch == CH_CODINHO && r < 0.3f && dist < 560) s->once.specialP = true;
            else { s->mode = AI_FWD; s->t = 0.3f + Rand01() * 0.4f; if (Rand01() < 0.3f) s->once.dashP = true; }
        }
        else if (dist > fmaxf(165, BodyHalf(a) + BodyHalf(o) + 22)) /* com corpos largos, ainda ha distancia para atacar */
        {
            if (r < 0.12f && dist < ATK[a->ch][AT_FWDH].rx + BodyHalf(o) + 30) { s->mode = AI_FWD; s->t = 0.12f; s->once.heavyP = true; } /* soco longo */
            else if (r < 0.45f) { s->mode = AI_FWD; s->t = 0.2f + Rand01() * 0.3f; }
            else if (r < 0.6f) { s->mode = AI_JUMPIN; s->once.upP = true; s->t = 0.7f; }
            else if (sp && a->ch == CH_GRAV && r < 0.85f) s->once.specialP = true;
            else if (sp && a->ch == CH_CODINHO && r < 0.85f) s->once.specialP = true;
            else if (sp && a->ch == CH_IARA && !prism && r < 0.8f) s->once.specialP = true;
            else if (sp && a->ch == CH_AURA && r < 0.8f) s->once.specialP = true;
            else if (sp && a->ch == CH_LIA && !prism && r < 0.8f) s->once.specialP = true;
            else if (sp && a->ch == CH_PROF && !prism && r < 0.8f) s->once.specialP = true;
            else if (r < 0.9f) { s->mode = AI_BACK; s->t = 0.25f; }
        }
        else
        {
            if ((o->shieldOn || o->st == ST_BLOCK) && Rand01() < 0.2f + s->skill * 0.3f) s->once.grabP = true; /* parede de defesa: agarra */
            else if (r < 0.32f) s->once.lightP = true;
            else if (r < 0.5f) s->once.heavyP = true;
            else if (r < 0.64f) { s->mode = AI_IDLE; s->low = true; s->once.lightP = true; }
            else if (r < 0.78f) { s->mode = AI_BLOCK; s->t = 0.4f; }
            else if (r < 0.88f) { s->mode = AI_BACK; s->t = 0.3f; }
            else if (sp && a->ch != CH_GRAV && !prism) s->once.specialP = true;
        }
    }
    switch (s->mode)
    {
    case AI_FWD: if (tw > 0) in.right = true; else in.left = true; break;
    case AI_BACK:
    case AI_BLOCK: if (tw > 0) in.left = true; else in.right = true; in.down = s->low; break;
    case AI_JUMPIN:
        if (tw > 0) in.right = true; else in.left = true;
        if (!OnGround(a) && dist < 160 && a->vy > -200) in.lightP = true;
        if (a->ch == CH_GRAV && !OnGround(a)) in.up = true;
        break;
    default: in.down = s->low && (s->once.lightP); break;
    }
    if (s->once.lightP) { in.lightP = true; }
    if (s->once.heavyP) in.heavyP = true;
    if (s->once.up) in.up = true; /* cima segurado sem pular (uppercut) */
    if (s->once.dashP) in.dashP = true;
    if (s->once.specialP) in.specialP = true;
    if (s->once.grabP) in.grabP = true;
    if (s->once.upP) { in.upP = true; in.up = true; }
    memset(&s->once, 0, sizeof(s->once));
    if ((a->ch == CH_ELIRA || a->ch == CH_IARA || a->ch == CH_LIA || a->ch == CH_PROF) && o->ch == CH_CLAUDINHO && o->st == ST_ATK && o->atk == AT_SPECIAL)
    { /* prisma de pe: golpe, rajada ou onda so voltam como feixe/reflexo; ela espera defendendo e, colada, agarra */
        in.lightP = in.heavyP = in.specialP = in.upP = in.dashP = false;
        in.left = o->x > a->x; in.right = !in.left; in.up = false;
        if (fabsf(o->x - a->x) <= BodyHalf(a) + BodyHalf(o) + IAF_GRAB_RANGE) in.grabP = true; /* o agarrao passa pelo prisma */
    }
    return in;
}
/* ------------------------------------------------------------------ controles: teclado + ate 2 gamepads
   Gamepad (Xbox ou PlayStation, pelo mapeamento padrao da raylib): analogico esquerdo ou direcional
   movem; face esquerda (X / quadrado) = golpe fraco; face de cima (Y / triangulo) = golpe forte;
   face direita (B / circulo) = voltar nos menus (sem uso na luta); face de baixo (A / X) = pular; ombro ou gatilho
   direito = especial; START = pausa. O teclado continua valendo em paralelo. */
#define IAF_PADS 2
typedef struct { bool on; float ax, ay, rt, lt; bool b[32]; } PadRaw;
enum { VB_LEFT, VB_RIGHT, VB_UP, VB_DOWN, VB_LIGHT, VB_HEAVY, VB_BACK, VB_JUMP, VB_SPECIAL, VB_START, VB_SELECT, VB_DASH, VB_GRAB, VB_N };
static PadRaw padNow[IAF_PADS], padPrev[IAF_PADS];
static bool padKnown[IAF_PADS];
static float padToastT = 0;
static char padToast[64];
static bool versusMode = false; /* 1 x 1: P1 = controle 1 + WASD; P2 = controle 2 + setas/teclado numerico */
/* gancho para testar sem controle fisico (harness): se definido, substitui a leitura do hardware */
static bool (*iafPadHook)(int pad, PadRaw *out) = NULL;

static void ReadPadRaw(int i, PadRaw *r)
{
    memset(r, 0, sizeof *r);
    if (iafPadHook) { r->on = iafPadHook(i, r); return; }
    if (!IsGamepadAvailable(i)) return;
    r->on = true;
    r->ax = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_X);
    r->ay = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_Y);
    r->rt = GetGamepadAxisMovement(i, GAMEPAD_AXIS_RIGHT_TRIGGER);
    r->lt = GetGamepadAxisMovement(i, GAMEPAD_AXIS_LEFT_TRIGGER);
    for (int b = 1; b <= GAMEPAD_BUTTON_RIGHT_THUMB && b < 32; b++) r->b[b] = IsGamepadButtonDown(i, b);
}
/* botoes virtuais de um controle */
static void PadVB(const PadRaw *r, bool v[VB_N])
{
    memset(v, 0, sizeof(bool) * VB_N);
    if (!r->on) return;
    v[VB_LEFT] = r->b[GAMEPAD_BUTTON_LEFT_FACE_LEFT] || r->ax < -0.45f;
    v[VB_RIGHT] = r->b[GAMEPAD_BUTTON_LEFT_FACE_RIGHT] || r->ax > 0.45f;
    v[VB_UP] = r->b[GAMEPAD_BUTTON_LEFT_FACE_UP] || r->ay < -0.6f;
    v[VB_DOWN] = r->b[GAMEPAD_BUTTON_LEFT_FACE_DOWN] || r->ay > 0.55f;
    v[VB_LIGHT] = r->b[GAMEPAD_BUTTON_RIGHT_FACE_LEFT];
    v[VB_HEAVY] = r->b[GAMEPAD_BUTTON_RIGHT_FACE_UP];
    v[VB_BACK] = r->b[GAMEPAD_BUTTON_RIGHT_FACE_RIGHT];
    v[VB_JUMP] = r->b[GAMEPAD_BUTTON_RIGHT_FACE_DOWN];
    v[VB_SPECIAL] = r->b[GAMEPAD_BUTTON_RIGHT_TRIGGER_1] || r->b[GAMEPAD_BUTTON_RIGHT_TRIGGER_2] || r->rt > 0.5f;
    v[VB_START] = r->b[GAMEPAD_BUTTON_MIDDLE_RIGHT];
    v[VB_SELECT] = r->b[GAMEPAD_BUTTON_MIDDLE_LEFT];
    v[VB_DASH] = r->b[GAMEPAD_BUTTON_LEFT_TRIGGER_1]; /* ombro esquerdo: LB / L1 */
    v[VB_GRAB] = r->b[GAMEPAD_BUTTON_LEFT_TRIGGER_2] || r->lt > 0.5f; /* gatilho esquerdo: LT / L2 = agarrao */
}
static bool PadDown(int i, int vb)
{
    bool v[VB_N];
    PadVB(&padNow[i], v);
    return v[vb];
}
static bool PadPressed(int i, int vb)
{
    bool v[VB_N], p[VB_N];
    PadVB(&padNow[i], v);
    PadVB(&padPrev[i], p);
    return v[vb] && !p[vb];
}
static bool AnyPadPressed(int vb)
{
    for (int i = 0; i < IAF_PADS; i++)
        if (PadPressed(i, vb)) return true;
    return false;
}
/* botao do controle sem botao virtual (cliques dos analogicos, usados no treino) */
static bool AnyPadRawPressed(int btn)
{
    for (int i = 0; i < IAF_PADS; i++)
        if (padNow[i].on && padNow[i].b[btn] && !padPrev[i].b[btn]) return true;
    return false;
}
/* o controle i esta sendo usado por um jogador humano na luta atual? */
static bool PadInUse(int i)
{
    if (versusMode) return true;
    return !cpu[0] && (i == 0 || !padNow[0].on);
}
static void PollPads(float dt)
{
    for (int i = 0; i < IAF_PADS; i++)
    {
        padPrev[i] = padNow[i];
        ReadPadRaw(i, &padNow[i]);
        if (padNow[i].on != padKnown[i])
        { /* conectou ou desconectou agora */
            padKnown[i] = padNow[i].on;
            snprintf(padToast, sizeof padToast, "CONTROLE %d %s", i + 1, padNow[i].on ? "CONECTADO" : "DESCONECTADO");
            padToastT = 2.5f;
            if (!padNow[i].on && iafScreen == SC_FIGHT && rstate == RS_FIGHT && PadInUse(i)) paused = true;
        }
    }
    if (padToastT > 0) padToastT -= dt;
}

typedef enum { KB_ALL, KB_P1, KB_P2 } KbSet;
/* entrada de um jogador: um conjunto de teclas + um controle (pad = -1: qualquer controle) */
static IafInput ReadPlayer(KbSet kb, int pad)
{
    IafInput in = {0};
    if (kb == KB_ALL || kb == KB_P1)
    {
        in.left = IsKeyDown(KEY_A);
        in.right = IsKeyDown(KEY_D);
        in.up = IsKeyDown(KEY_W);
        in.upP = IsKeyPressed(KEY_W);
        in.down = IsKeyDown(KEY_S);
        in.lightP = IsKeyPressed(KEY_J);
        in.heavyP = IsKeyPressed(KEY_K);
        in.specialP = IsKeyPressed(KEY_L);
        in.leftP = IsKeyPressed(KEY_A);
        in.rightP = IsKeyPressed(KEY_D);
    }
    if (kb == KB_ALL || kb == KB_P2)
    {
        in.left = in.left || IsKeyDown(KEY_LEFT);
        in.right = in.right || IsKeyDown(KEY_RIGHT);
        in.up = in.up || IsKeyDown(KEY_UP);
        in.upP = in.upP || IsKeyPressed(KEY_UP);
        in.down = in.down || IsKeyDown(KEY_DOWN);
        in.leftP = in.leftP || IsKeyPressed(KEY_LEFT);
        in.rightP = in.rightP || IsKeyPressed(KEY_RIGHT);
    }
    if (kb == KB_ALL)
    {
        in.lightP = in.lightP || IsKeyPressed(KEY_Z);
        in.heavyP = in.heavyP || IsKeyPressed(KEY_X);
        in.specialP = in.specialP || IsKeyPressed(KEY_C);
    }
    if (kb == KB_P2)
    { /* teclado numerico: 1 fraco, 2 forte, 3 especial */
        in.lightP = IsKeyPressed(KEY_KP_1);
        in.heavyP = IsKeyPressed(KEY_KP_2);
        in.specialP = IsKeyPressed(KEY_KP_3);
    }
    for (int i = 0; i < IAF_PADS; i++)
    {
        if ((pad >= 0 && i != pad) || !padNow[i].on) continue;
        in.left = in.left || PadDown(i, VB_LEFT);
        in.right = in.right || PadDown(i, VB_RIGHT);
        in.down = in.down || PadDown(i, VB_DOWN);
        in.up = in.up || PadDown(i, VB_UP) || PadDown(i, VB_JUMP);
        in.upP = in.upP || PadPressed(i, VB_UP) || PadPressed(i, VB_JUMP);
        in.lightP = in.lightP || PadPressed(i, VB_LIGHT);
        in.heavyP = in.heavyP || PadPressed(i, VB_HEAVY);
        in.specialP = in.specialP || PadPressed(i, VB_SPECIAL);
        in.leftP = in.leftP || PadPressed(i, VB_LEFT);
        in.rightP = in.rightP || PadPressed(i, VB_RIGHT);
        in.dashP = in.dashP || PadPressed(i, VB_DASH);
        in.grabP = in.grabP || PadPressed(i, VB_GRAB);
    }
    return in;
}
/* entrada do jogador humano no lado 'slot' (0 = esquerda, 1 = direita) */
static IafInput HumanInput(int slot)
{
    if (!versusMode) return ReadPlayer(KB_ALL, -1);
    return slot == 0 ? ReadPlayer(KB_P1, 0) : ReadPlayer(KB_P2, 1);
}
/* navegacao de menus: qualquer teclado ou controle */
static bool AltDown(void) { return IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT); }
static bool NavLeftP(void) { return IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT) || AnyPadPressed(VB_LEFT); }
static bool NavRightP(void) { return IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT) || AnyPadPressed(VB_RIGHT); }
static bool NavOkP(void) { return (IsKeyPressed(KEY_ENTER) && !AltDown()) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_J) || AnyPadPressed(VB_JUMP) || AnyPadPressed(VB_START); }
static bool NavBackP(void) { return IsKeyPressed(KEY_ESCAPE) || AnyPadPressed(VB_BACK); }
static bool PauseP(void) { return IsKeyPressed(KEY_P) || AnyPadPressed(VB_START); }
static bool NavUpP(void) { return IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP) || AnyPadPressed(VB_UP); }
static bool NavDownP(void) { return IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN) || AnyPadPressed(VB_DOWN); }
/* navegacao de UM jogador no 1 x 1: P1 = A/D + J (K desfaz) + controle 1; P2 = setas + 1/ENTER do
   teclado numerico (2 desfaz) + controle 2 */
enum { PN_LEFT, PN_RIGHT, PN_OK, PN_UNDO, PN_UP, PN_DOWN };
static bool PlayerNavP(int p, int what)
{
    static const int KL[2] = {KEY_A, KEY_LEFT}, KR[2] = {KEY_D, KEY_RIGHT}, KU[2] = {KEY_W, KEY_UP}, KD[2] = {KEY_S, KEY_DOWN};
    switch (what)
    {
    case PN_UP: return IsKeyPressed(KU[p]) || PadPressed(p, VB_UP);
    case PN_DOWN: return IsKeyPressed(KD[p]) || PadPressed(p, VB_DOWN);
    case PN_LEFT: return IsKeyPressed(KL[p]) || PadPressed(p, VB_LEFT);
    case PN_RIGHT: return IsKeyPressed(KR[p]) || PadPressed(p, VB_RIGHT);
    case PN_OK:
        if (p == 0) return IsKeyPressed(KEY_J) || IsKeyPressed(KEY_SPACE) || PadPressed(0, VB_JUMP) || PadPressed(0, VB_START);
        return IsKeyPressed(KEY_KP_1) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_ENTER) || PadPressed(1, VB_JUMP) || PadPressed(1, VB_START);
    default:
        if (p == 0) return IsKeyPressed(KEY_K) || PadPressed(0, VB_BACK);
        return IsKeyPressed(KEY_KP_2) || PadPressed(1, VB_BACK);
    }
}

/* aviso de controle conectado/desconectado e indicador dos controles */
static void DrawPadStatus(bool chips)
{
    if (chips)
    {
        for (int i = 0; i < IAF_PADS; i++)
        {
            float x = SCREEN_WIDTH - 250 + i * 120, y = 8;
            bool on = padNow[i].on;
            DrawRectangleRounded((Rectangle){x, y, 112, 22}, 0.4f, 6, on ? Fade(C_GREEN, 0.25f) : Fade(C_DIM, 0.12f));
            DrawCircleV((Vector2){x + 12, y + 11}, 5, on ? C_GREEN : Fade(C_DIM, 0.6f));
            char t[16];
            snprintf(t, sizeof t, "CONTROLE %d", i + 1);
            Txt(t, x + 22, y + 4, 13, on ? C_WHITE : C_DIM);
        }
    }
    if (padToastT > 0)
    {
        float a = Clamp(padToastT / 0.4f, 0.0f, 1.0f);
        float w = TxtW(padToast, 22) + 40;
        Rectangle r = {SCREEN_WIDTH / 2.0f - w / 2, 100, w, 40};
        DrawRectangleRounded(r, 0.4f, 6, Fade(C_INK, 0.85f * a));
        DrawRectangleRoundedLinesEx(r, 0.4f, 6, 2, Fade(strstr(padToast, "DESCONECTADO") ? C_RED : C_GREEN, a));
        TxtC(padToast, SCREEN_WIDTH / 2.0f, r.y + 9, 22, Fade(C_WHITE, a));
    }
}

/* ------------------------------------------------------------------ fluxo */
static bool voxRoundDone = false, voxLutemDone = false; /* vozes da abertura ja tocaram neste round */
static void StartRound(void)
{
    ResetFighter(&fz[0], (CharId)playerCh, 420, 1);
    ResetFighter(&fz[1], (CharId)ladder[ladderPos], 860, -1);
    fz[1].alt = (fz[0].ch == fz[1].ch);
    voxRoundDone = voxLutemDone = false;
    fz[0].meter = fz[1].meter = 0;
    ClearFx();
    memset(ai, 0, sizeof(ai));
    ai[1].skill = 0.35f + ladderPos * 0.15f;
    ai[0].skill = 0.5f;
    roundTimer = IAF_ROUND_TIME;
    rstate = RS_INTRO; rsT = 0;
    roundWinner = -1;
    fz[0].perfect = fz[1].perfect = 1;
}
static int selP[2] = {0, 1};   /* 1 x 1: personagem de cada jogador */
static bool readyP[2];         /* 1 x 1: jogador ja confirmou */
static float readyT = 0;       /* atraso depois que os dois confirmam */
static int modeSel = 0, resSel = 0;
static void ArenaSortear(void);    /* sorteia o cenario (iafight_arena.h) */
static void ArenaResetReact(void); /* zera a empolgacao da plateia (iafight_arena.h) */
static void StartMatch(void)
{
    wins[0] = wins[1] = 0;
    resSel = 0;
    roundNo = 1;
    ArenaSortear(); /* cenario da luta (iafight_arena.h) */
    StartRound();
}
static void RestartMatch(void)
{
    wins[0] = wins[1] = 0;
    resSel = 0;
    roundNo = 1;
    trainLast = trainComboDmg = 0;
    trainComboHits = 0;
    trainLastBlocked = false;
    ArenaResetReact();
    Music *m = IafMusic(musCur);
    if (m) StopMusicStream(*m);
    musCur = -1;
    StartRound();
}
static void PushApart(void)
{
    Fighter *a = &fz[0], *b = &fz[1];
    if (a->st == ST_KO || b->st == ST_KO || a->down || b->down) return;
    if (well.on && well.caught) return;
    float minD = BodyHalf(a) + BodyHalf(b);
    if (fabsf(a->y - b->y) < 150 && fabsf(a->x - b->x) < minD)
    {
        float push = (minD - fabsf(a->x - b->x)) / 2;
        int s = a->x < b->x ? -1 : 1;
        if (fabsf(a->x - b->x) < 0.5f) s = a->face > 0 ? -1 : 1;
        a->x += s * push; b->x -= s * push;
        if (a->x < IAF_WALL_L) { b->x += IAF_WALL_L - a->x; a->x = IAF_WALL_L; }
        if (b->x < IAF_WALL_L) { a->x += IAF_WALL_L - b->x; b->x = IAF_WALL_L; }
        if (a->x > IAF_WALL_R) { b->x -= a->x - IAF_WALL_R; a->x = IAF_WALL_R; }
        if (b->x > IAF_WALL_R) { a->x -= b->x - IAF_WALL_R; b->x = IAF_WALL_R; }
    }
}
static bool *BufBtn(IafInput *in, int b)
{
    switch (b)
    {
    case BB_UP: return &in->upP;
    case BB_LIGHT: return &in->lightP;
    case BB_HEAVY: return &in->heavyP;
    case BB_SPECIAL: return &in->specialP;
    case BB_DASH: return &in->dashP;
    default: return &in->grabP;
    }
}
/* o botao b ja pode agir neste quadro? */
static bool BufReady(Fighter *a, int b)
{
    if (b == BB_GRAB)
    { /* agarrao: livre, ou o fraco/forte do 1o botao acabou de sair */
        bool early = a->st == ST_ATK && a->atkT <= IAF_GRAB_TOGETHER + 0.02f && !a->hitDone && a->atk >= AT_LIGHT && a->atk <= AT_UPPER && a->atk != AT_AIR;
        return OnGround(a) && (early || a->st == ST_IDLE || a->st == ST_WALK || a->st == ST_CROUCH || (a->st == ST_BLOCK && a->stun <= 0));
    }
    if (a->st == ST_IDLE || a->st == ST_WALK || a->st == ST_CROUCH || (a->st == ST_BLOCK && a->stun <= 0)) return true;
    if (a->st == ST_JUMP && !a->airAtkUsed) return b == BB_LIGHT || b == BB_HEAVY; /* golpe aereo */
    if (a->st == ST_ATK && a->cancelT > 0) return (a->chain == 1 && b == BB_LIGHT) || (a->chain == 2 && b == BB_HEAVY); /* combo */
    return false;
}
/* guarda os botoes apertados e solta cada um quando o lutador k puder usa-lo (frozen = pausa de impacto) */
static IafInput BufferInput(int k, IafInput in, float dt, bool frozen)
{
    /* fraco e forte juntos = agarrao */
    if ((in.lightP && in.heavyP) || (in.lightP && pressAge[k][1] <= IAF_GRAB_TOGETHER) || (in.heavyP && pressAge[k][0] <= IAF_GRAB_TOGETHER)) in.grabP = true;
    pressAge[k][0] = in.lightP ? 0 : pressAge[k][0] + dt;
    pressAge[k][1] = in.heavyP ? 0 : pressAge[k][1] + dt;
    Fighter *g = &fz[1 - k];
    if (in.grabP && !frozen && fz[k].grabbed && g->st == ST_ATK && g->atk == AT_GRAB && g->atkT < IAF_GRAB_HOLD) { GrabEscape(k); return (IafInput){0}; }
    for (int b = 0; b < BB_N; b++)
    {
        bool *p = BufBtn(&in, b);
        if (*p) bufT[k][b] = b == BB_SPECIAL ? IAF_BUFFER_SPECIAL : IAF_BUFFER;
        if (frozen) continue;
        if (bufT[k][b] > 0 && BufReady(&fz[k], b)) { *p = true; bufT[k][b] = 0; }
        else { *p = false; bufT[k][b] = fmaxf(0, bufT[k][b] - dt); }
    }
    if (in.grabP) bufT[k][BB_LIGHT] = bufT[k][BB_HEAVY] = 0; /* os dois botoes viraram o agarrao */
    return in;
}
static void SimStep(float dt, IafInput i0, IafInput i1)
{
    UpdateParts(dt);
    bool frozen = hitstop > 0;
    i0 = BufferInput(0, i0, dt, frozen);
    i1 = BufferInput(1, i1, dt, frozen);
    if (frozen) { hitstop -= dt; return; }
    UpdateFighter(&fz[0], &fz[1], i0, dt);
    UpdateFighter(&fz[1], &fz[0], i1, dt);
    UpdateProjectiles(dt);
    UpdateWell(dt);
    PushApart();
}
/* ------------------------------------------------------------------ treino */
static IafInput DummyInput(void)
{
    Fighter *a = &fz[1], *o = &fz[0];
    IafInput in = {0};
    if (dummyMode == 1)
    { /* defende sempre: segura para tras quando vem golpe, rajada ou poco; agacha contra a rasteira */
        bool threat = (o->st == ST_ATK && fabsf(o->x - a->x) < 360) || ProjThreat(1) || (well.on && well.owner == 0);
        if (threat)
        {
            if (o->x > a->x) in.left = true; else in.right = true;
            in.down = o->st == ST_ATK && o->atk == AT_LOW;
        }
    }
    else if (dummyMode == 2 && OnGround(a) && (a->st == ST_IDLE || a->st == ST_WALK)) in.upP = in.up = true;
    return in;
}
/* um quadro do treino: teclas do treino, vida e carga cheias, cronometro parado; devolve a entrada do boneco */
static IafInput TrainStep(float dt)
{
    if (IsKeyPressed(KEY_F2) || AnyPadRawPressed(GAMEPAD_BUTTON_LEFT_THUMB)) dummyMode = (dummyMode + 1) % DUMMY_MODES;
    if (IsKeyPressed(KEY_F4) && texElira2.id) eliraNovos = !eliraNovos; /* modo de teste: sprites novos da Elira */
    if (IsKeyPressed(KEY_F3) || AnyPadRawPressed(GAMEPAD_BUTTON_RIGHT_THUMB))
    { /* volta os dois para o meio */
        ResetFighter(&fz[0], fz[0].ch, 420, 1);
        ResetFighter(&fz[1], fz[1].ch, 860, -1);
        ClearFx();
    }
    roundTimer = IAF_ROUND_TIME;
    for (int k = 0; k < 2; k++)
    {
        Fighter *f = &fz[k];
        if (!(k == 1 && dummyMode == 3)) f->meter = IAF_METER_MAX; /* lutando, o boneco enche a barra como numa luta */
        if (fz[1 - k].comboT <= 0 && f->st != ST_HIT && !f->down && f->hp < IAF_HP_MAX) f->hp = f->hpShown = IAF_HP_MAX; /* fim do combo: vida cheia */
    }
    if (dummyMode == 3) return CpuInput(1, dt); /* o boneco luta: serve para ver qualquer lutador (e a Iara) jogando */
    return DummyInput();
}
/* caixa do golpe do lutador (mesma conta do acerto em UpdateFighter): 0 = sem golpe, 1 = fora do ativo, 2 = ativo */
static int AtkBox(Fighter *a, Fighter *o, Rectangle *out)
{
    if (a->st != ST_ATK) return 0;
    if (a->atk == AT_GRAB)
    {
        float r = BodyHalf(a) + BodyHalf(o) + IAF_GRAB_RANGE, x1 = a->x + a->face * r;
        *out = (Rectangle){fminf(a->x, x1), a->y - 200, fabsf(x1 - a->x), 200};
        return a->atkT < IAF_GRAB_HOLD ? 2 : 1;
    }
    if (a->atk < AT_LIGHT || a->atk > AT_UPPER) return 0;
    const Atk *d = &ATK[a->ch][a->atk];
    float x0 = a->x + a->face * 10, x1 = a->x + a->face * d->rx;
    *out = (Rectangle){fminf(x0, x1), a->y - d->top, fabsf(x1 - x0), d->h};
    return (a->atkT >= d->st && a->atkT < d->st + d->ac) ? 2 : 1;
}
#define BOX_HURT ((Color){60, 230, 90, 255})
#define BOX_ATK ((Color){255, 60, 60, 255})
#define BOX_BODY ((Color){70, 150, 255, 255})
/* F1 / SELECT: verde = area atingivel (Hurt), vermelho = golpe, azul = corpo (BodyHalf, o empurrao) */
static void DrawBoxes(void)
{
    for (int k = 0; k < 2; k++)
    {
        Fighter *a = &fz[k];
        Rectangle h = Hurt(a);
        DrawRectangleRec(h, Fade(BOX_HURT, 0.14f));
        DrawRectangleLinesEx(h, 2, BOX_HURT);
        float bh = BodyHalf(a);
        DrawRectangle((int)(a->x - bh), (int)a->y - 6, (int)(2 * bh), 6, Fade(BOX_BODY, 0.6f));
        DrawLineEx((Vector2){a->x - bh, a->y - h.height}, (Vector2){a->x - bh, a->y}, 2, BOX_BODY);
        DrawLineEx((Vector2){a->x + bh, a->y - h.height}, (Vector2){a->x + bh, a->y}, 2, BOX_BODY);
        DrawLineEx((Vector2){a->x - 8, a->y}, (Vector2){a->x + 8, a->y}, 2, C_WHITE);
        DrawLineEx((Vector2){a->x, a->y - 8}, (Vector2){a->x, a->y + 2}, 2, C_WHITE);
        Rectangle ab;
        int act = AtkBox(a, &fz[1 - k], &ab);
        if (act)
        {
            DrawRectangleRec(ab, Fade(BOX_ATK, act == 2 ? 0.35f : 0.08f));
            DrawRectangleLinesEx(ab, act == 2 ? 2 : 1, act == 2 ? BOX_ATK : Fade(BOX_ATK, 0.5f));
        }
    }
}
static void DrawBoxLegend(float x, float y)
{
    DrawRectangle((int)x, (int)y + 3, 12, 12, BOX_HURT); Txt("atingível", x + 18, y, 14, C_WHITE);
    DrawRectangle((int)x + 110, (int)y + 3, 12, 12, BOX_ATK); Txt("golpe", x + 128, y, 14, C_WHITE);
    DrawRectangle((int)x + 196, (int)y + 3, 12, 12, BOX_BODY); Txt("corpo", x + 214, y, 14, C_WHITE);
}
static void DrawTrainHud(void)
{
    char b[96];
    Rectangle l = {60, 170, 330, 96}, r = {SCREEN_WIDTH - 390.0f, 170, 330, 96}; /* abaixo do contador de acertos */
    DrawRectangleRounded(l, 0.15f, 6, Fade(C_INK, 0.75f));
    DrawRectangleRoundedLinesEx(l, 0.15f, 6, 1.5f, Fade(C_GREEN, 0.6f));
    Txt("TREINO", l.x + 14, l.y + 8, 20, C_GREEN);
    if (trainLastBlocked) snprintf(b, sizeof b, "ÚLTIMO GOLPE: %.0f (defendido)", trainLast);
    else snprintf(b, sizeof b, "ÚLTIMO GOLPE: %.0f de dano", trainLast);
    Txt(b, l.x + 14, l.y + 38, 16, C_WHITE);
    if (trainComboHits >= 2) snprintf(b, sizeof b, "COMBO: %d acertos, %.0f de dano", trainComboHits, trainComboDmg);
    else snprintf(b, sizeof b, "COMBO: -");
    Txt(b, l.x + 14, l.y + 62, 16, trainComboHits >= 2 ? C_AMBER : C_DIM);
    DrawRectangleRounded(r, 0.15f, 6, Fade(C_INK, 0.75f));
    DrawRectangleRoundedLinesEx(r, 0.15f, 6, 1.5f, Fade(C_GREEN, 0.6f));
    snprintf(b, sizeof b, "BONECO: %s", DUMMY_TXT[dummyMode]);
    Txt(b, r.x + 14, r.y + 8, 18, C_WHITE);
    Txt("F2 / L3: boneco    F3 / R3: posição", r.x + 14, r.y + 36, 14, C_DIM);
    if (showBoxes) DrawBoxLegend(r.x + 14, r.y + 62);
    else Txt("F1 / SELECT: caixas de colisão", r.x + 14, r.y + 62, 14, C_DIM);
    TxtC("COMBO: fraco > fraco > forte, acertando", SCREEN_WIDTH / 2.0f, 664, 15, C_AMBER);
    TxtC("AGARRÃO: fraco + forte juntos, colado", SCREEN_WIDTH / 2.0f, 686, 15, C_AMBER);
}
static void EndRound(int winner)
{
    roundWinner = winner;
    if (winner >= 0) wins[winner]++;
    rsT = 0;
}
static void UpdateFight(GameState *game, float dt)
{
    if (!paused)
    {
        if (PauseP() || IsKeyPressed(KEY_ESCAPE))
        {
            paused = true;
            pauseSel = 0;
            PlaySfx(SFX_OK);
            return;
        }
    }
    else
    {
        if (PauseP() || NavBackP())
        {
            paused = false;
            PlaySfx(SFX_OK);
            return;
        }
        int prevSel = pauseSel;
        if (NavUpP()) pauseSel = (pauseSel + IAF_PAUSE_BTNS - 1) % IAF_PAUSE_BTNS;
        if (NavDownP()) pauseSel = (pauseSel + 1) % IAF_PAUSE_BTNS;

        Vector2 vm = GetVirtualMouse();
        bool mouseClick = false;
        for (int i = 0; i < IAF_PAUSE_BTNS; i++)
        {
            if (CheckCollisionPointRec(vm, IafPauseBtn(i)))
            {
                pauseSel = i;
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) mouseClick = true;
            }
        }
        if (pauseSel != prevSel) PlaySfx(SFX_MOVE);

        bool confirm = (IsKeyPressed(KEY_ENTER) && !AltDown()) || IsKeyPressed(KEY_SPACE) ||
                       IsKeyPressed(KEY_J) || AnyPadPressed(VB_JUMP) || mouseClick;
        if (confirm)
        {
            PlaySfx(SFX_OK);
            if (pauseSel == 0)
            {
                paused = false;
            }
            else if (pauseSel == 1)
            {
                paused = false;
                RestartMatch();
            }
            else if (pauseSel == 2)
            {
                paused = false;
                readyP[0] = readyP[1] = false;
                trainPick = 0;
                soloPick = 0;
                soloReadyT = 0;
                iafScreen = SC_SELECT;
                scT = 0;
            }
            else if (pauseSel == 3)
            {
                paused = false;
                UpdateIafMusic(-1);
                if (game) game->screen = SCREEN_TITLE;
            }
            else if (pauseSel == 4)
            {
                paused = false;
                UpdateIafMusic(-1);
                if (game) game->exitRequested = true;
            }
            return;
        }
        return;
    }
    if (IsKeyPressed(KEY_F1) || AnyPadPressed(VB_SELECT)) showBoxes = !showBoxes; /* caixas de colisao (depuracao) */
    if (shake > 0) shake -= dt;
    rsT += dt;
    IafInput none = {0};
    if (rstate == RS_INTRO)
    {
        SimStep(dt, none, none);
        if (!voxRoundDone) { voxRoundDone = true; PlaySfx(VOX_ROUND); }
        if (rsT >= IAF_INTRO_ROUND && !voxLutemDone) { voxLutemDone = true; PlaySfx(VOX_LUTEM); }
        if (rsT > IAF_INTRO_TOTAL) { rstate = RS_FIGHT; rsT = 0; }
        return;
    }
    if (rstate == RS_FIGHT)
    {
        IafInput i0 = cpu[0] ? CpuInput(0, dt) : HumanInput(0);
        IafInput i1 = trainMode ? TrainStep(dt) : (cpu[1] ? CpuInput(1, dt) : HumanInput(1)); /* treino: boneco */
        SimStep(dt, i0, i1);
        roundTimer -= dt;
        bool k0 = fz[0].st == ST_KO, k1 = fz[1].st == ST_KO;
        if (k0 || k1) { rstate = RS_KO; EndRound(k0 && k1 ? -1 : (k1 ? 0 : 1)); }
        else if (roundTimer <= 0)
        {
            roundTimer = 0;
            rstate = RS_TIMEUP;
            float a = fz[0].hp, b = fz[1].hp;
            EndRound(fabsf(a - b) < 1 ? -1 : (a > b ? 0 : 1));
        }
        return;
    }
    /* fim do round: camera lenta no inicio */
    float slow = rsT < 0.9f ? 0.35f : 1.0f;
    SimStep(dt * slow, none, none);
    if (rsT > 1.4f && roundWinner >= 0)
    {
        Fighter *w = &fz[roundWinner];
        if (w->st != ST_WIN && OnGround(w) && w->st != ST_KO) { SetState(w, ST_WIN); w->crouch = false; w->guard = false; w->shieldOn = false; }
        Fighter *l = &fz[1 - roundWinner];
        if (l->st != ST_LOSE && l->st != ST_KO && OnGround(l) && !l->down) { SetState(l, ST_LOSE); l->crouch = false; l->guard = false; l->shieldOn = false; }
    }
    if (rsT > 3.4f)
    {
        if (wins[0] >= 2 || wins[1] >= 2)
        {
            lastWon = wins[0] >= 2;
            if (versusMode || lastWon) PlaySfx(VOX_WIN);
            resSel = 0;
            iafScreen = (lastWon && ladderPos == 2) ? SC_FINAL : SC_RESULT;
            scT = 0;
        }
        else { roundNo++; StartRound(); }
    }
}

/* ------------------------------------------------------------------ arena e HUD da luta */
#include "iafight_arena.h"

static void DrawFightOverlay(void)
{
    if (rstate == RS_INTRO)
    {
        char b[32];
        bool last = (wins[0] == 1 && wins[1] == 1);
        if (last) snprintf(b, sizeof b, "ROUND FINAL");
        else snprintf(b, sizeof b, "ROUND %d", roundNo);
        if (rsT < IAF_INTRO_ROUND)
        {
            float k = EaseOut(rsT / 0.18f);
            DrawRectangle(0, 300, SCREEN_WIDTH, (int)(90 * k), Fade(C_INK, 0.6f));
            TxtO(b, SCREEN_WIDTH / 2.0f + (1 - k) * 300, 312, 64, C_WHITE, C_INK);
        }
        else
        {
            float k = EaseOut((rsT - IAF_INTRO_ROUND) / 0.15f);
            TxtO("LUTEM!", SCREEN_WIDTH / 2.0f, 296, (int)(64 + 24 * k), C_AMBER, C_INK);
        }
    }
    if (rstate == RS_KO || rstate == RS_TIMEUP)
    {
        const char *s = rstate == RS_KO ? "DESCONECTADO!" : "TEMPO ESGOTADO!";
        if (rsT < 1.8f) TxtO(s, SCREEN_WIDTH / 2.0f, 290, 72, rstate == RS_KO ? C_RED : C_AMBER, C_INK);
        else
        {
            if (roundWinner < 0) TxtO("EMPATE", SCREEN_WIDTH / 2.0f, 300, 56, C_WHITE, C_INK);
            else
            {
                char b[64];
                if (versusMode) snprintf(b, sizeof b, "P%d - %s VENCE O ROUND", roundWinner + 1, NAME[fz[roundWinner].ch]);
                else snprintf(b, sizeof b, "%s VENCE O ROUND", NAME[fz[roundWinner].ch]);
                TxtO(b, SCREEN_WIDTH / 2.0f, 300, 48, CHCOL[fz[roundWinner].ch], C_INK);
                if (fz[roundWinner].hp >= IAF_HP_MAX - 0.5f) TxtO("SEM UM ARRANHÃO!", SCREEN_WIDTH / 2.0f, 360, 28, C_AMBER, C_INK);
            }
        }
    }
    if (paused)
    {
        DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(C_INK, 0.76f));

        Rectangle panel = {370.0f, 102.0f, 540.0f, IAF_PAUSE_PANEL_H};
        DrawRectangleRounded(panel, 0.05f, 10, (Color){10, 15, 30, 248});
        DrawRectangleRoundedLinesEx(panel, 0.05f, 10, 2.0f, C_CYAN);

        float pad = 9.0f, tLen = 20.0f;
        DrawLineEx((Vector2){panel.x + pad, panel.y + pad}, (Vector2){panel.x + pad + tLen, panel.y + pad}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + pad, panel.y + pad}, (Vector2){panel.x + pad, panel.y + pad + tLen}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + panel.width - pad, panel.y + pad}, (Vector2){panel.x + panel.width - pad - tLen, panel.y + pad}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + panel.width - pad, panel.y + pad}, (Vector2){panel.x + panel.width - pad, panel.y + pad + tLen}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + pad, panel.y + panel.height - pad}, (Vector2){panel.x + pad + tLen, panel.y + panel.height - pad}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + pad, panel.y + panel.height - pad}, (Vector2){panel.x + pad, panel.y + panel.height - pad - tLen}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + panel.width - pad, panel.y + panel.height - pad}, (Vector2){panel.x + panel.width - pad - tLen, panel.y + panel.height - pad}, 2.4f, C_AMBER);
        DrawLineEx((Vector2){panel.x + panel.width - pad, panel.y + panel.height - pad}, (Vector2){panel.x + panel.width - pad, panel.y + panel.height - pad - tLen}, 2.4f, C_AMBER);

        TxtO("PAUSA", SCREEN_WIDTH / 2.0f, 126.0f, 40, C_WHITE, C_INK);
        TxtC("Escolha como deseja continuar", SCREEN_WIDTH / 2.0f, 176.0f, 16, C_DIM);
        DrawLine((int)(panel.x + 36), 206, (int)(panel.x + panel.width - 36), 206, Fade(C_CYAN, 0.35f));

        static const char *labels[] = {"CONTINUAR", "RECOMEÇAR", "VOLTAR À SELEÇÃO", "VOLTAR AO MENU INICIAL", "FECHAR O JOGO"};
        const Color cols[] = {C_CYAN, C_GREEN, (Color){150, 120, 255, 255}, C_AMBER, C_RED};
        for (int i = 0; i < IAF_PAUSE_BTNS; i++)
        {
            Rectangle r = IafPauseBtn(i);
            bool on = (pauseSel == i);
            DrawIafCyberCard(r, cols[i], on, 14.0f);
            if (on)
            {
                float nudge = sinf(gt * 7.0f) * 3.0f;
                Txt(">>", r.x + 22.0f + nudge, r.y + r.height * 0.5f - 9.0f, 18, C_AMBER);
                Txt("<", r.x + r.width - 28.0f - nudge, r.y + r.height * 0.5f - 9.0f, 18, cols[i]);
            }
            else
            {
                DrawRectangle((int)(r.x + r.width - 20.0f), (int)(r.y + r.height * 0.5f - 3.0f), 6, 6, Fade(cols[i], 0.42f));
            }
            float cy = r.y + r.height * 0.5f - 10.0f;
            TxtC(labels[i], SCREEN_WIDTH / 2.0f + 1.5f, cy + 1.5f, 20, Fade(C_INK, 0.78f));
            TxtC(labels[i], SCREEN_WIDTH / 2.0f, cy, 20, on ? C_WHITE : Fade(C_WHITE, 0.80f));
        }

        TxtC("W/S, SETAS ou CONTROLE: escolher   ENTER / A: confirmar   ESC / B / START: continuar",
             SCREEN_WIDTH / 2.0f, panel.y + panel.height - 34.0f, 12, C_DIM);
    }
}
static void DrawFight(void)
{
    Camera2D cam = {0};
    cam.zoom = 1;
    if (shake > 0) cam.offset = (Vector2){(Rand01() - 0.5f) * shake * 24, (Rand01() - 0.5f) * shake * 24};
    BeginMode2D(cam);
    DrawStage();
    DrawStageFloor();
    DrawWell();
    /* quem ataca fica na frente */
    int first = (fz[0].st == ST_ATK && fz[1].st != ST_ATK) ? 1 : 0;
    if (fz[0].shieldOn || fz[0].st == ST_BLOCK) first = 1; /* quem defende fica na frente: o escudo aparece */
    else if (fz[1].shieldOn || fz[1].st == ST_BLOCK) first = 0;
    DrawFighter(&fz[first]);
    DrawFighter(&fz[1 - first]);
    DrawCharm(&fz[0]); DrawCharm(&fz[1]);
    DrawStageFront();
    DrawProjectiles();
    DrawBeams();
    DrawCodinhoBoom();
    DrawParts();
    if (showBoxes) DrawBoxes();
    EndMode2D();
    DrawHUD();
    if (trainMode) DrawTrainHud();
    else if (showBoxes) DrawBoxLegend(SCREEN_WIDTH / 2.0f - 130, 686);
    DrawFightOverlay();
}

/* ------------------------------------------------------------------ retratos */
static void DrawCharacterBig(CharId ch, float x, float yFeet, int face, float sc, FState st)
{
    if (ch == CH_ELIRA)
    {
        int f = EliraV2() ? E2Frame(E2_IDLE, (int)(gt * 9) % E2_COUNT[E2_IDLE]) : EAFrame(EA_IDLE, (int)(gt * 9) % EA_COUNT[EA_IDLE]);
        float yo = 0;
        if (st == ST_WIN) f = EliraV2() ? E2Frame(E2_WIN, E2_COUNT[E2_WIN] - 3 + ((int)(gt * 3) % 3)) : EAFrame(EA_WIN, EA_COUNT[EA_WIN] - 3 + ((int)(gt * 3) % 3));
        if (st == ST_KO) f = EliraV2() ? E2Frame(E2_DEFEAT, E2_COUNT[E2_DEFEAT] - 1) : EAFrame(EA_DEFEAT, (int)(gt * 12) % EA_COUNT[EA_DEFEAT]);
        DrawEF(f, x, yFeet + yo, face, sc, g_altPal ? IAF_ELIRA_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_CLAUDINHO && texClaudinho.id)
    { /* escala em passos de 0,5 para o pixel da arte continuar inteiro (cartao 1,5x, VS 2,5x) */
        int f = st == ST_WIN ? CALoop(CA_VICTORY, gt) : (st == ST_KO ? CAFrame(CA_KNOCKDOWN, CA_COUNT[CA_KNOCKDOWN] - 1) : CALoop(CA_IDLE, gt));
        DrawCF(f, x, yFeet, face, fmaxf(1.0f, roundf(CL_SCALE * sc * 0.75f * 2) / 2), g_altPal ? IAF_CLAUDINHO_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_CODINHO && texCodinho.id)
    { /* mesma regra do Claudinho: escala em passos de 0,5 do pixel da arte */
        int f = st == ST_WIN ? XAFrame(XA_VICTORY, XA_COUNT[XA_VICTORY] - 1) : (st == ST_KO ? XAFrame(XA_KO, XA_COUNT[XA_KO] - 1) : XALoop(XA_IDLE, gt, IA_IDLE_DUR));
        DrawXF(f, x, yFeet, face, fmaxf(1.0f, roundf(XC_SCALE * sc * 0.75f * 2) / 2), g_altPal ? IAF_CODINHO_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_IARA && texIara.id)
    { /* filtro POINT: 1x nos paineis, no VS e no resultado (o atlas ja vem grande); 0,5x na previa da arena */
        int f = st == ST_WIN ? IRFrame(IR_WIN, IR_COUNT[IR_WIN] - 1) : (st == ST_KO ? IRFrame(IR_LOSE, IR_COUNT[IR_LOSE] - 1) : IRLoop(IR_IDLE, gt, 8));
        float s = sc * 0.85f / IAF_IARA_ESCALA;
        s = s < 0.75f ? 0.5f : fmaxf(1.0f, roundf(s * 2) / 2);
        DrawIRF(f, x, yFeet, face, s * IR_DRAW, g_altPal ? IAF_IARA_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_AURA && texAura.id)
    { /* mesma regra da Iara: o atlas ja vem na escala da luta; 1x nos paineis, 0,5x na previa da arena */
        int f = st == ST_WIN ? AUFrame(AU_WIN, AU_COUNT[AU_WIN] - 1) : (st == ST_KO ? AUFrame(AU_LOSE, AU_COUNT[AU_LOSE] - 1) : AULoop(AU_IDLE, gt, 8));
        float s = sc * 0.85f;
        s = s < 0.75f ? 0.5f : fmaxf(1.0f, roundf(s * 2) / 2);
        DrawUF(f, x, yFeet, face, s, g_altPal ? IAF_AURA_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_PROF && texProf.id)
    { /* mesma regra: o atlas ja vem na escala da luta; vitoria: a reverencia e segura o ultimo quadro; derrota: desmaiado em pe */
        int f = st == ST_WIN ? DSFrame(DS_WIN, (int)(fmodf(gt, 2.5f) * 8)) : (st == ST_KO ? DSFrame(DS_LOSE, DS_COUNT[DS_LOSE] - 1) : DSLoop(DS_IDLE, gt, 8));
        float s = sc * 0.85f;
        s = s < 0.75f ? 0.5f : fmaxf(1.0f, roundf(s * 2) / 2);
        DrawDF(f, x, yFeet, face, s, g_altPal ? IAF_PROF_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_LIA && texLia.id)
    { /* mesma regra: o atlas ja vem na escala da luta; 1x nos paineis, 0,5x na previa da arena */
        int f = st == ST_WIN ? LILoop(LI_WIN, gt, 8) : (st == ST_KO ? LIFrame(LI_LOSE, LI_COUNT[LI_LOSE] - 1) : LILoop(LI_IDLE, gt, 8));
        float s = sc * 0.85f;
        s = s < 0.75f ? 0.5f : fmaxf(1.0f, roundf(s * 2) / 2);
        DrawLF(f, x, yFeet, face, s, g_altPal ? IAF_LIA_ALT_TINT : WHITE, 0);
        return;
    }
    if (ch == CH_GRAV && texGrav.id)
    { /* mesma regra: escala em passos de 0,5 */
        int f = st == ST_WIN ? AGFrame(AA_VICTORY, AA_COUNT[AA_VICTORY] - 1) : (st == ST_KO ? AGFrame(AA_KO, AA_COUNT[AA_KO] - 1) : AGLoop(AA_IDLE, gt, IA_IDLE_DUR));
        float s2 = fmaxf(1.0f, roundf(AG_SCALE * sc * 0.75f * 2) / 2);
        float hov = st == ST_KO ? 0 : (13 + 4 * sinf(gt * 2.4f)) * s2 / AG_SCALE;
        DrawAF(f, x, yFeet - hov, face, s2, g_altPal ? IAF_GRAV_ALT_TINT : WHITE, 0);
        return;
    }
    Fighter tmp;
    memset(&tmp, 0, sizeof tmp);
    tmp.ch = ch; tmp.st = st; tmp.face = face; tmp.x = x;
    Pose p = PoseFor(&tmp);
    DrawPuppet(ch, x, yFeet, face, sc, p, 0, 0);
}
/* ------------------------------------------------------------------ telas */
static void DrawBackdrop(Color accent)
{
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, (Color){8, 10, 24, 255}, (Color){16, 18, 40, 255});
    for (int i = 0; i < 24; i++)
    {
        float x = fmodf(i * 97.0f + gt * 20, SCREEN_WIDTH + 200) - 100;
        DrawLineEx((Vector2){x, 0}, (Vector2){x - 260, SCREEN_HEIGHT}, 1, Fade(accent, 0.06f));
    }
    for (int j = 0; j < 12; j++) DrawLine(0, j * 64, SCREEN_WIDTH, j * 64, Fade(C_CYAN, 0.03f));
}

/* ------------------------------------------------------------------ selecao de lutador
   Paineis grandes do 1P (esquerda) e do 2P/CPU/BONECO (direita) com o lutador animado em palco sci-fi;
   no centro, a grade 2x4 (os 8 lutadores, incluindo o PROFUNDINHO) e o botao 'ALEATÓRIO' logo abaixo. */
#define SEL_GRID_SLOTS 8
#define SEL_RANDOM 8
static const Color PCOL[2] = {{96, 214, 240, 255}, {230, 80, 84, 255}}; /* cursor/rotulo do 1P e do 2P */
/* recorte completo de cada lutador no 1o quadro da parada (fminf limita ao tamanho real do quadro) */
static const Rectangle THUMB_CUT[CH_N] = {
    {0, 0, 999, 999},                  /* ELIRA: corpo + canhao inteiros */
    {0, 0, 999, 999},                  /* CLAUDINHO: corpo + bracos + pernas inteiros */
    {0, 0, 999, 999},                  /* CODINHO: nuvem + luvas inteiras */
    {0, 0, 999, 999},                  /* GRAVINHO: arco completo sem cortes */
    {0, 0, IR_THUMB_PX, IR_THUMB_PX},  /* IARA: retrato 72x72 pre-escalado */
    {0, 0, 999, 999},                  /* AURA_67: guarda inteira pre-escalada (AU_THUMB) */
    {0, 0, 999, 999},                  /* LIA: guarda inteira pre-escalada (LI_THUMB) */
    {0, 0, 999, 999}                   /* PROFUNDINHO: guarda inteira pre-escalada (DS_THUMB) */
};
static Color LogoMix(Color a, Color b, float t);
static float LogoAdv(const Font *f, int cp, float sc);
static float LogoWidth(const Font *f, const char *s, float sc);
static void LogoPass(const Font *f, const char *s, float x, float y, float px, float ox, float oy,
                     int mode, Color flat, Color top, Color mid, Color bot, float sweep);
static void Tri2(Vector2 a, Vector2 b, Vector2 c, Color col);
static void DrawPadlock(Vector2 c, float s, Color col);

static void DrawThumb(CharId ch, Rectangle dst, bool alt)
{
    Texture2D tex = texElira;
    Rectangle fr;
    Color tint = WHITE;
    if (ch == CH_CLAUDINHO) { const CFrame *e = &CF[CA_FIRST[CA_IDLE]]; tex = texClaudinho; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_CLAUDINHO_ALT_TINT; }
    else if (ch == CH_CODINHO) { const XFrame *e = &XF[XA_FIRST[XA_IDLE]]; tex = texCodinho; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_CODINHO_ALT_TINT; }
    else if (ch == CH_GRAV) { const AFrame *e = &AF[AA_FIRST[AA_IDLE] + 3]; tex = texGrav; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_GRAV_ALT_TINT; }
    else if (ch == CH_IARA) { const IFrame *e = &IRF[IR_FIRST[IR_THUMB]]; tex = texIara; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_IARA_ALT_TINT; }
    else if (ch == CH_AURA) { const UFrame *e = &AUF[AU_FIRST[AU_THUMB]]; tex = texAura; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_AURA_ALT_TINT; }
    else if (ch == CH_LIA) { const LFrame *e = &LIF[LI_FIRST[LI_THUMB]]; tex = texLia; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_LIA_ALT_TINT; }
    else if (ch == CH_PROF) { const DFrame *e = &DSF[DS_FIRST[DS_THUMB]]; tex = texProf; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_PROF_ALT_TINT; }
    else { const EFrame *e = &EF[EAFrame(EA_IDLE, 0)]; fr = (Rectangle){e->x, e->y, e->w, e->h}; if (alt) tint = IAF_ELIRA_ALT_TINT; }
    if (!tex.id)
    { /* sem o atlas: o boneco desenhado, pequeno */
        g_altPal = alt;
        DrawCharacterBig(ch, dst.x + dst.width / 2, dst.y + dst.height - 4, 1, 0.4f, ST_IDLE);
        g_altPal = false;
        return;
    }
    Rectangle c = THUMB_CUT[ch];
    Rectangle src = {fr.x + c.x, fr.y + c.y, fminf(c.width, fr.width - c.x), fminf(c.height, fr.height - c.y)};
    float k = fminf(dst.width / src.width, dst.height / src.height);
    float w = roundf(src.width * k), h = roundf(src.height * k);
    if (ch == CH_GRAV) src.width = -src.width; /* orientacao padrao (vermelho->amarelo->verde) */
    DrawTexturePro(tex, src, (Rectangle){roundf(dst.x + (dst.width - w) / 2), roundf(dst.y + (dst.height - h) / 2), w, h}, (Vector2){0, 0}, 0, tint);
}
/* ordem padrao do arcade para quem escolhe 'ch' */
static void LadderFor(int ch, int out[3])
{
    int n = 0;
    if (ch == CH_ELIRA) { out[0] = CH_CLAUDINHO; out[1] = CH_CODINHO; out[2] = CH_GRAV; return; }
    if (ch == CH_IARA) { out[0] = CH_CLAUDINHO; out[1] = CH_CODINHO; out[2] = CH_ELIRA; return; }
    if (ch == CH_AURA) { out[0] = CH_GRAV; out[1] = CH_IARA; out[2] = CH_ELIRA; return; }
    if (ch == CH_LIA) { out[0] = CH_CODINHO; out[1] = CH_AURA; out[2] = CH_ELIRA; return; }
    if (ch == CH_PROF) { out[0] = CH_GRAV; out[1] = CH_CLAUDINHO; out[2] = CH_ELIRA; return; }
    for (int c = CH_CLAUDINHO; c <= CH_GRAV; c++)
        if (c != ch) out[n++] = c;
    out[2] = CH_ELIRA;
}
/* monta a escada do arcade respeitando o 1o oponente escolhido/sorteado para a CPU */
static void BuildLadderWithFirst(int p1, int firstOp)
{
    int def[3];
    LadderFor(p1, def);
    ladder[0] = firstOp;
    int pick1 = -1, pick2 = def[2];
    if (pick2 == firstOp) pick2 = (def[1] != firstOp) ? def[1] : def[0];
    for (int i = 0; i < 3; i++)
    {
        if (def[i] != firstOp && def[i] != pick2) { pick1 = def[i]; break; }
    }
    if (pick1 < 0)
    {
        for (int c = 0; c < CH_N; c++)
            if (c != p1 && c != firstOp && c != pick2) { pick1 = c; break; }
    }
    if (pick1 < 0) pick1 = firstOp;
    ladder[1] = pick1;
    ladder[2] = pick2;
    ladderPos = 0;
}
/* grade 2 colunas x 4 linhas (8 lutadores) + slot 'ALEATÓRIO' logo abaixo.
   Ordem visual na grade (PROFUNDINHO no 5o quadrado, logo apos os 4 principais e antes das 3 convidadas COLAB):
   [0] ELIRA        [1] CLAUDINHO
   [2] CODINHO        [3] GRAVINHO
   [4] PROFUNDINHO     [5] IARA (COLAB)
   [6] AURA_67      [7] LIA  (COLAB) */
static const int SLOT_CHAR[SEL_GRID_SLOTS] = {
    CH_ELIRA, CH_CLAUDINHO,
    CH_CODINHO, CH_GRAV,
    CH_PROF,  CH_IARA,
    CH_AURA,  CH_LIA
};
static int CharToSlot(int ch)
{
    if (ch == SEL_RANDOM) return SEL_RANDOM;
    for (int s = 0; s < SEL_GRID_SLOTS; s++)
        if (SLOT_CHAR[s] == ch) return s;
    return 0;
}
static Rectangle GridCell(int i)
{
    const float cs = 100.0f, gap = 10.0f;
    float x0 = SCREEN_WIDTH / 2.0f - cs - gap * 0.5f;
    float y0 = 114.0f;
    return (Rectangle){x0 + (i % 2) * (cs + gap), y0 + (i / 2) * (cs + gap), cs, cs};
}
static Rectangle RandomSlotRect(void)
{
    const float cs = 100.0f, gap = 10.0f;
    float x0 = SCREEN_WIDTH / 2.0f - cs - gap * 0.5f;
    return (Rectangle){x0, 564.0f, cs * 2.0f + gap, 60.0f};
}
static Rectangle SlotRect(int ch)
{
    return (ch == SEL_RANDOM) ? RandomSlotRect() : GridCell(CharToSlot(ch));
}
/* navegacao 2x4 pela ordem visual dos slots (SLOT_CHAR) e pelo botao ALEATÓRIO (SEL_RANDOM) */
static int SelMove(int c, int dx, int dy)
{
    int total = SEL_GRID_SLOTS + 1;
    int curSlot = (c == SEL_RANDOM) ? SEL_GRID_SLOTS : CharToSlot(c);
    if (dx)
    {
        int nx = (curSlot + (dx > 0 ? 1 : -1) + total) % total;
        return nx == SEL_GRID_SLOTS ? SEL_RANDOM : SLOT_CHAR[nx];
    }
    if (!dy) return curSlot == SEL_GRID_SLOTS ? SEL_RANDOM : SLOT_CHAR[curSlot];
    if (c == SEL_RANDOM) return dy > 0 ? SLOT_CHAR[0] : SLOT_CHAR[SEL_GRID_SLOTS - 1];
    int col = curSlot % 2, row = curSlot / 2;
    if (dy > 0)
    {
        int next = (row + 1) * 2 + col;
        return next < SEL_GRID_SLOTS ? SLOT_CHAR[next] : SEL_RANDOM;
    }
    return row > 0 ? SLOT_CHAR[(row - 1) * 2 + col] : SEL_RANDOM;
}

/* Titulo 'SELECIONE SEU LUTADOR' no mesmo estilo de fogo de DrawIafTitleLogo */
static void DrawIafSelectLogo(void)
{
    const float cx = SCREEN_WIDTH / 2.0f;
    const float px = 64.0f, ty = 18.0f;
    Font f = GetGameFont(px);
    float sc = px / (float)f.baseSize;
    const char *part0 = "SELECIONE SEU";
    const char *part1 = "LUTADOR";
    float w0 = LogoWidth(&f, part0, sc), wSp = LogoAdv(&f, ' ', sc), w1 = LogoWidth(&f, part1, sc);
    float total = w0 + wSp + w1;
    float x0 = cx - total / 2.0f;
    float x1 = x0 + w0 + wSp;
    float pulse = 0.5f + 0.5f * sinf(gt * 3.0f);

    /* aura quente + faixas diagonais de velocidade atras do titulo */
    for (int k = 3; k >= 1; k--)
        DrawEllipse((int)cx, 52, 460 + k * 34, 28 + k * 8, Fade((Color){255, 90, 22, 255}, 0.042f + 0.014f * pulse));
    Vector2 s1a = {cx - 500, 82}, s1b = {cx + 460, 22}, s1c = {cx + 515, 22}, s1d = {cx - 445, 82};
    Tri2(s1a, s1b, s1c, Fade((Color){210, 28, 32, 255}, 0.34f));
    Tri2(s1a, s1c, s1d, Fade((Color){210, 28, 32, 255}, 0.34f));
    DrawLineEx((Vector2){cx - 520, 90}, (Vector2){cx + 520, 28}, 2.0f, Fade(C_AMBER, 0.44f));
    DrawLineEx((Vector2){cx - 460, 96}, (Vector2){cx + 535, 44}, 1.3f, Fade((Color){255, 65, 30, 255}, 0.48f));

    /* chamas animadas em 3 camadas subindo por tras do titulo */
    for (int fl = 0; fl < 20; fl++)
    {
        float u = (fl + 0.5f) / 20.0f;
        float fx = x0 - 14.0f + u * (total + 28.0f);
        float wv1 = sinf(gt * (5.2f + (fl % 4) * 1.1f) + fl * 1.7f);
        float wv2 = cosf(gt * (7.4f + (fl % 3) * 1.3f) + fl * 2.3f);
        float edge = 1.0f - fabsf(u - 0.5f) * 0.65f;
        float fh = (34.0f + 18.0f * (0.5f + 0.5f * wv1)) * edge;
        float fw = (17.0f + 6.5f * (0.5f + 0.5f * wv2));
        float baseY = ty + 62.0f;
        float sway = wv2 * 8.0f;

        Tri2((Vector2){fx - fw, baseY}, (Vector2){fx + fw, baseY},
             (Vector2){fx + sway, baseY - fh - 20.0f}, Fade((Color){230, 32, 18, 255}, 0.36f));
        Tri2((Vector2){fx - fw * 0.68f, baseY}, (Vector2){fx + fw * 0.68f, baseY},
             (Vector2){fx + sway * 0.75f, baseY - fh * 0.78f - 12.0f}, Fade((Color){255, 128, 24, 255}, 0.42f));
        Tri2((Vector2){fx - fw * 0.36f, baseY}, (Vector2){fx + fw * 0.36f, baseY},
             (Vector2){fx + sway * 0.45f, baseY - fh * 0.50f - 5.0f}, Fade((Color){255, 232, 110, 255}, 0.45f));
    }

    const char *segS[2] = {part0, part1};
    float segX[2] = {x0, x1};
    Color vinho = {110, 14, 28, 255}, vinhoDk = {64, 8, 20, 255};

    /* contorno C_INK ao redor da base e da extrusao */
    for (int q = 0; q < 2; q++)
    {
        for (int a = 0; a < 8; a++)
        {
            float ang = a * 0.7853982f;
            float ox = cosf(ang) * 3.0f, oy = sinf(ang) * 3.0f;
            LogoPass(&f, segS[q], segX[q], ty, px, ox, oy, 0, C_INK, C_INK, C_INK, C_INK, 0);
            LogoPass(&f, segS[q], segX[q], ty, px, ox + 7.8f, oy + 10.2f, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
        for (int a = 0; a < 4; a++)
        {
            float ang = a * 1.5707963f;
            LogoPass(&f, segS[q], segX[q], ty, px, 3.9f + cosf(ang) * 3.0f, 5.1f + sinf(ang) * 3.0f, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
    }
    /* extrusao 3D em vinho */
    for (int q = 0; q < 2; q++)
        for (int k = 6; k >= 1; k--)
            LogoPass(&f, segS[q], segX[q], ty, px, k * 1.25f, k * 1.65f, 0, k > 3 ? vinhoDk : vinho, vinho, vinho, vinho, 0);

    /* preenchimento: 'SELECIONE SEU' ouro -> laranja -> fogo, 'LUTADOR' vermelho incandescente -> carmesim */
    float sweep = fmodf(gt * 340.0f, total + 480.0f) + x0 - 240.0f;
    LogoPass(&f, part0, x0, ty, px, 0, 0, 1, C_WHITE, (Color){255, 232, 70, 255}, (Color){255, 140, 30, 255}, (Color){226, 44, 30, 255}, sweep);
    LogoPass(&f, part1, x1, ty, px, 0, 0, 1, C_WHITE, (Color){255, 128, 86, 255}, (Color){238, 38, 34, 255}, (Color){155, 12, 22, 255}, sweep);

    /* brasas incandescentes subindo ao redor do titulo */
    for (int s = 0; s < 20; s++)
    {
        float spd = 0.36f + (s % 5) * 0.09f;
        float ph = fmodf(gt * spd + s * 0.217f, 1.0f);
        float baseX = x0 - 24.0f + fmodf(s * 97.3f, total + 48.0f);
        float drift = sinf(gt * (2.6f + (s % 4) * 0.7f) + s * 1.9f) * (8.0f + (s % 3) * 4.0f);
        float ex = baseX + drift + ph * 12.0f;
        float ey = (ty + 62.0f) - ph * 68.0f;
        float fade = sinf(ph * 3.14159f);
        if (fade < 0.05f) continue;
        float sz = (1.8f + (s % 3) * 0.85f) * (0.6f + 0.5f * fade);
        Color ember = (s % 3 == 0) ? (Color){255, 238, 120, 255}
                    : ((s % 3 == 1) ? (Color){255, 130, 32, 255}
                                    : (Color){245, 52, 26, 255});
        DrawLineEx((Vector2){ex - 3.0f, ey + 6.0f + sz}, (Vector2){ex, ey}, sz * 0.7f, Fade(ember, fade * 0.40f));
        DrawCircleV((Vector2){ex, ey}, sz * 1.6f, Fade((Color){255, 90, 20, 255}, fade * 0.26f));
        DrawRectanglePro((Rectangle){ex, ey, sz * 1.5f, sz * 1.0f}, (Vector2){sz * 0.75f, sz * 0.5f}, -28.0f, Fade(ember, fade * 0.95f));
    }
}

/* escala do lutador no painel: ~1,15x o tamanho da luta, com o pixel da arte inteiro */
static const float PANEL_SC[CH_N] = {1.15f, 1.45f, 1.68f, 1.45f, 1.42f, 1.42f, 1.15f, 1.15f};
/* palco sci-fi de preview do lutador selecionado (1P a esquerda, 2P/CPU/BONECO a direita) */
static void DrawSelPanel(int side, int ch, const char *tag, Color tagCol, bool alt, bool ready)
{
    Rectangle r = {side == 0 ? 28.0f : SCREEN_WIDTH - 28.0f - 460.0f, 114.0f, 460.0f, 540.0f};
    bool isRand = (ch < 0 || ch >= CH_N);
    Color c = isRand ? C_AMBER : (alt ? AltCol(CHCOL[ch]) : CHCOL[ch]);
    float pulse = 0.70f + 0.30f * sinf(gt * 3.4f);
    int bx = (int)r.x, by = (int)r.y, bw = (int)r.width, bh = (int)r.height;

    /* 1. Aura externa (quando pronto) ou sombra profunda */
    if (ready)
    {
        Rectangle glowOuter = {r.x - 8, r.y - 6, r.width + 16, r.height + 12};
        DrawRectangleRounded(glowOuter, 0.06f, 8, Fade(tagCol, 0.18f + 0.08f * sinf(gt * 5.0f)));
    }
    else
    {
        Rectangle shadowRec = {r.x + 5, r.y + 6, r.width, r.height};
        DrawRectangleRounded(shadowRec, 0.05f, 8, Fade(C_INK, 0.65f));
    }

    /* 2. Base escura cyberpunk + gradientes de palco e holofote superior */
    DrawRectangleRounded(r, 0.05f, 8, (Color){9, 13, 26, 248});
    DrawRectangleGradientV(bx + 4, by + 4, bw - 8, bh / 3, Fade(tagCol, 0.12f), Fade(tagCol, 0.0f));
    DrawRectangleGradientV(bx + 4, by + bh / 3, bw - 8, (bh * 2) / 3 - 4, Fade(c, 0.0f), Fade(c, 0.34f));

    /* Cone de holofote suave vindo do topo ate o pedestal */
    float cx = r.x + r.width * 0.5f;
    float fy = r.y + r.height - 46.0f;
    Tri2((Vector2){cx - 55.0f, r.y + 84.0f}, (Vector2){cx + 55.0f, r.y + 84.0f},
         (Vector2){cx - 165.0f, fy}, Fade(c, 0.055f));
    Tri2((Vector2){cx + 55.0f, r.y + 84.0f}, (Vector2){cx + 165.0f, fy},
         (Vector2){cx - 165.0f, fy}, Fade(c, 0.055f));

    /* Feixes diagonais de energia e aneis tecnologicos atras do personagem */
    for (int l = 0; l < 4; l++)
    {
        float ly0 = r.y + 135.0f + l * 82.0f;
        float ly1 = ly0 - 54.0f;
        float xA = side == 0 ? (r.x + 14.0f) : (r.x + r.width - 14.0f);
        float xB = side == 0 ? (r.x + r.width - 14.0f) : (r.x + 14.0f);
        DrawLineEx((Vector2){xA, ly0}, (Vector2){xB, ly1}, 1.4f, Fade(c, 0.10f + (l % 2) * 0.05f));
    }
    DrawRing((Vector2){cx, r.y + 305.0f}, 108.0f, 111.0f, gt * 18.0f * (side == 0 ? 1 : -1),
             gt * 18.0f * (side == 0 ? 1 : -1) + 250.0f, 36, Fade(c, 0.14f));
    DrawRing((Vector2){cx, r.y + 305.0f}, 82.0f, 84.0f, -gt * 24.0f * (side == 0 ? 1 : -1),
             -gt * 24.0f * (side == 0 ? 1 : -1) + 200.0f, 32, Fade(tagCol, 0.12f));

    /* 3. Barra lateral luminosa externa (esquerda no 1P, direita no 2P/CPU) */
    int stripeX = (side == 0) ? (bx + 4) : (bx + bw - 11);
    DrawRectangle(stripeX - 2, by + 10, 11, bh - 20, Fade(tagCol, 0.25f));
    DrawRectangle(stripeX, by + 10, 7, bh - 20, ready ? C_WHITE : tagCol);

    /* 4. Cabecalho estilizado do palco: badge 1P/2P/CPU/BONECO + nome do lutador */
    Rectangle hdr = {r.x + 14.0f, r.y + 12.0f, r.width - 28.0f, 76.0f};
    DrawRectangleRounded(hdr, 0.14f, 6, Fade((Color){6, 9, 20, 255}, 0.78f));
    DrawRectangleGradientH((int)hdr.x + 2, (int)hdr.y + 2, (int)hdr.width - 4, (int)hdr.height - 4,
                           side == 0 ? Fade(tagCol, 0.24f) : Fade(c, 0.08f),
                           side == 0 ? Fade(c, 0.08f) : Fade(tagCol, 0.24f));
    DrawLine((int)hdr.x + 10, (int)(hdr.y + hdr.height - 2), (int)(hdr.x + hdr.width - 10),
             (int)(hdr.y + hdr.height - 2), Fade(c, 0.55f));

    /* Badge da tag (1P / 2P / CPU / BONECO) */
    float tagW = fmaxf(72.0f, TxtW(tag, 24) + 26.0f);
    Rectangle tagBox = {side == 0 ? (hdr.x + 12.0f) : (hdr.x + hdr.width - 12.0f - tagW), hdr.y + 10.0f, tagW, 30.0f};
    DrawRectangleRounded(tagBox, 0.25f, 6, tagCol);
    DrawRectangleRoundedLinesEx(tagBox, 0.25f, 6, 1.8f, C_WHITE);
    TxtC(tag, tagBox.x + tagBox.width * 0.5f, tagBox.y + 3.0f, 24, C_INK);

    /* Nome do lutador com sombra + halo luminoso */
    const char *dispName = isRand ? "ALEATÓRIO" : NAME[ch];
    float nameSize = 34.0f;
    float nw = TxtW(dispName, (int)nameSize);
    float nameCX = side == 0 ? (tagBox.x + tagBox.width + 16.0f + nw * 0.5f)
                             : (tagBox.x - 16.0f - nw * 0.5f);
    TxtC(dispName, nameCX + 2, hdr.y + 10.0f, (int)nameSize, C_INK);
    TxtC(dispName, nameCX - 1, hdr.y + 8.0f, (int)nameSize, Fade(c, 0.45f));
    TxtC(dispName, nameCX + 1, hdr.y + 8.0f, (int)nameSize, Fade(c, 0.45f));
    TxtO(dispName, nameCX, hdr.y + 8.0f, (int)nameSize, C_WHITE, C_INK);

    /* Sub-linha do cabecalho: titulo do especial / paleta alternativa / sorteio */
    const char *subInfo = isRand ? "SORTEIO AUTOMÁTICO DE LUTADOR" : (alt ? "PALETA ALTERNATIVA  //  ESPELHO" : SPNAME[ch]);
    (void)SPDESC;
    float subW = TxtW(subInfo, 13);
    float subX = side == 0 ? (hdr.x + 14.0f) : (hdr.x + hdr.width - 14.0f - subW);
    Txt(subInfo, subX, hdr.y + 50.0f, 13, (alt || isRand) ? C_AMBER : Fade(c, 0.92f));

    /* 5. Plataforma / Pedestal Holografico Luminoso sob os pes */
    DrawEllipse((int)cx, (int)fy + 5, 162, 22, Fade(C_INK, 0.70f));
    DrawEllipse((int)cx, (int)fy + 2, 148, 17, Fade(c, 0.22f + 0.08f * pulse));
    DrawEllipseLines((int)cx, (int)fy + 2, 152, 18, Fade(c, 0.85f));
    DrawEllipseLines((int)cx, (int)fy + 2, 122, 13, Fade(tagCol, 0.65f));
    DrawEllipse((int)cx, (int)fy + 1, 88, 8, Fade(C_WHITE, 0.14f * pulse));
    /* Marcadores tecnologicos na borda do pedestal */
    for (int m = -2; m <= 2; m++)
    {
        float mx = cx + m * 46.0f;
        DrawLineEx((Vector2){mx - 6, fy + 16}, (Vector2){mx + 6, fy + 16}, 2.5f, Fade(c, 0.80f));
    }

    /* 6. Personagem animado em destaque no palco (ou holograma '?' no modo aleatorio) */
    if (isRand)
    {
        float bob = sinf(gt * 3.2f) * 8.0f;
        Vector2 hc = {cx, r.y + 305.0f + bob};
        DrawCircleV(hc, 66.0f, Fade(C_AMBER, 0.08f + 0.04f * pulse));
        DrawRing(hc, 60.0f, 63.0f, gt * 42.0f, gt * 42.0f + 130.0f, 24, Fade(C_AMBER, 0.60f));
        DrawRing(hc, 60.0f, 63.0f, gt * 42.0f + 180.0f, gt * 42.0f + 310.0f, 24, Fade(C_CYAN, 0.60f));
        TxtO("?", hc.x, hc.y - 62.0f, 124, ColorLerp(C_AMBER, C_WHITE, 0.35f * pulse), C_INK);
    }
    else
    {
        g_altPal = alt;
        DrawCharacterBig((CharId)ch, cx, fy, side == 0 ? 1 : -1, PANEL_SC[ch], ST_IDLE);
        g_altPal = false;
    }

    /* 7. Moldura externa, trilhos de telemetria e cantoneiras sci-fi nos 4 cantos */
    DrawRectangleRoundedLinesEx(r, 0.05f, 8, ready ? 3.2f : 2.0f,
                                ready ? tagCol : Fade(c, 0.65f * pulse + 0.20f));
    DrawLine(bx + 26, by + 4, bx + bw - 26, by + 4, Fade(c, 0.45f));
    DrawLine(bx + 26, by + bh - 5, bx + bw - 26, by + bh - 5, Fade(c, 0.45f));

    float tick = 20.0f, pad = 2.0f, th = ready ? 3.0f : 2.4f;
    Color tc = ready ? C_AMBER : tagCol;
    DrawLineEx((Vector2){r.x + pad, r.y + pad}, (Vector2){r.x + pad + tick, r.y + pad}, th, tc);
    DrawLineEx((Vector2){r.x + pad, r.y + pad}, (Vector2){r.x + pad, r.y + pad + tick}, th, tc);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + pad}, (Vector2){r.x + r.width - pad - tick, r.y + pad}, th, tc);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + pad}, (Vector2){r.x + r.width - pad, r.y + pad + tick}, th, tc);
    DrawLineEx((Vector2){r.x + pad, r.y + r.height - pad}, (Vector2){r.x + pad + tick, r.y + r.height - pad}, th, tc);
    DrawLineEx((Vector2){r.x + pad, r.y + r.height - pad}, (Vector2){r.x + pad, r.y + r.height - pad - tick}, th, tc);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + r.height - pad}, (Vector2){r.x + r.width - pad - tick, r.y + r.height - pad}, th, tc);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + r.height - pad}, (Vector2){r.x + r.width - pad, r.y + r.height - pad - tick}, th, tc);

    /* 8. Faixa estilizada de PRONTO */
    if (ready)
    {
        Rectangle rb = {r.x + 28.0f, r.y + r.height - 40.0f, r.width - 56.0f, 30.0f};
        DrawRectangleRounded(rb, 0.25f, 6, (Color){10, 16, 30, 245});
        DrawRectangleGradientH((int)rb.x + 2, (int)rb.y + 2, (int)rb.width - 4, (int)rb.height - 4,
                               Fade(tagCol, 0.40f), Fade(C_AMBER, 0.35f));
        DrawRectangleRoundedLinesEx(rb, 0.25f, 6, 2.0f, C_AMBER);
        TxtO(">>  PRONTO!  <<", rb.x + rb.width * 0.5f, rb.y + 4.0f, 20, C_WHITE, C_INK);
    }
}

static void DrawSelectGridSlot(int slotIdx, bool on)
{
    Rectangle g = GridCell(slotIdx);
    int ch = (slotIdx >= 0 && slotIdx < SEL_GRID_SLOTS) ? SLOT_CHAR[slotIdx] : -1;
    bool locked = (ch < 0 || ch >= CH_N);
    float pulse = 0.72f + 0.28f * sinf(gt * 3.5f);
    int gx = (int)g.x, gy = (int)g.y, gw = (int)g.width, gh = (int)g.height;

    /* Sombra projetada */
    DrawRectangleRounded((Rectangle){g.x + 3, g.y + 4, g.width, g.height}, 0.10f, 6, Fade(C_INK, 0.60f));

    if (locked)
    {
        /* Slot bloqueado (se a grade tiver mais quadros que lutadores): fundo escuro, trama diagonal sutil, cadeado e 'EM BREVE' */
        DrawRectangleRounded(g, 0.10f, 6, (Color){10, 13, 24, 245});
        for (int k = 10; k < gw + gh; k += 14)
        {
            float xA = g.x + fmaxf(4.0f, (float)(k - gh + 4));
            float yA = g.y + fminf((float)(gh - 4), (float)k);
            float xB = g.x + fminf((float)(gw - 4), (float)k);
            float yB = g.y + fmaxf(4.0f, (float)(k - gw + 4));
            DrawLineEx((Vector2){xA, yA}, (Vector2){xB, yB}, 1.0f, Fade(C_DIM, 0.08f));
        }
        DrawRectangleRoundedLinesEx(g, 0.10f, 6, 1.5f, Fade(C_DIM, 0.28f));

        /* Cantoneiras discretas */
        float tk = 8.0f, pd = 2.0f;
        Color lc = Fade(C_DIM, 0.45f);
        DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd + tk, g.y + pd}, 1.8f, lc);
        DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd, g.y + pd + tk}, 1.8f, lc);
        DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd - tk, g.y + g.height - pd}, 1.8f, lc);
        DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd, g.y + g.height - pd - tk}, 1.8f, lc);

        DrawPadlock((Vector2){g.x + g.width * 0.5f, g.y + g.height * 0.44f}, 30.0f, Fade(C_DIM, 0.55f));
        TxtC("EM BREVE", g.x + g.width * 0.5f, g.y + g.height - 22.0f, 12, Fade(C_DIM, 0.65f));
        return;
    }

    Color c = CHCOL[ch];
    DrawRectangleRounded(g, 0.10f, 6, (Color){14, 19, 38, 248});
    DrawRectangleGradientV(gx + 2, gy + 2, gw - 4, gh - 4,
                           Fade(c, on ? 0.16f : 0.05f), Fade(c, on ? 0.44f : 0.20f));
    /* Reflexo especular no topo do quadrado */
    DrawRectangle(gx + 5, gy + 3, gw - 10, 14, Fade(C_WHITE, on ? 0.07f : 0.025f));

    /* Retrato bem enquadrado com respiro acima da faixa do nome */
    DrawThumb((CharId)ch, (Rectangle){g.x + 6.0f, g.y + 5.0f, g.width - 12.0f, g.height - 27.0f}, false);

    /* Faixa inferior com o nome curto do lutador */
    DrawRectangle(gx + 2, gy + gh - 20, gw - 4, 18, Fade((Color){6, 9, 18, 255}, 0.82f));
    const char *shortName = NAME[ch];
    int namePx = 13; /* nome longo (ex.: PROFUNDINHO) encolhe ate caber na faixa */
    while (namePx > 9 && TxtW(shortName, namePx) > g.width - 8.0f) namePx--;
    TxtC(shortName, g.x + g.width * 0.5f, g.y + g.height - 18.0f + (13 - namePx) * 0.5f, namePx, on ? C_WHITE : Fade(c, 0.90f));

    /* Moldura e cantoneiras sci-fi nos 4 cantos */
    DrawRectangleRoundedLinesEx(g, 0.10f, 6, on ? 2.4f : 1.6f, on ? C_WHITE : Fade(c, 0.55f * pulse + 0.15f));
    float tk = on ? 12.0f : 8.0f, pd = 2.0f, th = on ? 2.4f : 1.8f;
    Color tc = on ? C_AMBER : c;
    DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd + tk, g.y + pd}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd, g.y + pd + tk}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + pd}, (Vector2){g.x + g.width - pd - tk, g.y + pd}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + pd}, (Vector2){g.x + g.width - pd, g.y + pd + tk}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + g.height - pd}, (Vector2){g.x + pd + tk, g.y + g.height - pd}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + g.height - pd}, (Vector2){g.x + pd, g.y + g.height - pd - tk}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd - tk, g.y + g.height - pd}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd, g.y + g.height - pd - tk}, th, tc);

    /* Etiqueta chanfrada estilizada COLAB no canto superior esquerdo das convidadas (sem cobrir o rosto) */
    if (ch == CH_IARA || ch == CH_AURA || ch == CH_LIA)
    {
        float bx = g.x + 2.0f, by = g.y + 2.0f;
        float bw = 46.0f, bh = 14.0f, cut = 7.0f;
        Color bg0 = {140, 28, 72, 245};
        Color bg1 = {215, 58, 108, 245};
        Quad((Vector2){bx, by}, (Vector2){bx + bw, by},
             (Vector2){bx + bw - cut, by + bh}, (Vector2){bx, by + bh}, bg0);
        Tri2((Vector2){bx + bw * 0.45f, by}, (Vector2){bx + bw, by},
             (Vector2){bx + bw - cut, by + bh}, Fade(bg1, 0.70f));
        DrawLineEx((Vector2){bx, by + bh}, (Vector2){bx + bw - cut, by + bh}, 1.4f, C_AMBER);
        DrawLineEx((Vector2){bx + bw - cut, by + bh}, (Vector2){bx + bw, by}, 1.4f, C_AMBER);
        Txt("COLAB", bx + 5.0f, by + 2.5f, 9, C_INK);
        Txt("COLAB", bx + 4.0f, by + 2.0f, 9, C_WHITE);
    }
}

/* Botao dedicado de escolha aleatoria logo abaixo da grade 2x4 (sem substituir o 'EM BREVE') */
static void DrawRandomSlot(bool on)
{
    Rectangle g = RandomSlotRect();
    float pulse = 0.72f + 0.28f * sinf(gt * 3.5f);
    int gx = (int)g.x, gy = (int)g.y, gw = (int)g.width, gh = (int)g.height;

    DrawRectangleRounded((Rectangle){g.x + 3, g.y + 4, g.width, g.height}, 0.14f, 6, Fade(C_INK, 0.60f));
    DrawRectangleRounded(g, 0.14f, 6, (Color){14, 19, 38, 248});
    DrawRectangleGradientH(gx + 2, gy + 2, gw - 4, gh - 4,
                           Fade(C_AMBER, on ? 0.30f : 0.11f), Fade(C_CYAN, on ? 0.28f : 0.10f));
    DrawRectangle(gx + 5, gy + 3, gw - 10, 14, Fade(C_WHITE, on ? 0.08f : 0.03f));

    Vector2 rc = {g.x + 34.0f, g.y + g.height * 0.5f};
    DrawRing(rc, 20.0f, 22.0f, gt * 40.0f, gt * 40.0f + 220.0f, 22, Fade(C_CYAN, on ? 0.85f : 0.48f));
    DrawRing(rc, 15.0f, 16.6f, -gt * 50.0f, -gt * 50.0f + 190.0f, 18, Fade(C_AMBER, on ? 0.90f : 0.52f));
    TxtO("?", rc.x, rc.y - 16.0f, 32, on ? C_WHITE : ColorLerp(C_AMBER, C_WHITE, 0.25f * pulse), C_INK);

    Txt("ALEATÓRIO", g.x + 66.0f, g.y + 11.0f, 20, on ? C_WHITE : C_AMBER);
    Txt("SORTEAR LUTADOR", g.x + 66.0f, g.y + 36.0f, 11, on ? C_CYAN : C_DIM);

    DrawRectangleRoundedLinesEx(g, 0.14f, 6, on ? 2.4f : 1.6f, on ? C_WHITE : Fade(C_AMBER, 0.55f * pulse + 0.18f));
    float tk = on ? 12.0f : 8.0f, pd = 2.0f, th = on ? 2.4f : 1.8f;
    Color tc = on ? C_CYAN : C_AMBER;
    DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd + tk, g.y + pd}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + pd}, (Vector2){g.x + pd, g.y + pd + tk}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + pd}, (Vector2){g.x + g.width - pd - tk, g.y + pd}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + pd}, (Vector2){g.x + g.width - pd, g.y + pd + tk}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + g.height - pd}, (Vector2){g.x + pd + tk, g.y + g.height - pd}, th, tc);
    DrawLineEx((Vector2){g.x + pd, g.y + g.height - pd}, (Vector2){g.x + pd, g.y + g.height - pd - tk}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd - tk, g.y + g.height - pd}, th, tc);
    DrawLineEx((Vector2){g.x + g.width - pd, g.y + g.height - pd}, (Vector2){g.x + g.width - pd, g.y + g.height - pd - tk}, th, tc);
}

static void DrawSelectScreen(bool vs)
{
    bool tr = !vs && trainMode;
    int p2Step = tr ? trainPick : soloPick;
    int defLad[3] = {CH_CLAUDINHO, CH_CODINHO, CH_ELIRA};
    if (!vs && !tr && p2Step == 0 && sel >= 0 && sel < CH_N) LadderFor(sel, defLad);

    int cur[2];
    bool ready0 = false, ready1 = false;
    if (vs)
    {
        cur[0] = selP[0];
        cur[1] = selP[1];
        ready0 = readyP[0];
        ready1 = readyP[1];
    }
    else if (tr)
    {
        cur[0] = (trainPick == 0) ? sel : playerCh;
        cur[1] = (soloReadyT > 0) ? trainDummy : ((trainPick == 1) ? sel : trainDummy);
        ready0 = (trainPick == 1) || (soloReadyT > 0);
        ready1 = (soloReadyT > 0);
    }
    else
    {
        cur[0] = (soloPick == 0) ? sel : playerCh;
        cur[1] = (soloReadyT > 0) ? cpuCh : ((soloPick == 1) ? sel : (sel >= 0 && sel < CH_N ? defLad[0] : cpuCh));
        ready0 = (soloPick == 1) || (soloReadyT > 0);
        ready1 = (soloReadyT > 0);
    }

    bool mirror = (cur[0] == cur[1]) && (cur[0] >= 0 && cur[0] < CH_N);
    DrawBackdrop(vs ? C_DIM : (cur[0] >= 0 && cur[0] < CH_N ? CHCOL[cur[0]] : C_AMBER));

    /* 1. Titulo em chamas 'SELECIONE SUA IA' ampliado (sem subtitulo redundante) */
    DrawIafSelectLogo();

    /* 2. Palcos laterais de preview dos lutadores */
    DrawSelPanel(0, cur[0], "1P", PCOL[0], false, ready0);
    if (vs) DrawSelPanel(1, cur[1], "2P", PCOL[1], mirror, ready1);
    else if (tr) DrawSelPanel(1, cur[1], "BONECO", C_GREEN, mirror, ready1);
    else DrawSelPanel(1, cur[1], "CPU", C_AMBER, mirror, ready1);

    /* 3. Grade central 2x4 (8 lutadores) e botao 'ALEATÓRIO' abaixo */
    int numCursors = (vs || p2Step == 1 || soloReadyT > 0) ? 2 : 1;
    for (int i = 0; i < SEL_GRID_SLOTS; i++)
    {
        int ch = SLOT_CHAR[i];
        bool on = (ch >= 0 && ch < CH_N) && (cur[0] == ch || (numCursors == 2 && cur[1] == ch));
        DrawSelectGridSlot(i, on);
    }
    DrawRandomSlot(cur[0] == SEL_RANDOM || (numCursors == 2 && cur[1] == SEL_RANDOM));

    /* 4. Cursores luminosos 1P e 2P / BONECO / CPU */
    for (int p = 0; p < numCursors; p++)
    {
        Rectangle g = SlotRect(cur[p]);
        float o = (p == 1 && cur[0] == cur[1]) ? 7.0f : 2.5f;
        Rectangle rr = {g.x - o, g.y - o, g.width + 2 * o, g.height + 2 * o};
        bool rd = (p == 0) ? ready0 : ready1;
        Color pc = (p == 0) ? PCOL[0] : (vs ? PCOL[1] : (tr ? C_GREEN : C_AMBER));
        const char *tag = (p == 0) ? "1P" : (vs ? "2P" : (tr ? "BONECO" : "CPU"));
        float tw = TxtW(tag, 15) + 14.0f;
        float glowA = rd ? 1.0f : (0.70f + 0.30f * sinf(gt * 6.5f));

        DrawRectangleRounded((Rectangle){rr.x - 3, rr.y - 3, rr.width + 6, rr.height + 6},
                             0.12f, 6, Fade(pc, 0.22f * glowA));
        DrawRectangleRoundedLinesEx(rr, 0.10f, 6, rd ? 4.0f : 3.2f, Fade(pc, glowA));

        Rectangle tg = (p == 0) ? (Rectangle){rr.x, rr.y - 19.0f, tw, 20.0f}
                                : (Rectangle){rr.x + rr.width - tw, rr.y + rr.height - 1.0f, tw, 20.0f};
        DrawRectangleRounded(tg, 0.25f, 4, pc);
        DrawRectangleRoundedLinesEx(tg, 0.25f, 4, 1.2f, C_WHITE);
        TxtC(tag, tg.x + tw * 0.5f, tg.y + 2.0f, 15, C_INK);
    }

    /* 5. Rodape dos modos (no modo treino, sem texto extra abaixo dos icones) */
    if (tr)
    {
        TxtC("A/D, W/S, SETAS, CONTROLE ou MOUSE: escolher    ENTER / A: confirmar    TAB / SELECT: controles    ESC / B: voltar", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 24, 14, C_DIM);
        return;
    }
    if (!vs)
    {
        TxtC("MELHOR DE 3 ROUNDS  -  ESCOLHA O 1P E DEPOIS A CPU", SCREEN_WIDTH / 2.0f, 666.0f, 13, C_DIM);
        TxtC("A/D, W/S, SETAS, CONTROLE ou MOUSE: escolher    ENTER / A: confirmar    TAB / SELECT: controles    ESC / B: voltar", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 24, 14, C_DIM);
        return;
    }
    const char *vsHint = (padNow[0].on || padNow[1].on)
                       ? "1 x 1 (MELHOR DE 3)   |   1P: A/D/W/S + J (ou Controle 1)   |   2P: SETAS + 1 (ou Controle 2)"
                       : "1 x 1 (MELHOR DE 3)   |   1P: A/D/W/S + J/ENTER (K desfaz)   |   2P: SETAS + 1 (2 desfaz)";
    TxtC(vsHint, SCREEN_WIDTH / 2.0f, 666.0f, 13, C_DIM);
    if (readyP[0] && readyP[1])
    {
        DrawRectangleRounded((Rectangle){440, 292, 400, 92}, 0.15f, 8, Fade(C_INK, 0.88f));
        DrawRectangleRoundedLinesEx((Rectangle){440, 292, 400, 92}, 0.15f, 8, 2.5f, C_AMBER);
        TxtO("LUTEM!", SCREEN_WIDTH / 2.0f, 300, 72, C_AMBER, C_INK);
    }
    TxtC("TAB / SELECT: ver controles      ESC: voltar ao modo", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 24, 14, C_DIM);
}
/* ------------------------------------------------------------------ selecao de arena
   Depois dos lutadores (1 x CPU, 1 x 1 e treino) e antes do VS: cartoes grandes com miniatura e nome, e a
   previa grande da arena marcada. Cartao travado (EM BREVE) nao confirma e toca o som de negado.
   No 1 x 1 quem escolhe e sempre o P1; o P2 so pode voltar aos lutadores (B / 2), para trocar o dele.
   B / ESC volta aos lutadores. */
static int arSel = 0;         /* cartao marcado */
static float arDenyT = 0;     /* > 0: tremor do cartao travado que tentaram escolher */
static Vector2 arMouseLast;
static Rectangle ArenaCard(int i)
{
    float gap = 24, w = fminf(236, (SCREEN_WIDTH - 80 - (AR_DEFS - 1) * gap) / AR_DEFS), h = (w - 16) * 9 / 16 + 46; /* miniatura 16:9 */
    float x0 = SCREEN_WIDTH / 2.0f - (AR_DEFS * w + (AR_DEFS - 1) * gap) / 2;
    return (Rectangle){x0 + i * (w + gap), 522, w, h};
}
static Rectangle ArenaCardPic(int i)
{
    Rectangle c = ArenaCard(i);
    return (Rectangle){c.x + 8, c.y + 8, c.width - 16, c.height - 46};
}
static const Rectangle AR_PREVIEW = {336, 92, 608, 342};
static void OpenArenaSelect(void)
{
    arSel = arPick;
    arDenyT = 0;
    arMouseLast = GetVirtualMouse();
    iafScreen = SC_ARENA;
    scT = 0;
}
/* chiado de TV para a arena que ainda nao existe */
static void DrawStatic(Rectangle r, float px, unsigned seed)
{
    DrawRectangleRec(r, (Color){12, 14, 28, 255});
    int nx = (int)(r.width / px), ny = (int)(r.height / px);
    unsigned fr = (unsigned)(gt * 10);
    for (int y = 0; y < ny; y++)
        for (int x = 0; x < nx; x++)
        {
            float v = HashF(seed * 7919u + fr * 104729u + (unsigned)(y * 977 + x));
            if (v > 0.6f) DrawRectangle((int)(r.x + x * px), (int)(r.y + y * px), (int)px, (int)px, Fade((Color){120, 130, 170, 255}, (v - 0.6f) * 0.9f));
        }
}
static void DrawPadlock(Vector2 c, float s, Color col)
{
    DrawRing((Vector2){c.x, c.y - s * 0.30f}, s * 0.22f, s * 0.34f, 180, 360, 24, col); /* argola */
    DrawRectangle((int)(c.x - s * 0.34f), (int)(c.y - s * 0.32f), (int)(s * 0.12f), (int)(s * 0.14f), col);
    DrawRectangle((int)(c.x + s * 0.22f), (int)(c.y - s * 0.32f), (int)(s * 0.12f), (int)(s * 0.14f), col);
    DrawRectangleRounded((Rectangle){c.x - s * 0.5f, c.y - s * 0.2f, s, s * 0.75f}, 0.2f, 4, col);
    DrawCircleV((Vector2){c.x, c.y + s * 0.08f}, s * 0.1f, C_INK);
    DrawRectangle((int)(c.x - s * 0.035f), (int)(c.y + s * 0.1f), (int)(s * 0.07f), (int)(s * 0.22f), C_INK);
}
/* a imagem da arena i no retangulo (miniatura do cartao ou previa grande) */
static void DrawArenaPic(int i, Rectangle dst, bool big)
{
    if (ARENAS[i].kind == AR_RANDOM)
    {
        DrawStatic(dst, big ? 8 : 5, (unsigned)i + 77);
        DrawRectangleGradientV((int)dst.x, (int)dst.y, (int)dst.width, (int)dst.height,
                               Fade(C_CYAN, 0.14f), Fade(C_AMBER, 0.22f));
        Vector2 center = {dst.x + dst.width * 0.5f, dst.y + dst.height * (big ? 0.44f : 0.50f)};
        float r = dst.height * (big ? 0.28f : 0.34f);
        DrawRing(center, r - (big ? 3.0f : 2.0f), r, gt * 32.0f, gt * 32.0f + 250.0f, 32, Fade(C_CYAN, 0.55f));
        DrawRing(center, r * 0.76f - 1.8f, r * 0.76f, -gt * 42.0f, -gt * 42.0f + 210.0f, 28, Fade(C_AMBER, 0.50f));
        if (big)
        {
            float fy = dst.y + IAF_GROUND_Y * (dst.width / SCREEN_WIDTH);
            DrawRectangle((int)dst.x, (int)fy + 4, (int)dst.width, (int)(dst.y + dst.height - fy - 4), Fade(C_INK, 0.55f));
            DrawLineEx((Vector2){dst.x, fy + 4}, (Vector2){dst.x + dst.width, fy + 4}, 2.0f, Fade(C_CYAN, 0.55f));
        }
        int qPx = big ? 92 : 44;
        float pulse = 0.85f + 0.15f * sinf(gt * 4.5f);
        TxtO("?", center.x, center.y - qPx * 0.50f, qPx, ColorLerp(C_AMBER, C_WHITE, 0.35f * pulse), C_INK);
        return;
    }
    if (ArenaLocked(i))
    {
        DrawStatic(dst, big ? 8 : 5, (unsigned)i + 1);
        DrawPadlock((Vector2){dst.x + dst.width / 2, dst.y + dst.height * (big ? 0.42f : 0.46f)}, dst.height * (big ? 0.26f : 0.34f), Fade(C_DIM, 0.95f));
        return;
    }
    if (ARENAS[i].kind != AR_PNG)
    { /* arena desenhada no codigo: retrato feito em ArenaBakePreviews */
        RenderTexture2D *t = &arPrevRT[i];
        if (t->id) DrawTexturePro(t->texture, (Rectangle){0, 0, (float)t->texture.width, -(float)t->texture.height}, dst, (Vector2){0, 0}, 0, WHITE);
        else DrawRectangleRec(dst, (Color){18, 22, 42, 255});
        return;
    }
    ArenaLayer(i, AL_FUNDO, dst, WHITE);
    ArenaLayer(i, AL_MEIO, dst, WHITE);
    ArenaLayer(i, AL_PLATEIA, dst, WHITE);
    ArenaLayer(i, AL_CHAO, dst, WHITE);
    ArenaLayer(i, AL_FRENTE, dst, WHITE);
}

/* Desenha o nome da arena centralizado dentro da faixa inferior do cartao, quebrando em
   2 linhas ou reduzindo a fonte quando necessario para nunca ultrapassar as bordas. */
static void DrawArenaCardTitle(const char *nm, Rectangle c, Rectangle p, Color col)
{
    float maxW = c.width - 16.0f;
    float cx = c.x + c.width * 0.5f;
    float zoneY = p.y + p.height;
    float zoneH = (c.y + c.height) - zoneY;

    for (int px = 18; px >= 16; px--)
    {
        if (TxtW(nm, px) <= maxW)
        {
            TxtC(nm, cx, zoneY + (zoneH - px) * 0.5f, px, col);
            return;
        }
    }

    int len = (int)strlen(nm), split = -1, bestDist = len;
    for (int i = 1; i < len - 1; i++)
    {
        if (nm[i] == ' ')
        {
            int d = abs(i - len / 2);
            if (d < bestDist) { bestDist = d; split = i; }
        }
    }

    if (split > 0 && split < 63)
    {
        char l1[64], l2[64];
        memcpy(l1, nm, (size_t)split);
        l1[split] = '\0';
        snprintf(l2, sizeof l2, "%s", nm + split + 1);
        int px = 14;
        while (px > 10 && (TxtW(l1, px) > maxW || TxtW(l2, px) > maxW)) px--;
        float step = (float)px;
        float y1 = zoneY + (zoneH - (step + px)) * 0.5f;
        TxtC(l1, cx, y1, px, col);
        TxtC(l2, cx, y1 + step, px, col);
        return;
    }

    int px = 15;
    while (px > 10 && TxtW(nm, px) > maxW) px--;
    TxtC(nm, cx, zoneY + (zoneH - px) * 0.5f, px, col);
}
static void DrawArenaSelect(void)
{
    const ArenaDef *d = &ARENAS[arSel];
    bool locked = ArenaLocked(arSel);
    DrawBackdrop(C_CYAN);
    TxtO("ESCOLHA A ARENA", SCREEN_WIDTH / 2.0f, 14, 48, C_WHITE, C_INK);
    const char *sub = trainMode ? "TREINO" : (versusMode ? "1 x 1  -  o P1 escolhe a arena  (P2: B volta aos lutadores)" : "1 JOGADOR x CPU  -  a arena vale para todo o arcade");
    TxtC(sub, SCREEN_WIDTH / 2.0f, 68, 16, trainMode ? C_GREEN : C_CYAN);
    /* previa grande, com os dois lutadores na escala da luta */
    Rectangle pv = AR_PREVIEW;
    DrawRectangle((int)pv.x - 6, (int)pv.y - 6, (int)pv.width + 12, (int)pv.height + 12, C_INK);
    DrawArenaPic(arSel, pv, true);
    if (!locked)
    {
        float k = pv.width / SCREEN_WIDTH, gy = pv.y + IAF_GROUND_Y * k;
        CharId a = (CharId)playerCh, b = (CharId)ladder[ladderPos];
        DrawCharacterBig(a, pv.x + 420 * k, gy, 1, 0.5f, ST_IDLE);
        g_altPal = (a == b);
        DrawCharacterBig(b, pv.x + 860 * k, gy, -1, 0.5f, ST_IDLE);
        g_altPal = false;
    }
    else
    {
        TxtO("EM CONSTRUÇÃO", pv.x + pv.width / 2, pv.y + pv.height * 0.66f, 40, C_AMBER, C_INK);
        TxtC("os colegas estão desenhando esta arena", pv.x + pv.width / 2, pv.y + pv.height * 0.66f + 52, 16, C_WHITE);
    }
    DrawRectangleLinesEx((Rectangle){pv.x - 3, pv.y - 3, pv.width + 6, pv.height + 6}, 3, locked ? Fade(C_DIM, 0.8f) : C_CYAN);
    TxtO(locked ? "EM BREVE" : d->name, SCREEN_WIDTH / 2.0f, 444, 28, locked ? C_DIM : C_WHITE, C_INK);
    TxtC(d->tag, SCREEN_WIDTH / 2.0f, 476, 14, C_DIM);
    /* cartoes */
    for (int i = 0; i < AR_DEFS; i++)
    {
        Rectangle c = ArenaCard(i), p = ArenaCardPic(i);
        bool on = i == arSel, lk = ArenaLocked(i);
        float dx = (on && arDenyT > 0) ? sinf(arDenyT * 60) * 6 * arDenyT / 0.3f : 0;
        c.x += dx; p.x += dx;
        if (on) DrawRectangleRounded((Rectangle){c.x - 6, c.y - 6, c.width + 12, c.height + 12}, 0.08f, 6, Fade(lk ? C_RED : C_CYAN, 0.18f + 0.1f * sinf(gt * 6)));
        DrawRectangleRounded(c, 0.06f, 6, (Color){14, 18, 36, 255});
        DrawArenaPic(i, p, false);
        if (lk) DrawRectangleRec(p, Fade(C_INK, 0.25f));
        DrawRectangleRoundedLinesEx(c, 0.06f, 6, on ? 3 : 1.5f, on ? (lk ? C_RED : C_CYAN) : Fade(lk ? C_DIM : C_CYAN, 0.45f));
        const char *nm = lk ? "EM BREVE" : ARENAS[i].name;
        DrawArenaCardTitle(nm, c, p, lk ? C_DIM : (on ? C_WHITE : Fade(C_WHITE, 0.75f)));
        if (on)
        { /* cursor: quem pode mexer nele */
            const char *tag = "1P";
            float tw = TxtW(tag, 16) + 14;
            DrawRectangleRec((Rectangle){c.x, c.y - 22, tw, 22}, lk ? C_RED : C_CYAN);
            TxtC(tag, c.x + tw / 2, c.y - 19, 16, C_INK);
        }
    }
    if (arDenyT > 0) TxtO("ARENA TRAVADA", SCREEN_WIDTH / 2.0f, pv.y + 22, 36, C_RED, C_INK);
    TxtC("A/D, SETAS ou CONTROLE: escolher    ENTER / A: confirmar    ESC / B: voltar aos lutadores", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 22, 14, C_DIM);
}
/* confirma o cartao marcado; travado: nega */
static void ArenaConfirm(void)
{
    if (ArenaLocked(arSel)) { arDenyT = 0.3f; PlaySfx(SFX_DENY); return; }
    arPick = arSel;
    iafScreen = SC_VERSUS;
    scT = 0;
}
static void ArenaBack(void)
{
    soloReadyT = 0;
    if (versusMode) { readyP[0] = readyP[1] = false; readyT = 0; }
    else if (trainMode) { trainPick = 1; sel = trainDummy; } /* volta ao boneco */
    else { soloPick = 1; sel = cpuCh; }                      /* volta a escolha da CPU */
    iafScreen = SC_SELECT;
    scT = 0;
}
static void UpdateArenaSelect(float dt)
{
    if (arDenyT > 0) arDenyT -= dt;
    int mv = 0;
    bool ok = false, back = false;
    if (versusMode)
    { /* so o P1 mexe e confirma; os dois podem voltar aos lutadores */
        if (PlayerNavP(0, PN_LEFT) || PlayerNavP(0, PN_UP)) mv = -1;
        if (PlayerNavP(0, PN_RIGHT) || PlayerNavP(0, PN_DOWN)) mv = 1;
        ok = scT > 0.15f && PlayerNavP(0, PN_OK);
        back = PlayerNavP(0, PN_UNDO) || PlayerNavP(1, PN_UNDO) || IsKeyPressed(KEY_ESCAPE);
    }
    else
    {
        if (NavLeftP() || NavUpP()) mv = -1;
        if (NavRightP() || NavDownP()) mv = 1;
        ok = scT > 0.15f && NavOkP();
        back = NavBackP();
    }
    /* mouse: passar por cima marca, clicar confirma */
    Vector2 m = GetVirtualMouse();
    bool moved = m.x != arMouseLast.x || m.y != arMouseLast.y;
    arMouseLast = m;
    for (int i = 0; i < AR_DEFS; i++)
        if (CheckCollisionPointRec(m, ArenaCard(i)))
        {
            if (moved) arSel = i;
            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) { arSel = i; ok = true; }
        }
    if (back) { ArenaBack(); return; }
    if (mv) arSel = (arSel + mv + AR_DEFS) % AR_DEFS;
    if (ok) ArenaConfirm();
}
static void DrawSelect(void) { DrawSelectScreen(false); }
static void UpdateSelect(float dt)
{
    if (soloReadyT > 0)
    {
        soloReadyT += dt;
        if (soloReadyT > 0.55f)
        {
            soloReadyT = 0;
            OpenArenaSelect();
        }
        return;
    }

    if (NavLeftP()) sel = SelMove(sel, -1, 0);
    if (NavRightP()) sel = SelMove(sel, 1, 0);
    if (NavUpP()) sel = SelMove(sel, 0, -1);
    if (NavDownP()) sel = SelMove(sel, 0, 1);

    bool ok = (scT > 0.15f && NavOkP());
    Vector2 m = GetVirtualMouse();
    bool moved = (m.x != arMouseLast.x || m.y != arMouseLast.y);
    arMouseLast = m;
    for (int i = 0; i < SEL_GRID_SLOTS; i++)
    {
        if (CheckCollisionPointRec(m, GridCell(i)))
        {
            int ch = SLOT_CHAR[i];
            if (ch >= 0 && ch < CH_N)
            {
                if (moved && sel != ch) { sel = ch; PlaySfx(SFX_MOVE); }
                if (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { sel = ch; ok = true; }
            }
            else if (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                PlaySfx(SFX_DENY);
            }
        }
    }
    if (CheckCollisionPointRec(m, RandomSlotRect()))
    {
        if (moved && sel != SEL_RANDOM) { sel = SEL_RANDOM; PlaySfx(SFX_MOVE); }
        if (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { sel = SEL_RANDOM; ok = true; }
    }

    if (ok)
    {
        bool isRand = (sel == SEL_RANDOM);
        if (!isRand && (sel < 0 || sel >= CH_N)) { PlaySfx(SFX_DENY); return; }
        int picked = isRand ? GetRandomValue(0, CH_N - 1) : sel;

        if (trainMode)
        {
            if (trainPick == 0)
            { /* 1o passo: define o 1P; se foi aleatorio, mantem o cursor em ALEATÓRIO para o 2o clique */
                playerCh = picked;
                trainPick = 1;
                sel = isRand ? SEL_RANDOM : trainDummy;
                PlaySfx(SFX_OK);
                return;
            }
            /* 2o passo: define o BONECO e exibe na tela antes de abrir a arena */
            trainDummy = picked;
            sel = trainDummy;
            ladderPos = 0;
            ladder[0] = trainDummy;
            trainLast = trainComboDmg = 0;
            trainComboHits = 0;
            trainLastBlocked = false;
            soloReadyT = 0.001f;
            PlaySfx(SFX_OK);
            return;
        }

        if (soloPick == 0)
        { /* 1o passo (1 x CPU): define o 1P; se foi aleatorio, mantem o cursor em ALEATÓRIO para escolher a CPU */
            playerCh = picked;
            int lad[3];
            LadderFor(playerCh, lad);
            cpuCh = lad[0];
            soloPick = 1;
            sel = isRand ? SEL_RANDOM : cpuCh;
            PlaySfx(SFX_OK);
            return;
        }

        /* 2o passo (1 x CPU): define a CPU e monta a escada */
        cpuCh = picked;
        sel = cpuCh;
        BuildLadderWithFirst(playerCh, cpuCh);
        soloReadyT = 0.001f;
        PlaySfx(SFX_OK);
    }
}
static void DrawVersus(void)
{
    CharId a = (CharId)playerCh, b = (CharId)ladder[ladderPos];
    DrawRectangleGradientH(0, 0, SCREEN_WIDTH / 2, SCREEN_HEIGHT, Fade(CHCOL[a], 0.35f), (Color){10, 12, 26, 255});
    DrawRectangleGradientH(SCREEN_WIDTH / 2, 0, SCREEN_WIDTH / 2, SCREEN_HEIGHT, (Color){10, 12, 26, 255}, Fade(CHCOL[b], 0.35f));
    Tri((Vector2){SCREEN_WIDTH / 2.0f - 60, 0}, (Vector2){SCREEN_WIDTH / 2.0f + 20, 0}, (Vector2){SCREEN_WIDTH / 2.0f - 20, SCREEN_HEIGHT}, (Color){6, 8, 16, 255});
    Tri((Vector2){SCREEN_WIDTH / 2.0f + 20, 0}, (Vector2){SCREEN_WIDTH / 2.0f + 60, SCREEN_HEIGHT}, (Vector2){SCREEN_WIDTH / 2.0f - 20, SCREEN_HEIGHT}, (Color){6, 8, 16, 255});
    float k = EaseOut(scT / 0.4f);
    DrawCharacterBig(a, 300 - (1 - k) * 300, 560, 1, 1.6f, ST_IDLE);
    g_altPal = (a == b);
    DrawCharacterBig(b, SCREEN_WIDTH - 300 + (1 - k) * 300, 560, -1, 1.6f, ST_IDLE);
    g_altPal = false;
    TxtO(NAME[a], 300, 590, 44, CHCOL[a], C_INK);
    TxtO(NAME[b], SCREEN_WIDTH - 300, 590, 44, CHCOL[b], C_INK);
    TxtO("VS", SCREEN_WIDTH / 2.0f, 300, 96, C_WHITE, C_INK);
    char d[48];
    if (trainMode) snprintf(d, sizeof d, "TREINO");
    else if (versusMode) snprintf(d, sizeof d, "1 x 1  -  MELHOR DE 3");
    else if (ladderPos == 2 && b == CH_ELIRA) snprintf(d, sizeof d, "DESAFIO FINAL - A CHEFE");
    else snprintf(d, sizeof d, "DESAFIO %d DE 3", ladderPos + 1);
    if (versusMode)
    {
        TxtO("P1", 300, 640, 30, C_CYAN, C_INK);
        TxtO("P2", SCREEN_WIDTH - 300, 640, 30, C_RED, C_INK);
    }
    TxtO(d, SCREEN_WIDTH / 2.0f, 40, 32, C_AMBER, C_INK);
    char an[96];
    snprintf(an, sizeof an, "ARENA: %s", ARENAS[arPick].name);
    TxtC(an, SCREEN_WIDTH / 2.0f, 84, 18, C_WHITE);
    TxtC("ENTER / A: lutar    ESC / B: trocar a arena", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 30, 16, C_DIM);
}
/* ------------------------------------------------------------------ telas de resultado (SC_RESULT e SC_FINAL) */
/* Titulo arcade 3D com chamas/brasas (vitoria/campeao/1x1) ou visual dramatico vermelho/vinho (derrota) */
static void DrawIafResultTitleLogo(const char *part0, const char *part1, float px, float ty,
                                   bool defeatTheme, Color p0Top, Color p0Mid, Color p0Bot)
{
    const float cx = SCREEN_WIDTH / 2.0f;
    Font f = GetGameFont(px);
    float sc = px / (float)f.baseSize;
    bool hasP1 = (part1 != NULL && part1[0] != '\0');
    float w0 = LogoWidth(&f, part0, sc);
    float wSp = hasP1 ? LogoAdv(&f, ' ', sc) : 0.0f;
    float w1 = hasP1 ? LogoWidth(&f, part1, sc) : 0.0f;
    float total = w0 + wSp + w1;
    float x0 = cx - total * 0.5f;
    float x1 = x0 + w0 + wSp;
    float pulse = 0.5f + 0.5f * sinf(gt * 3.2f);
    float kScale = px / 84.0f;

    /* 1. Aura + faixas diagonais de velocidade atras do titulo */
    Color auraCol = defeatTheme ? (Color){185, 16, 32, 255} : (Color){255, 92, 22, 255};
    for (int k = 4; k >= 1; k--)
    {
        DrawEllipse((int)cx, (int)(ty + px * 0.54f),
                    (int)(total * 0.56f + k * 34.0f), (int)(px * 0.42f + k * 9.0f),
                    Fade(auraCol, (defeatTheme ? 0.055f : 0.045f) + 0.015f * pulse));
    }
    float slW = total * 0.62f + 90.0f;
    float slY0 = ty + px * 0.96f, slY1 = ty + px * 0.14f;
    Color slashCol = defeatTheme ? (Color){130, 12, 26, 255} : (Color){210, 28, 32, 255};
    Tri2((Vector2){cx - slW, slY0}, (Vector2){cx + slW - 48.0f, slY1}, (Vector2){cx + slW, slY1}, Fade(slashCol, 0.36f));
    Tri2((Vector2){cx - slW, slY0}, (Vector2){cx + slW, slY1}, (Vector2){cx - slW + 48.0f, slY0}, Fade(slashCol, 0.36f));
    DrawLineEx((Vector2){cx - slW - 20.0f, slY0 + 10.0f}, (Vector2){cx + slW + 20.0f, slY1 + 8.0f},
               2.0f, Fade(defeatTheme ? C_RED : C_AMBER, 0.45f));
    DrawLineEx((Vector2){cx - slW + 30.0f, slY0 + 16.0f}, (Vector2){cx + slW + 35.0f, slY1 + 22.0f},
               1.3f, Fade(defeatTheme ? (Color){190, 30, 50, 255} : (Color){255, 65, 30, 255}, 0.48f));

    /* 2. Chamas animadas em 3 camadas subindo por tras do logo */
    int nFlames = 16;
    for (int fl = 0; fl < nFlames; fl++)
    {
        float u = (fl + 0.5f) / (float)nFlames;
        float fx = x0 - 12.0f + u * (total + 24.0f);
        float wv1 = sinf(gt * (defeatTheme ? (3.2f + (fl % 4) * 0.7f) : (5.2f + (fl % 4) * 1.1f)) + fl * 1.7f);
        float wv2 = cosf(gt * (defeatTheme ? (4.4f + (fl % 3) * 0.8f) : (7.4f + (fl % 3) * 1.3f)) + fl * 2.3f);
        float edge = 1.0f - fabsf(u - 0.5f) * 0.65f;
        float fh = (42.0f + 22.0f * (0.5f + 0.5f * wv1)) * edge * kScale;
        float fw = (18.0f + 7.0f * (0.5f + 0.5f * wv2)) * kScale;
        float baseY = ty + px * 0.92f;
        float sway = wv2 * 9.0f * kScale;

        Color cOut = defeatTheme ? (Color){115, 10, 24, 255} : (Color){230, 32, 18, 255};
        Color cMid = defeatTheme ? (Color){190, 22, 38, 255} : (Color){255, 128, 24, 255};
        Color cIn  = defeatTheme ? (Color){255, 80, 88, 255} : (Color){255, 232, 110, 255};

        Tri2((Vector2){fx - fw, baseY}, (Vector2){fx + fw, baseY},
             (Vector2){fx + sway, baseY - fh - 22.0f * kScale}, Fade(cOut, 0.35f));
        Tri2((Vector2){fx - fw * 0.68f, baseY}, (Vector2){fx + fw * 0.68f, baseY},
             (Vector2){fx + sway * 0.75f, baseY - fh * 0.78f - 14.0f * kScale}, Fade(cMid, 0.40f));
        Tri2((Vector2){fx - fw * 0.36f, baseY}, (Vector2){fx + fw * 0.36f, baseY},
             (Vector2){fx + sway * 0.45f, baseY - fh * 0.50f - 6.0f * kScale}, Fade(cIn, 0.44f));
    }

    const char *segS[2] = {part0, part1};
    float segX[2] = {x0, x1};
    int nSeg = hasP1 ? 2 : 1;
    Color vinho = defeatTheme ? (Color){54, 6, 16, 255} : (Color){110, 14, 28, 255};
    Color vinhoDk = defeatTheme ? (Color){26, 3, 9, 255} : (Color){64, 8, 20, 255};
    float outR = 3.4f * kScale;
    float extX = 1.4f * kScale, extY = 1.85f * kScale;

    /* 3. Contorno C_INK + Extrusao 3D em vinho */
    for (int q = 0; q < nSeg; q++)
    {
        for (int a = 0; a < 8; a++)
        {
            float ang = a * 0.7853982f;
            float ox = cosf(ang) * outR, oy = sinf(ang) * outR;
            LogoPass(&f, segS[q], segX[q], ty, px, ox, oy, 0, C_INK, C_INK, C_INK, C_INK, 0);
            LogoPass(&f, segS[q], segX[q], ty, px, ox + 7.0f * extX, oy + 7.0f * extY, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
        for (int a = 0; a < 4; a++)
        {
            float ang = a * 1.5707963f;
            LogoPass(&f, segS[q], segX[q], ty, px, 3.5f * extX + cosf(ang) * outR, 3.5f * extY + sinf(ang) * outR, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
    }
    for (int q = 0; q < nSeg; q++)
        for (int k = 7; k >= 1; k--)
            LogoPass(&f, segS[q], segX[q], ty, px, k * extX, k * extY, 0, k > 4 ? vinhoDk : vinho, vinho, vinho, vinho, 0);

    /* 4. Preenchimento em gradiente + brilho especular varrendo o logo */
    float sweep = fmodf(gt * 320.0f, total + 500.0f) + x0 - 250.0f;
    LogoPass(&f, part0, x0, ty, px, 0, 0, 1, C_WHITE, p0Top, p0Mid, p0Bot, sweep);
    if (hasP1)
    {
        Color p1Top = defeatTheme ? (Color){255, 150, 150, 255} : (Color){255, 232, 70, 255};
        Color p1Mid = defeatTheme ? (Color){220, 38, 48, 255}   : (Color){255, 140, 30, 255};
        Color p1Bot = defeatTheme ? (Color){125, 10, 24, 255}   : (Color){226, 44, 30, 255};
        LogoPass(&f, part1, x1, ty, px, 0, 0, 1, C_WHITE, p1Top, p1Mid, p1Bot, sweep);
    }

    /* 5. Brasas incandescentes subindo ao redor do titulo */
    for (int s = 0; s < 22; s++)
    {
        float spd = (defeatTheme ? 0.24f : 0.35f) + (s % 5) * 0.08f;
        float ph = fmodf(gt * spd + s * 0.217f, 1.0f);
        float baseX = x0 - 28.0f + fmodf(s * 97.3f, total + 56.0f);
        float drift = sinf(gt * (2.5f + (s % 4) * 0.6f) + s * 1.9f) * (10.0f + (s % 3) * 4.0f);
        float ex = baseX + drift + ph * 14.0f;
        float ey = (ty + px * 1.05f) - ph * (px * 1.15f);
        float fade = sinf(ph * 3.14159f);
        if (fade < 0.05f) continue;
        float sz = (2.0f + (s % 4) * 0.9f) * (0.6f + 0.5f * fade) * kScale;
        Color ember = defeatTheme
                    ? ((s % 2 == 0) ? (Color){255, 90, 96, 255} : (Color){210, 26, 42, 255})
                    : ((s % 3 == 0) ? (Color){255, 238, 120, 255}
                                    : ((s % 3 == 1) ? (Color){255, 130, 32, 255} : (Color){245, 52, 26, 255}));
        DrawLineEx((Vector2){ex - 3.0f, ey + 7.0f + sz}, (Vector2){ex, ey}, sz * 0.72f, Fade(ember, fade * 0.42f));
        DrawCircleV((Vector2){ex, ey}, sz * 1.65f, Fade(auraCol, fade * 0.26f));
        DrawRectanglePro((Rectangle){ex, ey, sz * 1.55f, sz * 1.05f}, (Vector2){sz * 0.77f, sz * 0.52f}, -28.0f, Fade(ember, fade * 0.95f));
    }
}

/* Palco/pedestal holografico a esquerda para exibir o vencedor (e o derrotado ao fundo), preservando g_altPal */
static void DrawResultStage(CharId winCh, bool winAlt, const char *winTag, Color winTagCol,
                            CharId loseCh, bool loseAlt, bool showLoser, bool playerLost, bool grandFinal)
{
    Rectangle stage = {40.0f, 132.0f, 680.0f, 536.0f};
    Color wCol = winAlt ? AltCol(CHCOL[winCh]) : CHCOL[winCh];
    Color themeCol = playerLost ? C_RED : (grandFinal ? C_AMBER : wCol);
    float pulse = 0.72f + 0.28f * sinf(gt * 3.4f);
    int bx = (int)stage.x, by = (int)stage.y, bw = (int)stage.width, bh = (int)stage.height;

    /* 1. Sombra + Base limpa do palco com foco nos personagens */
    DrawRectangleRounded((Rectangle){stage.x + 5, stage.y + 6, stage.width, stage.height}, 0.04f, 8, Fade(C_INK, 0.60f));
    DrawRectangleRounded(stage, 0.04f, 8, (Color){8, 12, 26, 246});
    DrawRectangleGradientV(bx + 4, by + 4, bw - 8, bh / 3, Fade(themeCol, 0.12f), Fade(themeCol, 0.0f));
    DrawRectangleGradientV(bx + 4, by + bh / 3, bw - 8, (bh * 2) / 3 - 4, Fade(wCol, 0.0f), Fade(wCol, 0.30f));

    float mainX = showLoser ? (stage.x + 246.0f) : (stage.x + stage.width * 0.5f);
    float mainY = stage.y + stage.height - 54.0f;
    float koX   = stage.x + 528.0f;
    float koY   = stage.y + stage.height - 42.0f;

    /* Cone de holofote suave iluminando o vencedor */
    Tri2((Vector2){mainX - 58.0f, stage.y + 68.0f}, (Vector2){mainX + 58.0f, stage.y + 68.0f},
         (Vector2){mainX - 180.0f, mainY}, Fade(themeCol, 0.06f));
    Tri2((Vector2){mainX + 58.0f, stage.y + 68.0f}, (Vector2){mainX + 180.0f, mainY},
         (Vector2){mainX - 180.0f, mainY}, Fade(themeCol, 0.06f));

    DrawRing((Vector2){mainX, stage.y + 300.0f}, 126.0f, 128.0f, gt * 18.0f, gt * 18.0f + 220.0f, 36, Fade(wCol, 0.12f));

    /* Barra lateral luminosa fina */
    DrawRectangle(bx + 4, by + 12, 6, bh - 24, themeCol);

    /* 2. Cabecalho minimalista no topo do palco */
    float tagW = fmaxf(72.0f, TxtW(winTag, 22) + 24.0f);
    Rectangle tagBox = {stage.x + 26.0f, stage.y + 20.0f, tagW, 30.0f};
    DrawRectangleRounded(tagBox, 0.25f, 6, winTagCol);
    TxtC(winTag, tagBox.x + tagBox.width * 0.5f, tagBox.y + 4.0f, 22, C_INK);

    float nameX = tagBox.x + tagBox.width + 16.0f;
    Txt(NAME[winCh], nameX + 2, stage.y + 19.0f, 34, C_INK);
    Txt(NAME[winCh], nameX, stage.y + 17.0f, 34, C_WHITE);
    DrawLine((int)(stage.x + 26), (int)(stage.y + 62), (int)(stage.x + stage.width - 26),
             (int)(stage.y + 62), Fade(themeCol, 0.28f));

    /* 3. Oponente derrotado ao fundo (ST_KO) */
    if (showLoser)
    {
        Color lCol = loseAlt ? AltCol(CHCOL[loseCh]) : CHCOL[loseCh];
        DrawEllipse((int)koX, (int)koY + 3, 96, 12, Fade(C_INK, 0.60f));
        DrawEllipseLines((int)koX, (int)koY + 2, 98, 13, Fade(lCol, 0.30f));
        g_altPal = loseAlt;
        DrawCharacterBig(loseCh, koX, koY, -1, 0.94f, ST_KO);
        g_altPal = false;
    }

    /* 4. Pedestal holografico limpo sob os pes do vencedor */
    DrawEllipse((int)mainX, (int)mainY + 5, 174, 23, Fade(C_INK, 0.70f));
    DrawEllipse((int)mainX, (int)mainY + 2, 158, 18, Fade(wCol, 0.20f + 0.06f * pulse));
    DrawEllipseLines((int)mainX, (int)mainY + 2, 162, 19, Fade(wCol, 0.85f));
    DrawEllipseLines((int)mainX, (int)mainY + 2, 126, 14, Fade(themeCol, 0.55f));

    /* 5. Vencedor em pose de vitoria (ST_WIN) com maior destaque, preservando g_altPal */
    g_altPal = winAlt;
    DrawCharacterBig(winCh, mainX, mainY, 1, 1.60f, ST_WIN);
    g_altPal = false;

    /* 6. Moldura limpa + cantoneiras */
    DrawRectangleRoundedLinesEx(stage, 0.04f, 8, 2.0f, Fade(themeCol, 0.60f * pulse + 0.20f));
    float tick = 18.0f, pad = 2.0f, th = 2.4f;
    Color tc = grandFinal ? C_AMBER : winTagCol;
    DrawLineEx((Vector2){stage.x + pad, stage.y + pad}, (Vector2){stage.x + pad + tick, stage.y + pad}, th, tc);
    DrawLineEx((Vector2){stage.x + pad, stage.y + pad}, (Vector2){stage.x + pad, stage.y + pad + tick}, th, tc);
    DrawLineEx((Vector2){stage.x + stage.width - pad, stage.y + pad}, (Vector2){stage.x + stage.width - pad - tick, stage.y + pad}, th, tc);
    DrawLineEx((Vector2){stage.x + stage.width - pad, stage.y + pad}, (Vector2){stage.x + stage.width - pad, stage.y + pad + tick}, th, tc);
    DrawLineEx((Vector2){stage.x + pad, stage.y + stage.height - pad}, (Vector2){stage.x + pad + tick, stage.y + stage.height - pad}, th, tc);
    DrawLineEx((Vector2){stage.x + pad, stage.y + stage.height - pad}, (Vector2){stage.x + pad, stage.y + stage.height - pad - tick}, th, tc);
    DrawLineEx((Vector2){stage.x + stage.width - pad, stage.y + stage.height - pad}, (Vector2){stage.x + stage.width - pad - tick, stage.y + stage.height - pad}, th, tc);
    DrawLineEx((Vector2){stage.x + stage.width - pad, stage.y + stage.height - pad}, (Vector2){stage.x + stage.width - pad, stage.y + stage.height - pad - tick}, th, tc);
}

/* Placar dos rounds limpo e compacto no topo da coluna direita */
static void DrawResultScoreboard(Rectangle r, CharId c0, const char *t0, Color col0, int w0,
                                 CharId c1, const char *t1, Color col1, int w1, Color accent)
{
    DrawRectangleRounded(r, 0.14f, 8, (Color){10, 15, 30, 238});
    DrawRectangleRoundedLinesEx(r, 0.14f, 8, 1.6f, Fade(accent, 0.55f));
    float cx = r.x + r.width * 0.5f;

    /* Lado esquerdo (1P) */
    float tw0 = fmaxf(40.0f, TxtW(t0, 14) + 14.0f);
    Rectangle b0 = {r.x + 14.0f, r.y + 11.0f, tw0, 20.0f};
    DrawRectangleRounded(b0, 0.25f, 4, col0);
    TxtC(t0, b0.x + b0.width * 0.5f, b0.y + 3.0f, 14, C_INK);
    Txt(NAME[c0], b0.x + b0.width + 8.0f, r.y + 12.0f, 17, w0 > w1 ? C_WHITE : C_DIM);
    for (int k = 0; k < 2; k++)
    {
        Rectangle pip = {r.x + 16.0f + k * 22.0f, r.y + 40.0f, 16.0f, 8.0f};
        DrawRectangleRounded(pip, 0.3f, 4, k < w0 ? col0 : Fade(C_DIM, 0.22f));
    }

    /* Placar central (ex: 2 x 1) */
    char scTxt[32];
    snprintf(scTxt, sizeof scTxt, "%d  x  %d", w0, w1);
    TxtO(scTxt, cx, r.y + 10.0f, 26, C_AMBER, C_INK);
    TxtC("ROUNDS", cx, r.y + 40.0f, 10, C_DIM);

    /* Lado direito (2P / CPU) */
    float tw1 = fmaxf(40.0f, TxtW(t1, 14) + 14.0f);
    Rectangle b1 = {r.x + r.width - 14.0f - tw1, r.y + 11.0f, tw1, 20.0f};
    DrawRectangleRounded(b1, 0.25f, 4, col1);
    TxtC(t1, b1.x + b1.width * 0.5f, b1.y + 3.0f, 14, C_INK);
    float nw1 = TxtW(NAME[c1], 17);
    Txt(NAME[c1], b1.x - 8.0f - nw1, r.y + 12.0f, 17, w1 > w0 ? C_WHITE : C_DIM);
    for (int k = 0; k < 2; k++)
    {
        Rectangle pip = {r.x + r.width - 32.0f - k * 22.0f, r.y + 40.0f, 16.0f, 8.0f};
        DrawRectangleRounded(pip, 0.3f, 4, k < w1 ? col1 : Fade(C_DIM, 0.22f));
    }
}

/* Caixa de frase de vitoria limpa com tipografia grande e quebra automatica por palavras */
static void DrawResultQuoteCard(Rectangle q, CharId w, bool alt, const char *roleBadge, bool grandFinal)
{
    Color c = alt ? AltCol(CHCOL[w]) : CHCOL[w];
    DrawRectangleRounded(q, 0.08f, 8, (Color){10, 15, 30, 238});
    DrawRectangle((int)q.x + 4, (int)q.y + 10, 5, (int)q.height - 20, c);
    DrawRectangleRoundedLinesEx(q, 0.08f, 8, 1.6f, Fade(c, 0.58f));

    Txt(NAME[w], q.x + 22.0f, q.y + 14.0f, 22, c);
    TxtR(roleBadge, q.x + q.width - 18.0f, q.y + 18.0f, 13, C_DIM);
    DrawLine((int)q.x + 22, (int)q.y + 44, (int)(q.x + q.width - 22), (int)q.y + 44, Fade(c, 0.26f));

    /* Quebra por palavras em fonte grande (23px) para a fala ter destaque */
    const char *quote = WINQ[w];
    const int fs = 23;
    const float maxW = q.width - 44.0f;
    char lines[4][128];
    int nLines = 0;
    const char *p = quote;
    while (*p && nLines < 4)
    {
        while (*p == ' ') p++;
        if (!*p) break;
        char cur[128] = "";
        int curLen = 0;
        while (*p)
        {
            const char *wStart = p;
            while (*p && *p != ' ') p++;
            int wLen = (int)(p - wStart);
            char test[128];
            int pos = 0;
            if (curLen > 0) { memcpy(test, cur, (size_t)curLen); test[curLen] = ' '; pos = curLen + 1; }
            if (pos + wLen >= 126) break;
            memcpy(test + pos, wStart, (size_t)wLen);
            test[pos + wLen] = '\0';
            if (curLen > 0 && TxtW(test, fs) > maxW)
            {
                p = wStart;
                break;
            }
            memcpy(cur, test, (size_t)(pos + wLen + 1));
            curLen = pos + wLen;
            while (*p == ' ') p++;
        }
        if (curLen == 0) break;
        memcpy(lines[nLines++], cur, (size_t)curLen + 1);
    }

    float lineH = 32.0f;
    float areaTop = q.y + 56.0f;
    float areaH = q.height - (grandFinal ? 92.0f : 68.0f);
    float startY = areaTop + fmaxf(0.0f, (areaH - nLines * lineH) * 0.5f);
    for (int i = 0; i < nLines; i++)
    {
        Txt(lines[i], q.x + 22.0f + 1.0f, startY + i * lineH + 1.5f, fs, Fade(C_INK, 0.85f));
        Txt(lines[i], q.x + 22.0f, startY + i * lineH, fs, C_WHITE);
    }

    if (grandFinal)
    {
        Txt("As três rivais foram derrotadas. A arena é sua!", q.x + 22.0f, q.y + q.height - 28.0f, 14, C_AMBER);
    }
}

static Rectangle ResultBtnRect(int i)
{
    return (Rectangle){778.0f, 444.0f + i * 68.0f, 436.0f, 54.0f};
}

static void DrawResultActionButtons(const char *titles[3], const char *subs[3], const Color cols[3])
{
    (void)subs;
    float pulse = 0.72f + 0.28f * sinf(gt * 3.2f);
    float slide = 3.0f + 2.4f * sinf(gt * 9.0f);
    for (int i = 0; i < 3; i++)
    {
        Rectangle r = ResultBtnRect(i);
        bool on = (resSel == i);
        Color c = cols[i];

        DrawIafCyberCard(r, c, on, 12.0f);

        if (on)
        {
            Txt(">>", r.x + 20.0f + slide, r.y + r.height * 0.5f - 10.0f, 19, C_AMBER);
            Txt("<", r.x + r.width - 28.0f - slide * 0.6f, r.y + r.height * 0.5f - 10.0f, 19, Fade(c, 0.95f));
        }
        else
        {
            DrawRectangle((int)(r.x + r.width - 18.0f), (int)(r.y + r.height * 0.5f - 2.5f), 5, 5, Fade(c, 0.50f * pulse));
        }

        float cx = r.x + r.width * 0.5f + (on ? 2.0f : 0.0f);
        float ty = r.y + r.height * 0.5f - 11.0f;
        TxtC(titles[i], cx + 1.5f, ty + 1.5f, 21, Fade(C_INK, 0.90f));
        TxtC(titles[i], cx, ty, 21, on ? C_WHITE : (Color){210, 228, 242, 230});
    }
}

static void IafDrawResult(bool final)
{
    CharId me = (CharId)playerCh, op = (CharId)ladder[ladderPos];
    CharId w = lastWon ? me : op, l = lastWon ? op : me;
    bool winAlt = (!lastWon && me == op);
    bool loseAlt = (lastWon && me == op);
    Color wCol = winAlt ? AltCol(CHCOL[w]) : CHCOL[w];

    DrawBackdrop(lastWon ? wCol : C_RED);

    /* 1. Titulo Arcade 3D no topo */
    if (final)
    {
        DrawIafResultTitleLogo("RINHA", "CONQUISTADA!", 74.0f, 20.0f, false,
                               (Color){255, 238, 90, 255}, (Color){255, 148, 30, 255}, (Color){226, 44, 30, 255});
    }
    else if (lastWon)
    {
        DrawIafResultTitleLogo("VITÓRIA", "ARCADE!", 80.0f, 18.0f, false,
                               (Color){255, 235, 80, 255}, (Color){255, 142, 28, 255}, (Color){226, 44, 30, 255});
    }
    else
    {
        DrawIafResultTitleLogo("DERROTA", NULL, 84.0f, 18.0f, true,
                               (Color){255, 120, 125, 255}, (Color){215, 30, 42, 255}, (Color){108, 8, 20, 255});
    }

    /* 2. Palco amplo a esquerda com foco total nos personagens */
    DrawResultStage(w, winAlt, lastWon ? "1P" : "CPU", lastWon ? PCOL[0] : C_AMBER,
                    l, loseAlt, true, !lastWon, final);

    /* 3. Placar compacto a direita */
    Rectangle scoreRec = {752.0f, 132.0f, 488.0f, 62.0f};
    DrawResultScoreboard(scoreRec, me, "1P", PCOL[0], wins[0], op, "CPU", C_AMBER, wins[1],
                         final ? C_AMBER : (lastWon ? C_GREEN : C_RED));

    /* 4. Caixa de frase de vitoria limpa com texto grande */
    Rectangle quoteRec = {752.0f, 210.0f, 488.0f, 212.0f};
    char roleBadge[48];
    if (final) snprintf(roleBadge, sizeof roleBadge, "CAMPEAO  //  3 DE 3");
    else if (lastWon) snprintf(roleBadge, sizeof roleBadge, "DESAFIO %d DE 3", ladderPos + 1);
    else snprintf(roleBadge, sizeof roleBadge, "CPU  //  DESAFIO %d DE 3", ladderPos + 1);
    DrawResultQuoteCard(quoteRec, w, winAlt, roleBadge, final);

    /* 5. Botoes de acao compactos (DrawIafCyberCard) */
    char nextTitle[64];
    const char *emptySubs[3] = {"", "", ""};
    if (final)
    {
        const char *titles[3] = {"NOVA CAMPANHA", "REVANCHE NA FINAL", "MENU DO MODO"};
        const Color cols[3]   = {C_AMBER, C_CYAN, C_GREEN};
        DrawResultActionButtons(titles, emptySubs, cols);
    }
    else if (lastWon)
    {
        snprintf(nextTitle, sizeof nextTitle, "PRÓXIMO DESAFIO (%d/3)", ladderPos + 2);
        const char *titles[3] = {nextTitle, "TROCAR LUTADOR", "MENU DO MODO"};
        const Color cols[3]   = {C_GREEN, C_AMBER, C_CYAN};
        DrawResultActionButtons(titles, emptySubs, cols);
    }
    else
    {
        const char *titles[3] = {"TENTAR NOVAMENTE", "TROCAR LUTADOR", "MENU DO MODO"};
        const Color cols[3]   = {C_AMBER, C_CYAN, C_RED};
        DrawResultActionButtons(titles, emptySubs, cols);
    }

    TxtC("W/S, SETAS, CONTROLE ou MOUSE: escolher    ENTER / A: confirmar    ESC / B: seleção",
         SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 24, 14, C_DIM);
}

static void UpdateResultSolo(bool final)
{
    if (NavUpP() || NavLeftP()) resSel = (resSel + 2) % 3;
    if (NavDownP() || NavRightP()) resSel = (resSel + 1) % 3;

    bool ok = (scT > 0.6f && NavOkP());
    Vector2 m = GetVirtualMouse();
    bool moved = (m.x != arMouseLast.x || m.y != arMouseLast.y);
    arMouseLast = m;
    for (int i = 0; i < 3; i++)
    {
        if (CheckCollisionPointRec(m, ResultBtnRect(i)))
        {
            if (moved && resSel != i) resSel = i;
            if (scT > 0.6f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { resSel = i; ok = true; }
        }
    }

    if (scT > 0.6f && NavBackP())
    {
        soloPick = 0;
        soloReadyT = 0;
        iafScreen = SC_SELECT;
        scT = 0;
        return;
    }
    if (!ok) return;

    if (final)
    {
        if (resSel == 0) { soloPick = 0; soloReadyT = 0; iafScreen = SC_SELECT; }
        else if (resSel == 1) { iafScreen = SC_VERSUS; }
        else { iafScreen = SC_MODE; }
    }
    else if (lastWon)
    {
        if (resSel == 0) { ladderPos++; iafScreen = SC_VERSUS; }
        else if (resSel == 1) { soloPick = 0; soloReadyT = 0; iafScreen = SC_SELECT; }
        else { iafScreen = SC_MODE; }
    }
    else
    {
        if (resSel == 0) { iafScreen = SC_VERSUS; }
        else if (resSel == 1) { soloPick = 0; soloReadyT = 0; iafScreen = SC_SELECT; }
        else { iafScreen = SC_MODE; }
    }
    scT = 0;
}

/* ------------------------------------------------------------------ tela de controles */
static IafScreen ctrlBack = SC_SELECT; /* tela para onde a de controles volta */
static bool ControlsKeyP(void) { return IsKeyPressed(KEY_TAB) || AnyPadPressed(VB_SELECT); }
static void OpenControls(void) { ctrlBack = iafScreen; iafScreen = SC_CONTROLS; scT = 0; }
/* simbolo de botao do PlayStation desenhado (a fonte do jogo nao tem esses glifos) */
static void PsGlyph(Vector2 c, int kind, float r, Color col)
{
    switch (kind)
    {
    case 0: DrawRectangleLinesEx((Rectangle){c.x - r, c.y - r, 2 * r, 2 * r}, 2, col); break; /* quadrado */
    case 1: /* triangulo */
        DrawLineEx((Vector2){c.x, c.y - r}, (Vector2){c.x + r, c.y + r * 0.8f}, 2, col);
        DrawLineEx((Vector2){c.x + r, c.y + r * 0.8f}, (Vector2){c.x - r, c.y + r * 0.8f}, 2, col);
        DrawLineEx((Vector2){c.x - r, c.y + r * 0.8f}, (Vector2){c.x, c.y - r}, 2, col);
        break;
    case 2: DrawRing(c, r - 2, r, 0, 360, 24, col); break; /* circulo */
    default: /* xis */
        DrawLineEx((Vector2){c.x - r, c.y - r}, (Vector2){c.x + r, c.y + r}, 2, col);
        DrawLineEx((Vector2){c.x - r, c.y + r}, (Vector2){c.x + r, c.y - r}, 2, col);
        break;
    }
}
static void DrawControls(void)
{
    DrawBackdrop(C_GREEN);
    TxtO("CONTROLES", SCREEN_WIDTH / 2.0f, 18, 56, C_WHITE, C_INK);
    /* ---- controle */
    Rectangle pane = {40, 92, 720, 470};
    DrawRectangleRounded(pane, 0.06f, 6, (Color){12, 14, 30, 235});
    DrawRectangleRoundedLinesEx(pane, 0.06f, 6, 2, Fade(C_GREEN, 0.6f));
    Txt("CONTROLE  (Xbox ou PlayStation)", pane.x + 20, pane.y + 14, 22, C_GREEN);
    Vector2 o = {pane.x + 190, pane.y + 220};
    Color body = (Color){46, 52, 72, 255}, edge = (Color){90, 100, 130, 255}, dark = (Color){24, 28, 40, 255};
    DrawCircleV((Vector2){o.x - 92, o.y + 40}, 56, body); /* pegadores */
    DrawCircleV((Vector2){o.x + 92, o.y + 40}, 56, body);
    DrawRectangleRounded((Rectangle){o.x - 150, o.y - 56, 300, 112}, 0.6f, 12, body);
    DrawRectangleRoundedLinesEx((Rectangle){o.x - 150, o.y - 56, 300, 112}, 0.6f, 12, 2, edge);
    DrawRectangleRounded((Rectangle){o.x + 64, o.y - 76, 76, 22}, 0.6f, 6, C_AMBER); /* ombro direito: especial */
    DrawRectangleRounded((Rectangle){o.x - 140, o.y - 76, 76, 22}, 0.6f, 6, C_CYAN); /* ombro esquerdo: dash */
    TxtC("RB / R1", o.x + 102, o.y - 72, 13, C_INK);
    TxtC("LB / L1", o.x - 102, o.y - 72, 13, C_INK);
    DrawRectangleRounded((Rectangle){o.x - 136, o.y - 100, 68, 20}, 0.6f, 6, C_GRAB); /* gatilho esquerdo: agarrao */
    TxtC("LT / L2", o.x - 102, o.y - 97, 13, C_INK);
    Vector2 st = {o.x - 92, o.y - 14}, dp = {o.x - 44, o.y + 34};
    DrawCircleV(st, 22, dark);
    DrawCircleV(st, 14, C_CYAN);
    DrawRectangle((int)dp.x - 7, (int)dp.y - 20, 14, 40, C_CYAN);
    DrawRectangle((int)dp.x - 20, (int)dp.y - 7, 40, 14, C_CYAN);
    DrawRectangleRounded((Rectangle){o.x + 10, o.y - 30, 24, 11}, 0.6f, 4, C_WHITE); /* start */
    DrawRectangleRounded((Rectangle){o.x - 34, o.y - 30, 24, 11}, 0.6f, 4, edge);    /* select */
    Vector2 fc = {o.x + 92, o.y - 4};
    static const char *XB[4] = {"Y", "X", "B", "A"};
    static const Color FC[4] = {{250, 210, 80, 255}, {80, 150, 255, 255}, {240, 90, 90, 255}, {110, 220, 120, 255}};
    static const int PS[4] = {1, 0, 2, 3};
    static const char *ACTS[4] = {"CHUTE  (golpe forte)", "SOCO  (golpe fraco)", "VOLTAR  (nos menus)", "PULAR  /  confirmar"};
    Vector2 fp[4] = {{fc.x, fc.y - 26}, {fc.x - 26, fc.y}, {fc.x + 26, fc.y}, {fc.x, fc.y + 26}};
    for (int i = 0; i < 4; i++) DrawCircleV(fp[i], 13, FC[i]);
    /* legenda */
    float lx = pane.x + 400, ly = pane.y + 62;
    for (int i = 0; i < 4; i++)
    {
        float y = ly + i * 38;
        DrawCircleV((Vector2){lx + 14, y + 10}, 14, FC[i]);
        TxtC(XB[i], lx + 14, y + 1, 16, C_INK);
        DrawCircleV((Vector2){lx + 46, y + 10}, 14, (Color){30, 34, 52, 255});
        PsGlyph((Vector2){lx + 46, y + 10}, PS[i], 6, C_WHITE);
        Txt(ACTS[i], lx + 72, y + 1, 18, C_WHITE);
    }
    float y4 = ly + 4 * 38;
    DrawRectangleRounded((Rectangle){lx, y4, 60, 22}, 0.6f, 6, C_AMBER);
    TxtC("RB/RT", lx + 30, y4 + 4, 13, C_INK);
    Txt("ESPECIAL  (R1 / R2)", lx + 72, y4 + 1, 18, C_WHITE);
    DrawRectangleRounded((Rectangle){lx, y4 + 34, 60, 22}, 0.6f, 6, C_CYAN);
    TxtC("LB / L1", lx + 30, y4 + 38, 13, C_INK);
    Txt("DASH  (investida)", lx + 72, y4 + 35, 18, C_WHITE);
    DrawRectangleRounded((Rectangle){lx, y4 + 68, 60, 22}, 0.6f, 6, C_GRAB);
    TxtC("LT / L2", lx + 30, y4 + 72, 13, C_INK);
    Txt("AGARRÃO  (colado)", lx + 72, y4 + 69, 18, C_WHITE);
    DrawRectangleRounded((Rectangle){lx, y4 + 102, 60, 22}, 0.6f, 6, C_WHITE);
    TxtC("START", lx + 30, y4 + 106, 13, C_INK);
    Txt("PAUSA", lx + 72, y4 + 103, 18, C_WHITE);
    DrawCircleV((Vector2){lx + 14, y4 + 148}, 12, C_CYAN);
    Txt("MOVER  (analógico ou direcional)", lx + 34, y4 + 138, 18, C_WHITE);
    /* combinacoes (valem para os 4 lutadores) */
    float cy = pane.y + pane.height - 78;
    Txt("Frente + forte: SOCO LONGO    Cima + forte: UPPERCUT    Agachado + golpe: RASTEIRA", pane.x + 20, cy, 15, C_AMBER);
    Txt("Fraco > fraco > forte, acertando: COMBO    Fraco + forte juntos, colado: AGARRÃO", pane.x + 20, cy + 22, 15, C_AMBER);
    Txt("Agarrado? Fraco + forte juntos: ESCAPA    Para trás: DEFENDE    Frente 2x: DASH", pane.x + 20, cy + 44, 15, C_DIM);
    /* ---- teclado */
    Rectangle kp = {780, 92, 460, 470};
    DrawRectangleRounded(kp, 0.06f, 6, (Color){12, 14, 30, 235});
    DrawRectangleRoundedLinesEx(kp, 0.06f, 6, 2, Fade(C_CYAN, 0.6f));
    Txt("TECLADO", kp.x + 20, kp.y + 14, 22, C_CYAN);
    static const char *ACT[9] = {"Mover", "Pular", "Agachar", "Soco (fraco)", "Chute (forte)", "Dash", "Especial", "Agarrão", "Pausa"};
    static const char *K1[9] = {"A / D  ou  SETAS", "W  ou  SETA CIMA", "S  ou  SETA BAIXO", "J  ou  Z", "K  ou  X", "2x para frente (D D)", "L  ou  C", "J + K  ou  Z + X", "P  ou  ESC"};
    static const char *KP1[9] = {"A / D", "W", "S", "J", "K", "D D", "L", "J + K", "P"};
    static const char *KP2[9] = {"SETAS", "SETA CIMA", "SETA BAIXO", "1 (num.)", "2 (num.)", "SETA 2x", "3 (num.)", "1 + 2 (num.)", "P"};
    Txt("1 JOGADOR x CPU", kp.x + 20, kp.y + 50, 16, C_AMBER);
    for (int i = 0; i < 9; i++)
    {
        float y = kp.y + 74 + i * 19;
        Txt(ACT[i], kp.x + 20, y, 15, ACT[i][0] == 'D' ? C_CYAN : C_DIM);
        Txt(K1[i], kp.x + 170, y, 15, C_WHITE);
    }
    float y0 = kp.y + 270;
    Txt("1 x 1", kp.x + 20, y0, 16, C_AMBER);
    Txt("P1", kp.x + 170, y0, 16, C_CYAN);
    Txt("P2", kp.x + 300, y0, 16, C_RED);
    for (int i = 0; i < 8; i++)
    {
        float y = y0 + 22 + i * 18;
        Txt(ACT[i], kp.x + 20, y, 15, ACT[i][0] == 'D' ? C_CYAN : C_DIM);
        Txt(KP1[i], kp.x + 170, y, 15, C_WHITE);
        Txt(KP2[i], kp.x + 300, y, 15, C_WHITE);
    }
    (void)KP2[8];
    TxtC("No 1 x 1: P1 usa o controle 1 e P2 o controle 2; sem o 2º controle, o P2 joga no teclado.", SCREEN_WIDTH / 2.0f, 586, 16, C_DIM);
    TxtC("TREINO:  F1 / SELECT caixas de colisão    F2 / L3 boneco (parado, defende, pula)    F3 / R3 volta ao meio    F4 sprites da Elira", SCREEN_WIDTH / 2.0f, 616, 16, C_GREEN);
    TxtC("F1 / SELECT também mostra as caixas em qualquer luta.", SCREEN_WIDTH / 2.0f, 640, 14, C_DIM);
    TxtC("TAB / SELECT, ESC / B ou ENTER / A: voltar", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 34, 16, C_DIM);
}
static void UpdateControls(void)
{
    if (scT > 0.15f && (ControlsKeyP() || NavBackP() || NavOkP())) { iafScreen = ctrlBack; scT = 0; }
}

/* ------------------------------------------------------------------ tela de modo */
static const char *MODE_TXT[3] = {"1 JOGADOR x CPU", "1 x 1  (VERSUS)", "TREINO"};
static const char *MODE_SUB[3] = {"Arcade: enfrente as outras três inteligências, melhor de 3 rounds.",
                                  "Dois jogadores na mesma tela: controle ou teclado. Melhor de 3.",
                                  "Escolha o lutador e o boneco. Vida infinita, carga cheia e caixas (F1)."};
static const Color MODE_COL[3] = {{96, 214, 240, 255}, {230, 80, 84, 255}, {110, 220, 120, 255}};

static void DrawIafCyberCard(Rectangle r, Color accent, bool on, float tickMax)
{
    float pulse = 0.72f + 0.28f * sinf(gt * 3.2f);
    int bx = (int)r.x;
    int by = (int)r.y;
    int bw = (int)r.width;
    int bh = (int)r.height;

    /* 1. Aura / Glow externo suave em camadas (selecionado) ou sombra projetada (repouso) */
    if (on)
    {
        Rectangle glowOuter = {r.x - 10, r.y - 7, r.width + 20, r.height + 14};
        Rectangle glowInner = {r.x - 4, r.y - 4, r.width + 8, r.height + 8};
        DrawRectangleRounded(glowOuter, 0.20f, 8, Fade(accent, 0.14f + 0.05f * sinf(gt * 4.5f)));
        DrawRectangleRounded(glowInner, 0.16f, 8, Fade(accent, 0.28f));
    }
    else
    {
        Rectangle shadowRec = {r.x + 4, r.y + 5, r.width, r.height};
        DrawRectangleRounded(shadowRec, 0.14f, 8, Fade(C_INK, 0.60f));
    }

    /* 2. Base escura sci-fi com gradiente horizontal e reflexo especular superior */
    DrawRectangleRounded(r, 0.14f, 8, (Color){8, 13, 26, 246});

    Color gradLeft = on ? Fade(accent, 0.40f) : Fade(accent, 0.16f);
    Color gradRight = on ? Fade(accent, 0.08f) : Fade((Color){14, 18, 36, 255}, 0.05f);
    DrawRectangleGradientH(bx + 3, by + 2, bw - 6, bh - 4, gradLeft, gradRight);

    DrawRectangle(bx + 6, by + 3, bw - 12, (bh - 6) / 2,
                  Fade(C_WHITE, on ? 0.055f : 0.022f));

    /* 3. Feixe holografico varrendo o card quando selecionado */
    if (on)
    {
        float sweepW = 76.0f;
        float barX = r.x + fmodf(gt * 380.0f, r.width + sweepW * 2.0f) - sweepW;
        float clipStart = fmaxf(r.x + 8.0f, barX);
        float clipEnd = fminf(r.x + r.width - 8.0f, barX + sweepW);
        if (clipEnd > clipStart)
        {
            DrawRectangleGradientH((int)clipStart, by + 3, (int)(clipEnd - clipStart), bh - 6,
                                   Fade(C_WHITE, 0.0f), Fade(C_WHITE, 0.17f));
        }
    }

    /* 4. Barra lateral luminosa de energia (esquerda) */
    int stripeW = on ? 8 : 5;
    DrawRectangle(bx + 4, by + 6, stripeW + 6, bh - 12, Fade(accent, on ? 0.36f : 0.16f));
    DrawRectangle(bx + 4, by + 6, stripeW, bh - 12, on ? C_WHITE : accent);
    if (on)
    {
        DrawRectangle(bx + 5, by + 8, stripeW - 2, bh - 16, accent);
    }

    /* 5. Moldura principal e trilhos horizontais de telemetria */
    Color borderColor = on ? C_WHITE : Fade(accent, 0.62f * pulse + 0.18f);
    DrawRectangleRoundedLinesEx(r, 0.14f, 8, on ? 2.5f : 1.6f, borderColor);

    DrawLine(bx + 24, by + 4, bx + bw - 26, by + 4, Fade(accent, on ? 0.55f : 0.22f));
    DrawLine(bx + 24, by + bh - 5, bx + bw - 26, by + bh - 5, Fade(accent, on ? 0.55f : 0.22f));

    /* 6. Cantoneiras tecnologicas nos 4 cantos */
    float tickLen = on ? tickMax : (tickMax * 0.62f);
    float pad = 2.0f;
    float thick = on ? 2.5f : 2.0f;
    Color tickCol = on ? C_AMBER : accent;
    /* Superior esquerdo */
    DrawLineEx((Vector2){r.x + pad, r.y + pad},
               (Vector2){r.x + pad + tickLen, r.y + pad}, thick, tickCol);
    DrawLineEx((Vector2){r.x + pad, r.y + pad},
               (Vector2){r.x + pad, r.y + pad + tickLen}, thick, tickCol);
    /* Superior direito */
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + pad},
               (Vector2){r.x + r.width - pad - tickLen, r.y + pad}, thick, tickCol);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + pad},
               (Vector2){r.x + r.width - pad, r.y + pad + tickLen}, thick, tickCol);
    /* Inferior esquerdo */
    DrawLineEx((Vector2){r.x + pad, r.y + r.height - pad},
               (Vector2){r.x + pad + tickLen, r.y + r.height - pad}, thick, tickCol);
    DrawLineEx((Vector2){r.x + pad, r.y + r.height - pad},
               (Vector2){r.x + pad, r.y + r.height - pad - tickLen}, thick, tickCol);
    /* Inferior direito */
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + r.height - pad},
               (Vector2){r.x + r.width - pad - tickLen, r.y + r.height - pad}, thick, tickCol);
    DrawLineEx((Vector2){r.x + r.width - pad, r.y + r.height - pad},
               (Vector2){r.x + r.width - pad, r.y + r.height - pad - tickLen}, thick, tickCol);
}

/* ---- logo arcade: glifos da fonte fatiados em faixas (inclinacao + gradiente sem scissor) */
static Color LogoMix(Color a, Color b, float t)
{
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return (Color){(unsigned char)(a.r + (b.r - a.r) * t), (unsigned char)(a.g + (b.g - a.g) * t),
                   (unsigned char)(a.b + (b.b - a.b) * t), 255};
}
static float LogoAdv(const Font *f, int cp, float sc)
{
    int idx = GetGlyphIndex(*f, cp);
    float adv = f->glyphs[idx].advanceX > 0 ? (float)f->glyphs[idx].advanceX : f->recs[idx].width;
    return adv * sc + 3.0f;
}
static float LogoWidth(const Font *f, const char *s, float sc)
{
    float w = 0;
    const char *p = s;
    while (*p)
    {
        int bytes = 0;
        int cp = GetCodepointNext(p, &bytes);
        p += (bytes > 0 ? bytes : 1);
        w += LogoAdv(f, cp, sc);
    }
    return w > 3.0f ? w - 3.0f : 0.0f;
}
/* mode 0 = cor chapada; mode 1 = gradiente top/mid/bot + brilho especular em 'sweep' */
static void LogoPass(const Font *f, const char *s, float x, float y, float px, float ox, float oy,
                     int mode, Color flat, Color top, Color mid, Color bot, float sweep)
{
    const float skew = 0.20f, stepDst = 4.0f;
    float sc = px / (float)f->baseSize, pen = x;
    const char *p = s;
    while (*p)
    {
        int bytes = 0;
        int cp = GetCodepointNext(p, &bytes);
        p += (bytes > 0 ? bytes : 1);
        int idx = GetGlyphIndex(*f, cp);
        Rectangle rec = f->recs[idx];
        float gx = pen + f->glyphs[idx].offsetX * sc;
        float gy = y + f->glyphs[idx].offsetY * sc;
        float stepSrc = stepDst / sc;
        for (float sy = 0; sy < rec.height; sy += stepSrc)
        {
            float h = fminf(stepSrc, rec.height - sy);
            float dy = gy + sy * sc, dh = h * sc;
            float rowMid = dy + dh * 0.5f;
            float dx = gx + ox - (rowMid - (y + px * 0.5f)) * skew;
            Color col = flat;
            if (mode)
            {
                float t = (rowMid - (y + px * 0.18f)) / (px * 0.62f);
                col = t < 0.5f ? LogoMix(top, mid, t * 2.0f) : LogoMix(mid, bot, (t - 0.5f) * 2.0f);
                float lineX = sweep - (rowMid - y) * 0.55f;
                float k = 1.0f - fabsf(dx + rec.width * sc * 0.5f - lineX) / 34.0f;
                if (k > 0) col = LogoMix(col, C_WHITE, k * 0.9f);
            }
            DrawTexturePro(f->texture, (Rectangle){rec.x, rec.y + sy, rec.width, h},
                           (Rectangle){dx, dy + oy, rec.width * sc, dh + 0.7f}, (Vector2){0, 0}, 0, col);
        }
        pen += LogoAdv(f, cp, sc);
    }
}
static void Tri2(Vector2 a, Vector2 b, Vector2 c, Color col)
{
    DrawTriangle(a, b, c, col);
    DrawTriangle(a, c, b, col);
}
static void DrawIafTitleLogo(void)
{
    const float cx = SCREEN_WIDTH / 2.0f;
    const float px = 124.0f, ty = 56.0f;
    Font f = GetGameFont(px);
    float sc = px / (float)f.baseSize;
    const char *part0 = "RINHA DE";
    const char *part1 = "IAs";
    float w0 = LogoWidth(&f, part0, sc), wSp = LogoAdv(&f, ' ', sc), w1 = LogoWidth(&f, part1, sc);
    float total = w0 + wSp + w1;
    float x0 = cx - total / 2.0f;
    float x1 = x0 + w0 + wSp;
    float pulse = 0.5f + 0.5f * sinf(gt * 3.0f);

    /* aura quente + faixas de velocidade + linguas de fogo atras do titulo */
    for (int k = 4; k >= 1; k--)
        DrawEllipse((int)cx, 122, 480 + k * 42, 54 + k * 14, Fade((Color){255, 90, 22, 255}, 0.045f + 0.015f * pulse));
    Vector2 s1a = {cx - 520, 158}, s1b = {cx + 465, 70}, s1c = {cx + 530, 70}, s1d = {cx - 455, 158};
    Tri2(s1a, s1b, s1c, Fade((Color){210, 28, 32, 255}, 0.36f));
    Tri2(s1a, s1c, s1d, Fade((Color){210, 28, 32, 255}, 0.36f));
    DrawLineEx((Vector2){cx - 540, 174}, (Vector2){cx + 540, 82}, 2.2f, Fade(C_AMBER, 0.45f));
    DrawLineEx((Vector2){cx - 475, 184}, (Vector2){cx + 560, 106}, 1.4f, Fade((Color){255, 65, 30, 255}, 0.50f));
    DrawLineEx((Vector2){cx - 560, 138}, (Vector2){cx + 430, 58}, 1.2f, Fade((Color){255, 220, 120, 255}, 0.28f));

    /* chamas animadas subindo por tras do logo */
    for (int fl = 0; fl < 18; fl++)
    {
        float u = (fl + 0.5f) / 18.0f;
        float fx = x0 - 18.0f + u * (total + 36.0f);
        float wv1 = sinf(gt * (5.2f + (fl % 4) * 1.1f) + fl * 1.7f);
        float wv2 = cosf(gt * (7.4f + (fl % 3) * 1.3f) + fl * 2.3f);
        float edge = 1.0f - fabsf(u - 0.5f) * 0.7f;
        float fh = (66.0f + 34.0f * (0.5f + 0.5f * wv1)) * edge;
        float fw = (28.0f + 10.0f * (0.5f + 0.5f * wv2));
        float baseY = ty + 114.0f;
        float sway = wv2 * 14.0f;

        /* camada externa: vermelho-fogo */
        Tri2((Vector2){fx - fw, baseY}, (Vector2){fx + fw, baseY},
             (Vector2){fx + sway, baseY - fh - 38.0f}, Fade((Color){230, 32, 18, 255}, 0.36f));
        /* camada media: laranja vivo */
        Tri2((Vector2){fx - fw * 0.68f, baseY}, (Vector2){fx + fw * 0.68f, baseY},
             (Vector2){fx + sway * 0.75f, baseY - fh * 0.78f - 24.0f}, Fade((Color){255, 128, 24, 255}, 0.42f));
        /* nucleo: amarelo incandescente */
        Tri2((Vector2){fx - fw * 0.36f, baseY}, (Vector2){fx + fw * 0.36f, baseY},
             (Vector2){fx + sway * 0.45f, baseY - fh * 0.50f - 10.0f}, Fade((Color){255, 232, 110, 255}, 0.45f));
    }

    const char *segS[2] = {part0, part1};
    float segX[2] = {x0, x1};
    Color vinho = {110, 14, 28, 255}, vinhoDk = {64, 8, 20, 255};

    /* contorno de tinta ao redor da base e da extrusao */
    for (int q = 0; q < 2; q++)
    {
        for (int a = 0; a < 8; a++)
        {
            float ang = a * 0.7853982f;
            float ox = cosf(ang) * 4.6f, oy = sinf(ang) * 4.6f;
            LogoPass(&f, segS[q], segX[q], ty, px, ox, oy, 0, C_INK, C_INK, C_INK, C_INK, 0);
            LogoPass(&f, segS[q], segX[q], ty, px, ox + 13.5f, oy + 18.0f, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
        for (int a = 0; a < 4; a++)
        {
            float ang = a * 1.5707963f;
            LogoPass(&f, segS[q], segX[q], ty, px, 6.8f + cosf(ang) * 4.6f, 9.0f + sinf(ang) * 4.6f, 0, C_INK, C_INK, C_INK, C_INK, 0);
        }
    }
    /* extrusao 3D profunda em vinho */
    for (int q = 0; q < 2; q++)
        for (int k = 7; k >= 1; k--)
            LogoPass(&f, segS[q], segX[q], ty, px, k * 1.9f, k * 2.55f, 0, k > 4 ? vinhoDk : vinho, vinho, vinho, vinho, 0);

    /* preenchimento: 'RINHA DE' ouro -> laranja -> fogo, 'IAs' vermelho incandescente -> carmesim, com brilho varrendo */
    float sweep = fmodf(gt * 340.0f, total + 560.0f) + x0 - 280.0f;
    LogoPass(&f, part0, x0, ty, px, 0, 0, 1, C_WHITE, (Color){255, 232, 70, 255}, (Color){255, 140, 30, 255}, (Color){226, 44, 30, 255}, sweep);
    LogoPass(&f, part1, x1, ty, px, 0, 0, 1, C_WHITE, (Color){255, 128, 86, 255}, (Color){238, 38, 34, 255}, (Color){155, 12, 22, 255}, sweep);

    /* brasas incandescentes subindo ao redor e na frente do titulo */
    for (int s = 0; s < 28; s++)
    {
        float spd = 0.34f + (s % 5) * 0.09f;
        float ph = fmodf(gt * spd + s * 0.217f, 1.0f);
        float baseX = x0 - 40.0f + fmodf(s * 97.3f, total + 80.0f);
        float drift = sinf(gt * (2.6f + (s % 4) * 0.7f) + s * 1.9f) * (12.0f + (s % 3) * 6.0f);
        float ex = baseX + drift + ph * 18.0f;
        float ey = (ty + 148.0f) - ph * 158.0f;
        float fade = sinf(ph * 3.14159f);
        if (fade < 0.05f) continue;
        float sz = (2.4f + (s % 4) * 1.1f) * (0.6f + 0.5f * fade);
        Color ember = (s % 3 == 0) ? (Color){255, 238, 120, 255}
                    : ((s % 3 == 1) ? (Color){255, 130, 32, 255}
                                    : (Color){245, 52, 26, 255});
        /* rastro quente inclinado da brasa */
        DrawLineEx((Vector2){ex - 4.0f, ey + 8.0f + sz}, (Vector2){ex, ey}, sz * 0.75f, Fade(ember, fade * 0.42f));
        /* halo da brasa */
        DrawCircleV((Vector2){ex, ey}, sz * 1.7f, Fade((Color){255, 90, 20, 255}, fade * 0.28f));
        /* nucleo brilhante */
        DrawRectanglePro((Rectangle){ex, ey, sz * 1.6f, sz * 1.1f}, (Vector2){sz * 0.8f, sz * 0.55f}, -28.0f, Fade(ember, fade * 0.95f));
    }
}

static Rectangle ModeBtnRect(int i)
{
    return (Rectangle){SCREEN_WIDTH / 2.0f - 250.0f, 240.0f + i * 94.0f, 500.0f, 76.0f};
}
static Rectangle ModeVolRect(int k)
{
    return (Rectangle){SCREEN_WIDTH / 2.0f - 250.0f + k * 258.0f, 540.0f, 242.0f, 46.0f};
}

static void DrawMode(void)
{
    DrawBackdrop(modeSel < 3 ? MODE_COL[modeSel] : C_AMBER);
    DrawIafTitleLogo();

    float pulse = 0.72f + 0.28f * sinf(gt * 3.2f);
    float slide = 3.0f + 2.4f * sinf(gt * 9.0f);

    for (int i = 0; i < 3; i++)
    {
        Rectangle r = ModeBtnRect(i);
        bool on = i == modeSel;
        Color c = MODE_COL[i];

        DrawIafCyberCard(r, c, on, 14.0f);

        /* Divisoria interna sutil entre titulo e subtitulo */
        DrawLine((int)r.x + 28, (int)r.y + 45, (int)(r.x + r.width - 28), (int)r.y + 45,
                 Fade(c, on ? 0.35f : 0.14f));

        /* Chevrons animados (focado) ou marcador geometrico (repouso) */
        if (on)
        {
            Txt(">>", r.x + 20 + slide, r.y + 14, 21, C_AMBER);
            Txt("<", r.x + r.width - 32 - slide * 0.6f, r.y + 14, 21, Fade(c, 0.95f));
        }
        else
        {
            DrawRectangle((int)(r.x + r.width - 20), (int)(r.y + 21), 5, 5, Fade(c, 0.55f * pulse));
        }

        /* Titulo com sombra profunda e halo luminoso */
        float cx = r.x + r.width / 2.0f + (on ? 2.0f : 0.0f);
        TxtC(MODE_TXT[i], cx + 2, r.y + 12, 28, Fade(C_INK, 0.90f));
        if (on)
        {
            TxtC(MODE_TXT[i], cx - 1, r.y + 10, 28, Fade(c, 0.42f));
            TxtC(MODE_TXT[i], cx + 1, r.y + 10, 28, Fade(c, 0.42f));
        }
        TxtC(MODE_TXT[i], cx, r.y + 10, 28, on ? C_WHITE : (Color){210, 230, 242, 235});

        /* Subtitulo com sombra para legibilidade nitida */
        TxtC(MODE_SUB[i], r.x + r.width / 2.0f + 1, r.y + 53, 14, Fade(C_INK, 0.85f));
        TxtC(MODE_SUB[i], r.x + r.width / 2.0f, r.y + 52, 14,
             on ? c : (Color){185, 200, 220, 210});
    }

    for (int k = 0; k < 2; k++)
    { /* volume do modo: 3 = musica, 4 = efeitos; A/D ou setas ajustam */
        Rectangle r = ModeVolRect(k);
        bool on = modeSel == 3 + k;
        int lvl = k == 0 ? iafMusLvl : iafSfxLvl;
        const char *vLabel = (k == 0) ? "MÚSICA" : "EFEITOS";

        DrawIafCyberCard(r, C_AMBER, on, 11.0f);

        if (on)
        {
            Txt(">>", r.x + 12 + slide * 0.35f, r.y + 15, 14, C_AMBER);
        }

        float lblX = r.x + (on ? 31.0f : 16.0f);
        Txt(vLabel, lblX + 1, r.y + 16, 16, Fade(C_INK, 0.85f));
        Txt(vLabel, lblX, r.y + 15, 16, on ? C_WHITE : (Color){210, 225, 238, 225});

        Txt("<", r.x + 98, r.y + 13, 19, (on && lvl > 0) ? C_WHITE : (lvl > 0 ? Fade(C_AMBER, 0.75f) : Fade(C_DIM, 0.45f)));
        for (int b = 0; b < IAF_VOL_LVL_MAX; b++)
        {
            float h = 8.0f + b * 1.8f;
            Rectangle bar = {r.x + 114.0f + b * 10.0f, r.y + 35.0f - h, 7.0f, h};
            bool lit = (b < lvl);
            Color barCol = lit ? (on ? C_AMBER : Fade(C_AMBER, 0.65f)) : Fade(C_DIM, 0.28f);
            DrawRectangleRec(bar, barCol);
            if (lit && on)
            {
                DrawRectangleLines((int)bar.x, (int)bar.y, (int)bar.width, (int)bar.height, Fade(C_WHITE, 0.40f));
            }
        }
        Txt(">", r.x + 218, r.y + 13, 19, (on && lvl < IAF_VOL_LVL_MAX) ? C_WHITE : (lvl < IAF_VOL_LVL_MAX ? Fade(C_AMBER, 0.75f) : Fade(C_DIM, 0.45f)));
    }
    TxtC("W/S ou SETAS: escolher    A/D: volume    ENTER / A: confirmar    TAB / SELECT: controles    ESC / B: voltar ao menu", SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 30, 16, C_DIM);
}
static void UpdateMode(void)
{
    Vector2 vm = GetVirtualMouse();
    bool mouseMoved = (vm.x != arMouseLast.x || vm.y != arMouseLast.y);
    arMouseLast = vm;
    bool mouseClick = (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT));
    bool mouseConfirm = false;

    for (int i = 0; i < 3; i++)
    {
        if (CheckCollisionPointRec(vm, ModeBtnRect(i)))
        {
            if (mouseMoved && modeSel != i) { modeSel = i; PlaySfx(SFX_MOVE); }
            if (mouseClick) { modeSel = i; mouseConfirm = true; }
        }
    }
    for (int k = 0; k < 2; k++)
    {
        Rectangle r = ModeVolRect(k);
        if (CheckCollisionPointRec(vm, r))
        {
            if (mouseMoved && modeSel != 3 + k) { modeSel = 3 + k; PlaySfx(SFX_MOVE); }
            if (mouseClick)
            {
                modeSel = 3 + k;
                int *lvl = (k == 0) ? &iafMusLvl : &iafSfxLvl;
                int nv = *lvl;
                Rectangle decRec = {r.x + 92.0f, r.y + 6.0f, 20.0f, 34.0f};
                Rectangle incRec = {r.x + 214.0f, r.y + 6.0f, 22.0f, 34.0f};
                if (CheckCollisionPointRec(vm, decRec)) nv = (int)Clamp((float)(*lvl - 1), 0.0f, (float)IAF_VOL_LVL_MAX);
                else if (CheckCollisionPointRec(vm, incRec)) nv = (int)Clamp((float)(*lvl + 1), 0.0f, (float)IAF_VOL_LVL_MAX);
                else
                {
                    for (int b = 0; b < IAF_VOL_LVL_MAX; b++)
                    {
                        Rectangle barHit = {r.x + 112.0f + b * 10.0f, r.y + 6.0f, 10.0f, 34.0f};
                        if (CheckCollisionPointRec(vm, barHit)) { nv = b + 1; break; }
                    }
                }
                if (nv != *lvl) { *lvl = nv; PlaySfx(SFX_MOVE); }
                return;
            }
        }
    }

    if (NavUpP()) modeSel = (modeSel + 4) % 5;
    if (NavDownP()) modeSel = (modeSel + 1) % 5;
    if (modeSel >= 3 && !mouseConfirm)
    { /* faixa de volume: esquerda/direita mudam o nivel; o efeito de menu toca no volume novo */
        int *lvl = modeSel == 3 ? &iafMusLvl : &iafSfxLvl;
        int d = (NavRightP() ? 1 : 0) - (NavLeftP() ? 1 : 0);
        int nv = (int)Clamp((float)(*lvl + d), 0.0f, (float)IAF_VOL_LVL_MAX);
        if (nv != *lvl) { *lvl = nv; PlaySfx(SFX_MOVE); }
        return;
    }
    if (NavLeftP()) modeSel = (modeSel + 2) % 3;
    if (NavRightP()) modeSel = (modeSel + 1) % 3;
    if ((scT > 0.15f && NavOkP()) || mouseConfirm)
    {
        versusMode = modeSel == 1;
        trainMode = modeSel == 2;
        trainPick = 0;
        soloPick = 0;
        soloReadyT = 0;
        showBoxes = trainMode; /* no treino as caixas ja comecam ligadas */
        if (versusMode)
        {
            cpu[0] = cpu[1] = false;
            readyP[0] = readyP[1] = false;
            readyT = 0;
            selP[0] = 0; selP[1] = 1;
        }
        else { cpu[0] = false; cpu[1] = true; }
        iafScreen = SC_SELECT;
        scT = 0;
    }
}

/* ------------------------------------------------------------------ 1 x 1: selecao de lutadores */
static void DrawSelectVs(void) { DrawSelectScreen(true); }
static void UpdateSelectVs(float dt)
{
    if (IsKeyPressed(KEY_ESCAPE) || (!readyP[0] && !readyP[1] && (PadPressed(0, VB_BACK) || PadPressed(1, VB_BACK))))
    {
        iafScreen = SC_MODE;
        scT = 0;
        return;
    }

    bool wasReady0 = readyP[0];
    Vector2 m = GetVirtualMouse();
    bool moved = (m.x != arMouseLast.x || m.y != arMouseLast.y);
    arMouseLast = m;
    int targetP = !readyP[0] ? 0 : (!readyP[1] ? 1 : -1);

    for (int i = 0; i < SEL_GRID_SLOTS; i++)
    {
        if (CheckCollisionPointRec(m, GridCell(i)))
        {
            int ch = SLOT_CHAR[i];
            if (ch >= 0 && ch < CH_N && targetP >= 0)
            {
                if (moved && selP[targetP] != ch) { selP[targetP] = ch; PlaySfx(SFX_MOVE); }
                if (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
                {
                    selP[targetP] = ch;
                    readyP[targetP] = true;
                    PlaySfx(SFX_OK);
                }
            }
            else if ((ch < 0 || ch >= CH_N) && scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                PlaySfx(SFX_DENY);
            }
        }
    }
    if (targetP >= 0 && CheckCollisionPointRec(m, RandomSlotRect()))
    {
        if (moved && selP[targetP] != SEL_RANDOM) { selP[targetP] = SEL_RANDOM; PlaySfx(SFX_MOVE); }
        if (scT > 0.15f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            selP[targetP] = GetRandomValue(0, CH_N - 1);
            readyP[targetP] = true;
            if (targetP == 0 && !readyP[1]) selP[1] = SEL_RANDOM;
            PlaySfx(SFX_OK);
        }
    }

    /* P2: controle 2 / setas+numpad sempre funcionam; sem 2o controle, apos o 1P confirmar o controle 1/WASD tambem escolhe o 2P */
    bool p1FallbackToP2 = wasReady0 && !padNow[1].on;
    if (!readyP[1])
    {
        if (PlayerNavP(1, PN_LEFT) || (p1FallbackToP2 && PlayerNavP(0, PN_LEFT))) selP[1] = SelMove(selP[1], -1, 0);
        if (PlayerNavP(1, PN_RIGHT) || (p1FallbackToP2 && PlayerNavP(0, PN_RIGHT))) selP[1] = SelMove(selP[1], 1, 0);
        if (PlayerNavP(1, PN_UP) || (p1FallbackToP2 && PlayerNavP(0, PN_UP))) selP[1] = SelMove(selP[1], 0, -1);
        if (PlayerNavP(1, PN_DOWN) || (p1FallbackToP2 && PlayerNavP(0, PN_DOWN))) selP[1] = SelMove(selP[1], 0, 1);
        bool p2Ok = IsKeyPressed(KEY_KP_1) || IsKeyPressed(KEY_KP_ENTER) || PadPressed(1, VB_JUMP) || PadPressed(1, VB_START) ||
                    (wasReady0 && (IsKeyPressed(KEY_ENTER) && !AltDown())) || (p1FallbackToP2 && PlayerNavP(0, PN_OK));
        if (scT > 0.15f && p2Ok)
        {
            if (selP[1] == SEL_RANDOM) { selP[1] = GetRandomValue(0, CH_N - 1); readyP[1] = true; }
            else if (selP[1] >= 0 && selP[1] < CH_N) readyP[1] = true;
        }
    }
    else if (PlayerNavP(1, PN_UNDO) || (p1FallbackToP2 && PlayerNavP(0, PN_UNDO)))
    {
        readyP[1] = false;
    }

    if (!wasReady0 && !readyP[0])
    {
        if (PlayerNavP(0, PN_LEFT)) selP[0] = SelMove(selP[0], -1, 0);
        if (PlayerNavP(0, PN_RIGHT)) selP[0] = SelMove(selP[0], 1, 0);
        if (PlayerNavP(0, PN_UP)) selP[0] = SelMove(selP[0], 0, -1);
        if (PlayerNavP(0, PN_DOWN)) selP[0] = SelMove(selP[0], 0, 1);
        bool p1Ok = PlayerNavP(0, PN_OK) || (IsKeyPressed(KEY_ENTER) && !AltDown());
        if (scT > 0.15f && p1Ok)
        {
            if (selP[0] == SEL_RANDOM)
            {
                selP[0] = GetRandomValue(0, CH_N - 1);
                readyP[0] = true;
                if (!padNow[1].on && !readyP[1]) selP[1] = SEL_RANDOM;
            }
            else if (selP[0] >= 0 && selP[0] < CH_N) readyP[0] = true;
        }
    }
    else if (wasReady0 && !readyP[1] && PlayerNavP(0, PN_UNDO))
    {
        readyP[0] = false;
    }

    if (readyP[0] && readyP[1])
    {
        readyT += dt;
        if (readyT > 0.7f)
        {
            playerCh = selP[0];
            ladderPos = 0;
            ladder[0] = selP[1];
            OpenArenaSelect();
            readyT = 0;
        }
    }
    else readyT = 0;
}

/* ------------------------------------------------------------------ 1 x 1: vencedor */
static const char *RES_OPT[3] = {"REVANCHE", "TROCAR LUTADORES", "MENU DO MODO"};
static void DrawResultVs(void)
{
    int w = wins[0] >= 2 ? 0 : 1;
    Fighter *fw = &fz[w], *fl = &fz[1 - w];
    Color c = FCol(fw);
    Color pCol = (w == 0) ? C_CYAN : C_RED;

    DrawBackdrop(c);

    /* 1. Titulo Arcade 3D em chamas ('1P VENCE!' ou '2P VENCE!') */
    Color p0Top = (w == 0) ? (Color){230, 252, 255, 255} : (Color){255, 160, 150, 255};
    Color p0Mid = (w == 0) ? C_CYAN                      : (Color){240, 64, 68, 255};
    Color p0Bot = (w == 0) ? (Color){36, 110, 220, 255}  : (Color){155, 14, 28, 255};
    DrawIafResultTitleLogo(w == 0 ? "1P" : "2P", "VENCE!", 82.0f, 18.0f, false, p0Top, p0Mid, p0Bot);

    /* 2. Palco sci-fi a esquerda com o vencedor em ST_WIN e o perdedor em ST_KO (preservando g_altPal) */
    DrawResultStage(fw->ch, fw->alt, w == 0 ? "1P" : "2P", pCol,
                    fl->ch, fl->alt, true, false, false);

    /* 3. Placar compacto a direita */
    Rectangle scoreRec = {752.0f, 132.0f, 488.0f, 62.0f};
    DrawResultScoreboard(scoreRec, fz[0].ch, "1P", C_CYAN, wins[0], fz[1].ch, "2P", C_RED, wins[1], pCol);

    /* 4. Caixa de frase de vitoria limpa com texto grande */
    Rectangle quoteRec = {752.0f, 210.0f, 488.0f, 212.0f};
    DrawResultQuoteCard(quoteRec, fw->ch, fw->alt, w == 0 ? "1P  //  VERSUS" : "2P  //  VERSUS", false);

    /* 5. Botoes de acao compactos (DrawIafCyberCard) */
    const char *emptySubs[3] = {"", "", ""};
    const Color cols[3] = {C_CYAN, C_AMBER, C_RED};
    DrawResultActionButtons(RES_OPT, emptySubs, cols);

    TxtC("W/S, SETAS, CONTROLE ou MOUSE: escolher    ENTER / A: confirmar    ESC / B: seleção",
         SCREEN_WIDTH / 2.0f, SCREEN_HEIGHT - 24, 14, C_DIM);
}
static void UpdateResultVs(void)
{
    if (NavUpP() || NavLeftP()) resSel = (resSel + 2) % 3;
    if (NavDownP() || NavRightP()) resSel = (resSel + 1) % 3;

    bool ok = (scT >= 0.6f && NavOkP());
    Vector2 m = GetVirtualMouse();
    bool moved = (m.x != arMouseLast.x || m.y != arMouseLast.y);
    arMouseLast = m;
    for (int i = 0; i < 3; i++)
    {
        if (CheckCollisionPointRec(m, ResultBtnRect(i)))
        {
            if (moved && resSel != i) resSel = i;
            if (scT >= 0.6f && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) { resSel = i; ok = true; }
        }
    }

    if (scT >= 0.6f && NavBackP())
    {
        readyP[0] = readyP[1] = false;
        readyT = 0;
        iafScreen = SC_SELECT;
        scT = 0;
        return;
    }
    if (!ok) return;
    if (resSel == 0) { iafScreen = SC_VERSUS; }                                                    /* revanche: mesmos lutadores */
    else if (resSel == 1) { readyP[0] = readyP[1] = false; readyT = 0; iafScreen = SC_SELECT; } /* trocar lutadores */
    else { iafScreen = SC_MODE; }
    scT = 0;
}

/* Limpa residuos de recorte (pixels semitransparentes, halo cinza e pixels orfaos)
   e endurece o contorno escuro externo dos atlas de pixel art (Elira e Gravinho). */
static Texture2D LoadFighterAtlasClean(const char *path)
{
    if (!FileExists(path)) return (Texture2D){0};
    Image img = LoadImage(path);
    if (!img.data) return (Texture2D){0};
    ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    int w = img.width, h = img.height;
    Color *px = (Color *)img.data;

    /* 0. Fecha fendas transparentes de 1 px presas dentro do corpo do sprite
          (horizontais, verticais e diagonais de 45 graus presentes no atlas original) */
    Color *orig = (Color *)malloc((size_t)w * (size_t)h * sizeof(Color));
    if (orig)
    {
        memcpy(orig, px, (size_t)w * (size_t)h * sizeof(Color));
        for (int y = 1; y < h - 1; y++)
        {
            for (int x = 1; x < w - 1; x++)
            {
                int i = y * w + x;
                if (orig[i].a >= 55) continue;
                bool u = orig[i - w].a > 200;
                bool d = orig[i + w].a > 200;
                bool l = orig[i - 1].a > 200;
                bool r = orig[i + 1].a > 200;
                bool ul = orig[i - w - 1].a > 200;
                bool ur = orig[i - w + 1].a > 200;
                bool dl = orig[i + w - 1].a > 200;
                bool dr = orig[i + w + 1].a > 200;

                bool pinOrDiag = (u && d && l && r);
                bool vBridge = (u && d) && ((ul && dl) || (ur && dr));
                bool hBridge = (l && r) && ((ul && ur) || (dl && dr));

                if (pinOrDiag)
                {
                    Color a = orig[i - w], b = orig[i + w], c = orig[i - 1], e = orig[i + 1];
                    px[i] = (Color){(unsigned char)(((int)a.r + b.r + c.r + e.r) / 4),
                                    (unsigned char)(((int)a.g + b.g + c.g + e.g) / 4),
                                    (unsigned char)(((int)a.b + b.b + c.b + e.b) / 4), 255};
                }
                else if (vBridge)
                {
                    Color a = orig[i - w], b = orig[i + w];
                    px[i] = (Color){(unsigned char)(((int)a.r + b.r) / 2),
                                    (unsigned char)(((int)a.g + b.g) / 2),
                                    (unsigned char)(((int)a.b + b.b) / 2), 255};
                }
                else if (hBridge)
                {
                    Color a = orig[i - 1], b = orig[i + 1];
                    px[i] = (Color){(unsigned char)(((int)a.r + b.r) / 2),
                                    (unsigned char)(((int)a.g + b.g) / 2),
                                    (unsigned char)(((int)a.b + b.b) / 2), 255};
                }
            }
        }
        free(orig);
    }

    /* 1. Zera apenas poeira quase invisivel (c.a < 55) na borda externa;
          NUNCA apaga pixels internos cercados por pixels solidos (evita rasgos no torso/ombro) */
    for (int y = 1; y < h - 1; y++)
    {
        for (int x = 1; x < w - 1; x++)
        {
            int i = y * w + x;
            Color c = px[i];
            if (c.a == 0) continue;
            bool adjEmpty = (px[i - 1].a < 55 || px[i + 1].a < 55 ||
                             px[i - w].a < 55 || px[i + w].a < 55);
            if (!adjEmpty)
            {
                /* Pixel interno: garante opacidade solida se nao for efeito colorido suave */
                if (c.a >= 80) px[i].a = 255;
                continue;
            }
            unsigned char mn = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
            unsigned char mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
            if (c.a < 55 || (c.a < 195 && (mx - mn) <= 44))
            {
                px[i] = (Color){0, 0, 0, 0};
            }
        }
    }

    /* 2. Remove halo cinza/branco externo e filetes/espinhos soltos na borda (2 passes)
          Sem comer armadura branca solida (c.a == 255 com n4 >= 3) */
    unsigned char *rem = (unsigned char *)malloc((size_t)w * (size_t)h);
    if (rem)
    {
        for (int pass = 0; pass < 2; pass++)
        {
            int removed = 0;
            memset(rem, 0, (size_t)w * (size_t)h);
            for (int y = 1; y < h - 1; y++)
            {
                for (int x = 1; x < w - 1; x++)
                {
                    int i = y * w + x;
                    Color c = px[i];
                    if (c.a == 0) continue;
                    int n4 = (px[i - 1].a > 0) + (px[i + 1].a > 0) +
                             (px[i - w].a > 0) + (px[i + w].a > 0);
                    if (n4 == 4) continue;

                    unsigned char mn = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
                    unsigned char mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
                    bool neutral = (mx - mn) <= 40;

                    /* Remove apenas:
                       - pixels orfaos isolados (n4 <= 1) neutros
                       - filetes finos cinzas (n4 <= 2 com mx <= 220, nunca comendo branco puro opaco da armadura!)
                       - qualquer pixel neutro semitransparente (c.a < 252) na borda */
                    if ((n4 <= 1 && neutral && mn >= 38) ||
                        (n4 <= 2 && neutral && mn >= 52 && mx <= 220) ||
                        (neutral && mn >= 55 && c.a < 252))
                    {
                        rem[i] = 1;
                        removed++;
                    }
                }
            }
            for (int i = 0; i < w * h; i++)
            {
                if (rem[i]) px[i] = (Color){0, 0, 0, 0};
            }
            if (removed == 0) break;
        }
        free(rem);
    }

    /* 3. Endurece o contorno escuro externo (alpha 255 solido em C_INK) */
    for (int y = 1; y < h - 1; y++)
    {
        for (int x = 1; x < w - 1; x++)
        {
            int i = y * w + x;
            Color c = px[i];
            if (c.a == 0) continue;
            bool adjTrans = (px[i - 1].a == 0 || px[i + 1].a == 0 ||
                             px[i - w].a == 0 || px[i + w].a == 0);
            if (!adjTrans) continue;
            unsigned char mn = c.r < c.g ? (c.r < c.b ? c.r : c.b) : (c.g < c.b ? c.g : c.b);
            unsigned char mx = c.r > c.g ? (c.r > c.b ? c.r : c.b) : (c.g > c.b ? c.g : c.b);
            if ((mx - mn) <= 42 && mx <= 185)
            {
                px[i] = C_INK; /* contorno escuro 100% opaco e uniforme */
            }
            else if (c.a > 170)
            {
                px[i].a = 255;
            }
        }
    }

    Texture2D t = LoadTextureFromImage(img);
    UnloadImage(img);
    if (t.id) SetTextureFilter(t, TEXTURE_FILTER_POINT);
    return t;
}

/* ------------------------------------------------------------------ interface com o jogo (iafight.h) */
static bool iafLoaded = false;

void IafEnter(GameState *game)
{
    if (!iafLoaded)
    {
        texElira = LoadFighterAtlasClean(IAF_ELIRA_ATLAS);
        texElira2 = LoadFighterAtlasClean(IAF_ELIRA_ATLAS_V2); /* sprites novos (modo de teste); sem o arquivo, id = 0 */
        texClaudinho = LoadTexture(IAF_CLAUDINHO_ATLAS);
        SetTextureFilter(texClaudinho, TEXTURE_FILTER_POINT); /* pixel art: sem suavizar */
        texGrav = LoadFighterAtlasClean(IAF_GRAV_ATLAS); /* sem o arquivo, id = 0 e volta o desenho antigo */
        texCodinho = LoadFighterAtlasClean(IAF_CODINHO_ATLAS);
        if (FileExists(IAF_IARA_ATLAS))
        { /* agua translucida: sem a limpeza de alfa dos outros atlas; POINT: pixel da arte nitido */
            texIara = LoadTexture(IAF_IARA_ATLAS);
            SetTextureFilter(texIara, TEXTURE_FILTER_POINT);
        }
        if (FileExists(IAF_AURA67_ATLAS))
        { /* glitch e brilho translucidos: sem a limpeza de alfa; POINT: pixel da arte nitido */
            texAura = LoadTexture(IAF_AURA67_ATLAS);
            SetTextureFilter(texAura, TEXTURE_FILTER_POINT);
        }
        if (FileExists(IAF_LIA_ATLAS))
        { /* POINT: pixel da arte nitido */
            texLia = LoadTexture(IAF_LIA_ATLAS);
            SetTextureFilter(texLia, TEXTURE_FILTER_POINT);
        }
        if (FileExists(IAF_PROFUNDINHO_ATLAS))
        { /* POINT: pixel da arte nitido */
            texProf = LoadTexture(IAF_PROFUNDINHO_ATLAS);
            SetTextureFilter(texProf, TEXTURE_FILTER_POINT);
        }
        ArenaLoadAssets();
        ArenaBakePreviews();
        LoadIafAudio();
        iafLoaded = true;
    }
    cpu[0] = false;
    cpu[1] = true;
    paused = false;
    for (int i = 0; i < IAF_PADS; i++)
    { /* sincroniza: um botao ainda apertado no menu principal nao vale como clique aqui */
        ReadPadRaw(i, &padNow[i]);
        padPrev[i] = padNow[i];
        padKnown[i] = padNow[i].on;
    }
    iafScreen = SC_MODE;
    scT = 0;
    game->screen = SCREEN_IAFIGHT;
}

void IafUpdate(GameState *game, float dt)
{
    if (dt > 1 / 30.0f) dt = 1 / 30.0f;
    gt += dt;
    scT += dt;
    PollPads(dt);
    iafMuted = game->musicMuted;
    /* estado antes da atualizacao: mudou cursor = som de mover; mudou de tela/confirmou = som de confirmar */
    IafScreen pScr = iafScreen;
    int pSel = sel, pMode = modeSel, pS0 = selP[0], pS1 = selP[1], pRes = resSel, pAr = arSel;
    int pTP = trainPick, pSP = soloPick;
    float pSR = soloReadyT;
    bool pR0 = readyP[0], pR1 = readyP[1];
    switch (iafScreen)
    {
    case SC_MODE:
        if (ControlsKeyP()) { OpenControls(); break; }
        if (NavBackP()) { UpdateIafMusic(-1); game->screen = SCREEN_TITLE; return; }
        UpdateMode();
        break;
    case SC_CONTROLS: UpdateControls(); break;
    case SC_SELECT:
        if (ControlsKeyP()) { OpenControls(); break; }
        if (versusMode) { UpdateSelectVs(dt); break; }
        if (NavBackP())
        {
            if (soloReadyT > 0) { soloReadyT = 0; }
            else if (trainMode && trainPick == 1) { trainPick = 0; sel = playerCh; } /* volta a escolher o 1P */
            else if (!trainMode && soloPick == 1) { soloPick = 0; sel = playerCh; } /* volta a escolher o 1P */
            else { iafScreen = SC_MODE; scT = 0; }
            break;
        }
        UpdateSelect(dt);
        break;
    case SC_ARENA:
        if (ControlsKeyP()) { OpenControls(); break; }
        UpdateArenaSelect(dt);
        break;
    case SC_VERSUS:
        if (NavOkP() || scT > 2.6f) { StartMatch(); iafScreen = SC_FIGHT; scT = 0; }
        else if (NavBackP()) OpenArenaSelect();
        break;
    case SC_FIGHT: UpdateFight(game, dt); break;
    case SC_RESULT:
        if (versusMode) UpdateResultVs();
        else UpdateResultSolo(false);
        break;
    case SC_FINAL:
        UpdateResultSolo(true);
        break;
    }
    bool justLocked = (readyP[0] && !pR0) || (readyP[1] && !pR1) || (trainPick != pTP) || (soloPick != pSP) || (soloReadyT > 0 && pSR <= 0);
    if (!justLocked && (sel != pSel || modeSel != pMode || selP[0] != pS0 || selP[1] != pS1 || resSel != pRes || arSel != pAr)) PlaySfx(SFX_MOVE);
    if ((iafScreen != pScr && pScr != SC_FIGHT && iafScreen != SC_FIGHT) || (readyP[0] && !pR0) || (readyP[1] && !pR1)) PlaySfx(SFX_OK);
    UpdateIafMusic(iafScreen == SC_FIGHT ? 1 : 0);
}

void IafDraw(void)
{
    ClearBackground(C_BG);
    switch (iafScreen)
    {
    case SC_MODE: DrawMode(); break;
    case SC_CONTROLS: DrawControls(); break;
    case SC_SELECT: if (versusMode) DrawSelectVs(); else DrawSelect(); break;
    case SC_ARENA: DrawArenaSelect(); break;
    case SC_VERSUS: DrawVersus(); break;
    case SC_FIGHT: DrawFight(); break;
    case SC_RESULT: if (versusMode) DrawResultVs(); else IafDrawResult(false); break;
    case SC_FINAL: IafDrawResult(true); break;
    }
    DrawPadStatus(iafScreen != SC_FIGHT);
}

bool IafPadWantsEnter(void)
{ /* START ou A em qualquer controle abre o modo a partir do menu principal */
    for (int i = 0; i < IAF_PADS; i++)
        if (IsGamepadAvailable(i) && (IsGamepadButtonPressed(i, GAMEPAD_BUTTON_MIDDLE_RIGHT) || IsGamepadButtonPressed(i, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))) return true;
    return false;
}

void IafUnload(void)
{
    if (iafLoaded) { UnloadTexture(texElira); if (texElira2.id) UnloadTexture(texElira2); texElira2 = (Texture2D){0}; if (texClaudinho.id) UnloadTexture(texClaudinho); texClaudinho = (Texture2D){0}; if (texGrav.id) UnloadTexture(texGrav); texGrav = (Texture2D){0}; if (texCodinho.id) UnloadTexture(texCodinho); texCodinho = (Texture2D){0}; if (texIara.id) UnloadTexture(texIara); texIara = (Texture2D){0}; if (texAura.id) UnloadTexture(texAura); texAura = (Texture2D){0}; if (texLia.id) UnloadTexture(texLia); texLia = (Texture2D){0}; if (texProf.id) UnloadTexture(texProf); texProf = (Texture2D){0}; ArenaUnloadAssets(); UnloadIafAudio(); }
    iafLoaded = false;
}
