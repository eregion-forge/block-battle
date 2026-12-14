// Block Brawl - a tiny 2D fighting game compiled to WebAssembly (no libc).
typedef unsigned int u32;
typedef unsigned char u8;
#define EXPORT(n) __attribute__((export_name(n)))
#define W 400
#define H 225
#define GY 206
#define HORIZON 172

void *memset(void *d, int c, unsigned long n) { u8 *p = d; while (n--) *p++ = (u8)c; return d; }
void *memcpy(void *d, const void *s, unsigned long n) { u8 *p = d; const u8 *q = s; while (n--) *p++ = *q++; return d; }

static u32 fb[W * H], bg[W * H];
static u32 C(u32 h) { return 0xFF000000u | ((h & 0xFF) << 16) | (h & 0xFF00) | ((h >> 16) & 0xFF); }
static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static u32 adj(u32 c, int d) {
  int r = cl((int)(c & 255) + d), g = cl((int)((c >> 8) & 255) + d), b = cl((int)((c >> 16) & 255) + d);
  return 0xFF000000u | (b << 16) | (g << 8) | r;
}
static u32 mul(u32 c, int k) { // k/256
  int r = (c & 255) * k >> 8, g = ((c >> 8) & 255) * k >> 8, b = ((c >> 16) & 255) * k >> 8;
  return 0xFF000000u | (cl(b) << 16) | (cl(g) << 8) | cl(r);
}
static u32 hs(u32 x) { x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16; return x; }
static u32 rs = 2463534242U;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static float fab(float x) { return x < 0 ? -x : x; }

static void pset(int x, int y, u32 c) { if ((unsigned)x < W && (unsigned)y < H) fb[y * W + x] = c; }
static void rect(int x, int y, int w, int h, u32 c) {
  for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) pset(i, j, c);
}
static void darken(int x, int y, int k) { if ((unsigned)x < W && (unsigned)y < H) fb[y * W + x] = mul(fb[y * W + x], k); }

/* ---------------- background: a pixel version of the drawing ---------------- */
typedef struct { int x0, x1, top; } MR;
static const MR mtn[] = {
  {6, 394, 132}, {14, 386, 116}, {22, 372, 100}, {30, 150, 84}, {44, 232, 70}, {130, 300, 62},
  {230, 352, 80}, {84, 212, 46}, {108, 186, 30}, {250, 300, 54}, {330, 366, 92}};
#define NM (int)(sizeof(mtn) / sizeof(mtn[0]))
static int inm(int x, int y) {
  if (y >= HORIZON) return 0;
  for (int i = 0; i < NM; i++) if (x >= mtn[i].x0 && x < mtn[i].x1 && y >= mtn[i].top) return 1;
  return 0;
}
// dirt block piles: rows from bottom, [x0,x1)
typedef struct { int x0, x1; } RW;
static const RW pileL[] = {{-11, 198}, {-11, 176}, {0, 154}, {11, 121}, {33, 99}};
static const RW pileR[] = {{334, 411}, {356, 411}};
#define BW 22
#define BH 13
static int inpile(const RW *p, int n, int x, int y, int *top, int *bx) {
  int r = (HORIZON - 1 - y) / BH;
  if (y >= HORIZON || r < 0 || r >= n) return 0;
  int off = (r & 1) ? 11 : 0;
  int b = (x - off + 44) / BW;
  int x0 = b * BW + off - 44;
  if (x0 < p[r].x0 || x0 + BW > p[r].x1) return 0;
  *top = HORIZON - (r + 1) * BH; *bx = x0;
  return 1;
}
static void build_bg(void) {
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
    u32 c;
    if (y < HORIZON) {
      int t = y * 256 / HORIZON; // paper sky
      int r = 0xbf + ((0xf6 - 0xbf) * t >> 8), g = 0xe2 + ((0xf1 - 0xe2) * t >> 8), b = 0xf2 + ((0xe2 - 0xf2) * t >> 8);
      c = C((r << 16) | (g << 8) | b);
      int top, bx;
      if (inpile(pileL, 5, x, y, &top, &bx) || inpile(pileR, 2, x, y, &top, &bx)) {
        int ly = y - top, lx = x - bx;
        u32 n = hs((u32)(x * 5 + (y / 2) * 733)) & 31;
        if (ly < 3) c = adj(C(0x74d14c), (int)(n & 15) - 8);
        else c = adj(C(0x3e302a), (int)n - 16);
        if (ly == 0 || lx == 0 || lx == BW - 1 || ly == BH - 1) c = C(0x1d1411);
        if (ly == 3 && lx > 0 && lx < BW - 1) c = C(0x2a5e1c);
      } else if (inm(x, y)) {
        u32 n = hs((u32)(x * 3 + (y / 5) * 131)) & 31;
        c = adj(C(0x8b8a88), (int)n - 16);
        if (((x + y * 2) % 7) == 0) c = adj(c, -14);
        int edge = !inm(x, y - 1) || !inm(x - 1, y) || !inm(x + 1, y);
        for (int i = 0; i < NM; i++) if (y == mtn[i].top && x >= mtn[i].x0 && x < mtn[i].x1) edge = 1;
        int lit = 0;
        for (int i = 0; i < NM; i++) if (y > mtn[i].top && y < mtn[i].top + 4 && x >= mtn[i].x0 && x < mtn[i].x1) lit = 1;
        if (lit) c = adj(c, 22);
        if (edge) c = C(0x4b4a48);
      } else {
        // a few blocky clouds
        static const int cx[] = {18, 306, 356, 236}, cy[] = {56, 40, 62, 36}, cw[] = {40, 40, 30, 34};
        for (int k = 0; k < 4; k++)
          if ((x >= cx[k] && x < cx[k] + cw[k] && y >= cy[k] + 4 && y < cy[k] + 10) ||
              (x >= cx[k] + 8 && x < cx[k] + cw[k] - 10 && y >= cy[k] && y < cy[k] + 4)) c = C(0xffffff);
      }
    } else {
      u32 n = hs((u32)(x * 13 + ((y + (x & 3)) / 6) * 977)) & 31;
      c = adj(C(0x9cdb69), (int)n - 16 - (y - HORIZON) / 4);
      if ((hs((u32)(x * 31 + y * 17)) & 63) == 0) c = C(0xeaf4d8);
      if (y == HORIZON) c = C(0x5ea83a);
    }
    bg[y * W + x] = c;
  }
}

/* ---------------- sprite parts (from the crayon drawing) ---------------- */
static const char *HEAD[17] = {
  ".......H...H", "......HH..HH", "...HHHHHHHHH", ".HHHHHHHHHHh", "HHHHHHHHHHhh",
  ".OOOOOOOOOO.", ".OWWWOOWWWO.", ".OWWWOOWWWO.", ".OOOOOOOOOO.", ".hhhSSSShhh.",
  ".SGGSSSSGGS.", ".SGKSSSSGKS.", ".SSSSSSSSSS.", ".SSRRRRRRSS.", ".SSRMMMMRSS.",
  ".sSSRRRRSSs.", "..ssssssss.."};
static const char *HEADC[17] = { // mouth closed (idle blink-free variant)
  ".......H...H", "......HH..HH", "...HHHHHHHHH", ".HHHHHHHHHHh", "HHHHHHHHHHhh",
  ".OOOOOOOOOO.", ".OWWWOOWWWO.", ".OWWWOOWWWO.", ".OOOOOOOOOO.", ".hhhSSSShhh.",
  ".SGGSSSSGGS.", ".SGKSSSSGKS.", ".SSSSSSSSSS.", ".SSSSSSSSSS.", ".SSSRRRRSSS.",
  ".sSSSSSSSSs.", "..ssssssss.."};
static const char *TORSO[11] = {
  "KKKSSSSKKK", "KkKESSEKkK", "KkKTEETKkK", "KkKTTYTKkK", "KkKTTTTKkK", "KkKTTTTKkK",
  "KkKTTTTKkK", "KKKTTTTKKK", "KKKTTTTKKK", "BBBBYYBBBB", "BBBBYYBBBB"};
static const char *ARM[12] = {"KKK", "KKK", "SSs", "SSs", "SSs", "SSs", "SSs", "SSs", "EEE", "SSS", "SSS", "sSs"};
static const char *LEG[12] = {"JJJj", "JJJj", "JJJj", "JjJj", "JJJj", "JJJj", "JJJj", "JjJj", "JJJj", "NNNN", "NNNN", "nnnn"};

static const char PCH[] = ".HhOoWSsGKkTEYRMBJjNnZP";
#define NPC 23
static u32 PAL[3][NPC];
static const u32 PALHEX[3][NPC] = {
  {0, 0x8b1e2e, 0x5e1220, 0xd9822b, 0xa35a17, 0xf4f4f4, 0xe6b682, 0xc48f5c, 0x58c43a, 0x1c1c1c, 0x3a3a3a,
   0xf6f6f2, 0x241a18, 0x6b4a2a, 0xd8352a, 0x7a1010, 0x8a5a2b, 0x2b4fc0, 0x1d3488, 0x8a5524, 0x5a3514, 0xffffff, 0xe0607a},
  {0, 0x2b2f66, 0x181a3c, 0xb8c0cc, 0x7d8794, 0x9ef0ff, 0xd9a477, 0xb07c52, 0xb04ce0, 0x8c1d1d, 0xb32a2a,
   0x2a2a2a, 0x141414, 0xc0c0c0, 0xd8352a, 0x5a0a0a, 0x333333, 0x464650, 0x2a2a32, 0x161616, 0x050505, 0xffffff, 0xe0607a},
  {0, 0xc0647e, 0x8a3a55, 0xf0d630, 0xc8a818, 0xcfe6f2, 0xf3ede1, 0xd9cfbf, 0x2fa84f, 0x1a1a1a, 0x3a3a3a,
   0xf8f4ea, 0x111111, 0x222222, 0x1a1a1a, 0x141414, 0x8a4a22, 0x1f7fc0, 0x155a8a, 0x7a4520, 0x4f2c12, 0xffffff, 0xff5fa8}};
static int pidx(char ch) { for (int i = 1; i < NPC; i++) if (PCH[i] == ch) return i; return 0; }

/* ---------------- game state ---------------- */
enum { S_IDLE, S_WALK, S_CROUCH, S_JUMP, S_PUNCH, S_KICK, S_JKICK, S_SPEC, S_HURT, S_BLOCK, S_KO, S_WIN, S_LOSE, S_GULP, S_CHEW, S_EATEN };
enum { IN_L = 1, IN_R = 2, IN_U = 4, IN_D = 8, IN_P = 16, IN_K = 32, IN_S = 64 };
enum { SND_HIT = 1, SND_BLOCK = 2, SND_WHIFF = 4, SND_BEAM = 8, SND_KO = 16, SND_ROUND = 32, SND_JUMP = 64, SND_FIGHT = 128, SND_WIN = 256, SND_GULP = 512, SND_SPIT = 1024, SND_THUMP = 2048 };
typedef struct {
  float x, y, vx, vy; int face, hp; float dhp; int st, t, hit, stun, cd, wins, pal, prev, lastDown, qcf, flash, combo, comboT, boss;
} F;
typedef struct { float x, y, vx; int alive, t; } Beam;
typedef struct { float x, y, vx, vy; int life; u32 c; } Pt;
static F f[2];
static Beam bm[2];
static Pt pt[128];
static int phase, ptimer, round_no, tframes, winner = -1, rwin = -1, hitstop, shakev, sounds, cpu, frame, timeout, level = 1, boss_mode, p0pal;
static char names[2][16] = {"GOGGLES", "SHADE"};
static float hwf(F *d) { return d->boss ? 26 : 12; }
static float hgt(F *d) { return d->boss ? (d->st == S_CROUCH ? 120 : 164) : (d->st == S_CROUCH ? 48 : 80); }

static void snd(int s) { sounds |= s; }
static void spark(float x, float y, int n, u32 c, float sp) {
  for (int k = 0; k < 128 && n > 0; k++) if (pt[k].life <= 0) {
    pt[k].x = x; pt[k].y = y;
    pt[k].vx = ((int)(rnd() % 200) - 100) * sp / 100.f; pt[k].vy = ((int)(rnd() % 200) - 130) * sp / 100.f;
    pt[k].life = 12 + rnd() % 14; pt[k].c = c; n--;
  }
}
static void reset_round(void) {
  for (int i = 0; i < 2; i++) {
    F *a = &f[i];
    a->x = i ? 268 : 132; a->y = a->vx = a->vy = 0; a->face = i ? -1 : 1; a->hp = 100; a->dhp = 100;
    a->st = S_IDLE; a->t = 0; a->stun = a->cd = a->flash = a->combo = a->comboT = 0; a->pal = i ? (boss_mode ? 2 : 1) : p0pal; a->hit = 0; a->boss = i && boss_mode;
    if (a->boss) { a->x = 300; a->y = 240; }
    bm[i].alive = 0;
  }
  for (int k = 0; k < 128; k++) pt[k].life = 0;
  tframes = 60 * 60; rwin = -1; timeout = 0;
}

EXPORT("init") void init(int seed) {
  rs = (u32)seed | 1;
  for (int p = 0; p < 3; p++) for (int i = 0; i < NPC; i++) PAL[p][i] = C(PALHEX[p][i]);
  build_bg(); reset_round(); phase = 0;
}
EXPORT("start_boss") void start_boss(int lvl, int pal0) {
  boss_mode = 1; p0pal = pal0 & 1; cpu = 1; level = lvl; f[0].wins = f[1].wins = 0; round_no = 1; winner = -1; reset_round(); phase = 1; ptimer = 0;
}
EXPORT("start_match") void start_match(int vs_cpu, int lvl) {
  boss_mode = 0; p0pal = 0; cpu = vs_cpu; level = lvl; f[0].wins = f[1].wins = 0; round_no = 1; winner = -1; reset_round(); phase = 1; ptimer = 0;
}
EXPORT("to_title") void to_title(void) { boss_mode = 0; p0pal = 0; reset_round(); phase = 0; f[0].wins = f[1].wins = 0; }
EXPORT("fb_ptr") u32 *fb_ptr(void) { return fb; }
EXPORT("name_ptr") char *name_ptr(int i) { return names[i & 1]; }
EXPORT("phase") int get_phase(void) { return phase; }
EXPORT("phase_time") int get_ptimer(void) { return ptimer; }
EXPORT("winner") int get_winner(void) { return winner; }
EXPORT("shake") int get_shake(void) { return shakev; }
EXPORT("take_sounds") int take_sounds(void) { int s = sounds; sounds = 0; return s; }

/* ---------------- combat ---------------- */
static int blocking(F *d, int dir) {
  int away = dir > 0 ? (d->prev & IN_R) : (d->prev & IN_L);
  return away && d->y <= 0 && (d->st == S_IDLE || d->st == S_WALK || d->st == S_CROUCH || d->st == S_BLOCK);
}
static void ko(int victim) {
  F *d = &f[victim];
  d->st = S_KO; d->vy = 6; d->t = 0; d->hp = 0;
  rwin = 1 - victim; phase = 3; ptimer = 0; hitstop = 24; shakev = 18; snd(SND_KO);
}
static void apply_hit(int di, int dir, int dmg, int stun, int chip, float hx, float hy) {
  F *d = &f[di], *a = &f[1 - di];
  if (d->st == S_KO || d->st == S_EATEN || phase != 2) return;
  if (d->boss) { dmg = (dmg * 3 + 4) / 5; stun /= 2; }
  if (d->st == S_CHEW) { d->hp -= dmg; d->flash = 5; spark(hx, hy, 8, C(0xffe14a), 2.5f); snd(SND_HIT); hitstop = 4; if (d->hp <= 0) ko(di); return; }
  if (blocking(d, dir)) {
    d->st = S_BLOCK; d->stun = 12; d->vx = (d->boss ? 0.8f : 2.4f) * dir; d->hp -= chip;
    spark(hx, hy, 6, C(0xffffff), 2.0f); snd(SND_BLOCK); hitstop = 4;
    if (d->hp <= 0) ko(di);
    return;
  }
  d->hp -= dmg; d->st = S_HURT; d->stun = stun; d->vx = (d->boss ? 1.0f : 3.0f) * dir; d->flash = 7; d->t = 0;
  if (d->y > 0) d->vy = 4;
  a->combo = (a->comboT > 0) ? a->combo + 1 : 1; a->comboT = 50;
  spark(hx, hy, 12, C(0xffe14a), 3.2f); spark(hx, hy, 6, C(0xff6a2a), 2.4f);
  snd(SND_HIT); hitstop = 7; shakev = 7;
  if (d->hp <= 0) ko(di);
}
static void attacks(int i) {
  F *a = &f[i], *d = &f[1 - i];
  float x0, x1, y0, y1; int dmg, stun, act = 0, b = a->boss;
  if (d->st == S_EATEN) return;
  if (a->st == S_PUNCH && (b ? a->t >= 9 && a->t <= 13 : a->t >= 4 && a->t <= 8)) { x0 = 8; x1 = 36; y0 = 38; y1 = 60; dmg = b ? 9 : 6; stun = 14; act = 1; }
  if (a->st == S_KICK && (b ? a->t >= 12 && a->t <= 17 : a->t >= 7 && a->t <= 12)) { x0 = 6; x1 = 36; y0 = 12; y1 = 34; dmg = b ? 13 : 10; stun = 18; act = 1; }
  if (b) { x0 *= 2; x1 *= 2; y0 *= 2; y1 *= 2; }
  if (a->st == S_JKICK && a->t >= 2) { x0 = 2; x1 = 32; y0 = 14; y1 = 40; dmg = 9; stun = 16; act = 1; }
  if (!act || a->hit) return;
  float ax0 = a->face > 0 ? a->x + x0 : a->x - x1, ax1 = a->face > 0 ? a->x + x1 : a->x - x0;
  float ay0 = a->y + y0, ay1 = a->y + y1, dh = hgt(d), hw = hwf(d);
  if (ax1 < d->x - hw || ax0 > d->x + hw || ay1 < d->y || ay0 > d->y + dh) return;
  a->hit = 1;
  apply_hit(1 - i, a->face, dmg, stun, 0, d->x - 6 * a->face, a->y + (y0 + y1) / 2);
}
static void beams(void) {
  for (int i = 0; i < 2; i++) {
    Beam *b = &bm[i];
    if (!b->alive) continue;
    b->x += b->vx; b->t++;
    if (b->x < -20 || b->x > W + 20) { b->alive = 0; continue; }
    if (b->t % 3 == 0) spark(b->x - b->vx * 2, b->y, 1, i ? C(0xc884ff) : C(0x7dff5a), 0.6f);
    F *d = &f[1 - i];
    float dh = hgt(d);
    if (d->st != S_KO && d->st != S_EATEN && fab(b->x - d->x) < 4 + hwf(d) && b->y + 6 > d->y && b->y - 6 < d->y + dh) {
      b->alive = 0; apply_hit(1 - i, b->vx > 0 ? 1 : -1, 11, 18, 2, b->x, b->y);
    }
  }
  if (bm[0].alive && bm[1].alive && fab(bm[0].x - bm[1].x) < 12) {
    bm[0].alive = bm[1].alive = 0; spark(bm[0].x, bm[0].y, 18, C(0xffffff), 3.f); snd(SND_BLOCK); shakev = 5;
  }
}

/* ---------------- fighter update ---------------- */
static void upd(int i, int in) {
  F *a = &f[i], *o = &f[1 - i];
  int press = in & ~a->prev; a->prev = in;
  if (a->flash > 0) a->flash--;
  if (a->cd > 0) a->cd--;
  if (a->comboT > 0 && --a->comboT == 0) a->combo = 0;
  if (a->st == S_EATEN) { a->vx = a->vy = 0; a->y = 0; return; }
  int ground = a->y <= 0 && a->vy <= 0;
  if ((a->st <= S_CROUCH) && ground) a->face = o->x > a->x ? 1 : -1;
  int fwd = a->face > 0 ? IN_R : IN_L, back = a->face > 0 ? IN_L : IN_R;
  if (in & IN_D) a->lastDown = frame;
  if ((in & fwd) && frame - a->lastDown < 12) a->qcf = frame;
  switch (a->st) {
  case S_IDLE: case S_WALK: case S_CROUCH:
    if (phase != 2) { if (a->st != S_IDLE) a->t = 0; a->st = S_IDLE; a->vx = 0; break; }
    if (a->boss && (press & IN_S)) {
      if (a->cd == 0) { a->st = S_GULP; a->t = 0; a->vx = 0; snd(SND_GULP); }
      break;
    }
    if (!a->boss && ((press & IN_S) || ((press & IN_P) && frame - a->qcf < 12)) && a->cd == 0 && !bm[i].alive) {
      a->st = S_SPEC; a->t = 0; a->vx = 0; break;
    }
    if (press & IN_P) { a->st = S_PUNCH; a->t = 0; a->hit = 0; a->vx = 0; snd(SND_WHIFF); break; }
    if (press & IN_K) { a->st = S_KICK; a->t = 0; a->hit = 0; a->vx = 0; snd(SND_WHIFF); break; }
    if ((in & IN_U) && !a->boss) {
      a->st = S_JUMP; a->t = 0; a->vy = 8.6f;
      a->vx = (in & fwd) ? 2.5f * a->face : (in & back) ? -2.5f * a->face : 0; snd(SND_JUMP); break;
    }
    { int ns = (in & IN_D) ? S_CROUCH : (in & (fwd | back)) ? S_WALK : S_IDLE;
      if (ns != a->st) a->t = 0;
      a->st = ns;
      a->vx = ns == S_WALK ? ((in & fwd) ? (a->boss ? 1.2f : 1.9f) * a->face : (a->boss ? -0.9f : -1.4f) * a->face) : 0; }
    break;
  case S_JUMP:
    if (phase == 2 && (press & (IN_K | IN_P))) { a->st = S_JKICK; a->t = 0; a->hit = 0; snd(SND_WHIFF); }
    break;
  case S_PUNCH: if (a->t >= (a->boss ? 26 : 16)) { a->st = S_IDLE; a->t = 0; } break;
  case S_KICK: if (a->t >= (a->boss ? 32 : 24)) { a->st = S_IDLE; a->t = 0; } break;
  case S_SPEC:
    if (a->t == 12) {
      bm[i].alive = 1; bm[i].t = 0; bm[i].x = a->x + 20 * a->face; bm[i].y = a->y + 58; bm[i].vx = 4.2f * a->face;
      a->cd = 70; snd(SND_BEAM);
    }
    if (a->t >= 32) { a->st = S_IDLE; a->t = 0; }
    break;
  case S_GULP: {
    a->vx = (a->t >= 36 && a->t <= 50) ? 2.2f * a->face : 0;
    int free = o->st != S_KO && o->st != S_EATEN;
    if (a->t >= 12 && a->t <= 50 && free && o->y <= 0) { float dd = a->x - o->x; if (fab(dd) < 190) o->x += (dd > 0 ? 0.9f : -0.9f); }
    if (a->t >= 30 && a->t <= 50 && free && o->y < 40 && phase == 2 && fab(o->x - (a->x + a->face * 44)) < 26) {
      o->st = S_EATEN; o->vx = o->vy = 0; o->y = 0; o->combo = 0; bm[1 - i].alive = 0;
      a->st = S_CHEW; a->t = 0; a->vx = 0; shakev = 8; snd(SND_HIT); break;
    }
    if (a->t >= 80) { a->st = S_IDLE; a->t = 0; a->cd = 150; }
    break; }
  case S_CHEW:
    o->x = a->x; o->y = 0;
    if (a->t % 16 == 8 && a->t < 64) {
      o->hp -= 5; if (o->hp < 1) o->hp = 1;
      snd(SND_HIT); shakev = 4; spark(a->x + a->face * 24, 96, 5, C(0xff5fa8), 2.f);
    }
    if (a->t >= 72) {
      o->st = S_HURT; o->stun = 30; o->x = a->x + a->face * 56; o->y = 50; o->vy = 5; o->vx = 3.5f * a->face; o->flash = 7; o->hp -= 4;
      a->st = S_IDLE; a->t = 0; a->cd = 170; snd(SND_SPIT); shakev = 6;
      spark(o->x, 70, 14, C(0xff5fa8), 3.f);
      if (o->hp <= 0) ko(1 - i);
    }
    break;
  case S_HURT: if (--a->stun <= 0 && ground) { a->st = S_IDLE; a->t = 0; } break;
  case S_BLOCK: if (--a->stun <= 0) { a->st = S_IDLE; a->t = 0; } break;
  default: break;
  }
  a->t++;
  a->x += a->vx;
  if (a->y > 0 || a->vy > 0) {
    a->y += a->vy; a->vy -= 0.45f;
    if (a->y <= 0) {
      if (a->boss && a->vy < -4) { shakev = 16; snd(SND_THUMP); spark(a->x - 30, 2, 10, C(0x8b6b4a), 2.f); spark(a->x + 30, 2, 10, C(0x8b6b4a), 2.f); }
      a->y = 0; a->vy = 0;
      if (a->st == S_JUMP || a->st == S_JKICK) { a->st = S_IDLE; a->vx = 0; a->t = 0; }
      if (a->st == S_KO) spark(a->x, 2, 10, C(0x8b6b4a), 1.5f);
    }
  }
  if (a->y <= 0 && (a->st == S_HURT || a->st == S_BLOCK || a->st == S_KO)) a->vx *= 0.82f;
  int m = a->boss ? 28 : 14;
  if (a->x < m) a->x = m;
  if (a->x > W - m) a->x = W - m;
}
static void push(void) {
  F *a = &f[0], *b = &f[1];
  if (a->st == S_EATEN || b->st == S_EATEN) return;
  float dx = b->x - a->x, ady = fab(a->y - b->y), md = hwf(a) + hwf(b);
  if (fab(dx) < md && ady < 64) {
    float ov = (md - fab(dx)) / 2; int s = dx >= 0 ? 1 : -1;
    if (dx == 0) s = a->face;
    a->x -= ov * s; b->x += ov * s;
    for (int i = 0; i < 2; i++) {
      F *g = &f[i], *o = &f[1 - i];
      int m = g->boss ? 28 : 14;
      if (g->x < m) { o->x += m - g->x; g->x = m; }
      if (g->x > W - m) { o->x -= g->x - (W - m); g->x = W - m; }
    }
  }
}

/* ---------------- CPU opponent ---------------- */
static int ai_cmd, ai_hold, ai_wait, ai_beamseen;
static int ai(void) {
  F *a = &f[1], *o = &f[0];
  int fwd = a->face > 0 ? IN_R : IN_L, back = a->face > 0 ? IN_L : IN_R;
  float d = fab(o->x - a->x);
  int react = level == 0 ? 45 : level == 1 ? 65 : 85;
  if (bm[0].alive && !ai_beamseen && fab(bm[0].x - a->x) < 130) {
    ai_beamseen = 1;
    int r = rnd() % 100;
    if (r < react) {
      int c = rnd() % 3;
      if (c == 0) { ai_cmd = IN_U | fwd; ai_hold = 4; } else if (c == 1) { ai_cmd = IN_D; ai_hold = 34; } else { ai_cmd = back; ai_hold = 34; }
      ai_wait = 0;
    }
  }
  if (!bm[0].alive) ai_beamseen = 0;
  if (ai_hold > 0) { ai_hold--; return ai_cmd; }
  if (ai_wait > 0) { ai_wait--; return a->st == S_BLOCK ? back : 0; }
  if (a->st > S_CROUCH) return 0;
  int r = rnd() % 100;
  int oatk = o->st == S_PUNCH || o->st == S_KICK || o->st == S_JKICK || o->st == S_SPEC;
  if (oatk && d < 70 && r < react) { ai_cmd = back | ((o->st == S_KICK && (rnd() & 1)) ? IN_D : 0); ai_hold = 16; return ai_cmd; }
  if (d > 140 && a->cd == 0 && !bm[1].alive && r < 18 + level * 6) { ai_cmd = IN_S; ai_hold = 1; ai_wait = 6; return ai_cmd; }
  if (d > 46) {
    if (r < 5) { ai_cmd = IN_U | fwd; ai_hold = 3; ai_wait = 10; }
    else if (r < 12) { ai_cmd = 0; ai_hold = 10 + rnd() % 15; }
    else { ai_cmd = fwd; ai_hold = 6 + rnd() % 12; }
    return ai_cmd;
  }
  int slow = level == 0 ? 26 : level == 1 ? 14 : 6;
  if (r < 38) { ai_cmd = IN_P; ai_hold = 1; ai_wait = slow + rnd() % 10; }
  else if (r < 68) { ai_cmd = IN_K; ai_hold = 1; ai_wait = slow + 6 + rnd() % 10; }
  else if (r < 84) { ai_cmd = back; ai_hold = 10 + rnd() % 10; }
  else { ai_cmd = 0; ai_hold = 8; }
  return ai_cmd;
}

static int ai_boss(void) {
  F *a = &f[1], *o = &f[0];
  int fwd = a->face > 0 ? IN_R : IN_L, back = a->face > 0 ? IN_L : IN_R;
  float d = fab(o->x - a->x);
  if (ai_hold > 0) { ai_hold--; return ai_cmd; }
  if (ai_wait > 0) { ai_wait--; return 0; }
  if (a->st > S_CROUCH || o->st == S_EATEN || o->st == S_KO) return 0;
  int r = rnd() % 100;
  int oatk = o->st == S_PUNCH || o->st == S_KICK || o->st == S_JKICK;
  if (oatk && d < 80 && r < 15 + level * 12) { ai_cmd = back; ai_hold = 14; return ai_cmd; }
  if (a->cd == 0 && d < 170 && o->y <= 0 && r < 5 + level * 3) { ai_cmd = IN_S; ai_hold = 1; ai_wait = 10; return ai_cmd; }
  if (d > 64) {
    if (r < 12) { ai_cmd = 0; ai_hold = 14; } else { ai_cmd = fwd; ai_hold = 10 + rnd() % 14; }
    return ai_cmd;
  }
  int slow = level == 0 ? 30 : level == 1 ? 18 : 10;
  if (r < 45) { ai_cmd = IN_P; ai_hold = 1; ai_wait = slow + rnd() % 12; }
  else if (r < 80) { ai_cmd = IN_K; ai_hold = 1; ai_wait = slow + 8 + rnd() % 12; }
  else { ai_cmd = back; ai_hold = 10; }
  return ai_cmd;
}

/* ---------------- step ---------------- */
EXPORT("step") void step(int i1, int i2) {
  frame++;
  if (shakev > 0) shakev--;
  if (hitstop > 0) { hitstop--; return; }
  if (phase == 1) {
    ptimer++;
    if (ptimer == 2) snd(SND_ROUND);
    if (ptimer == 75) snd(SND_FIGHT);
    if (ptimer >= 100) { phase = 2; ptimer = 0; }
  } else if (phase == 2) {
    if (--tframes <= 0) {
      tframes = 0; timeout = 1; phase = 3; ptimer = 0; snd(SND_KO);
      rwin = f[0].hp > f[1].hp ? 0 : f[1].hp > f[0].hp ? 1 : -1;
    }
  } else if (phase == 3) {
    ptimer++;
    if (ptimer < 50 && (ptimer & 1)) return; // slow motion
    if (ptimer == 100) {
      if (rwin >= 0) {
        f[rwin].wins++;
        F *w = &f[rwin], *l = &f[1 - rwin];
        if (w->st != S_KO) { w->st = S_WIN; w->t = 0; w->vx = 0; }
        if (l->st != S_KO) { l->st = S_LOSE; l->t = 0; l->vx = 0; }
        snd(SND_WIN);
      }
    }
    if (ptimer >= 230) {
      if (f[0].wins >= 2 || f[1].wins >= 2) { phase = 4; ptimer = 0; winner = f[0].wins >= 2 ? 0 : 1; }
      else { round_no++; reset_round(); phase = 1; ptimer = 0; }
    }
  } else if (phase == 4) ptimer++;
  int in0 = i1, in1 = cpu ? (f[1].boss ? ai_boss() : ai()) : i2;
  if (phase != 2) in0 = in1 = 0;
  upd(0, in0); upd(1, in1);
  push();
  if (phase == 2) { attacks(0); attacks(1); }
  beams();
  for (int k = 0; k < 128; k++) if (pt[k].life > 0) { pt[k].life--; pt[k].x += pt[k].vx; pt[k].y -= pt[k].vy; pt[k].vy -= 0.25f; }
  for (int i = 0; i < 2; i++) {
    if (f[i].dhp > f[i].hp) f[i].dhp -= 0.6f; else f[i].dhp = f[i].hp;
    if (f[i].hp < 0) f[i].hp = 0;
  }
}

/* ---------------- drawing the fighter ---------------- */
static int g_fx, g_top, g_face, g_lie, g_white, g_dim, g_sc = 2;
static const u32 *g_pal;
static void up(int lx, int ly, char ch) {
  int pi = pidx(ch);
  if (!pi) return;
  u32 c = g_pal[pi];
  if (g_white) c = C(0xffffff); else if (g_dim) c = mul(c, 190);
  int X = lx, Y = ly;
  if (g_lie) { X = (ly - 41) + 20; Y = 32 + lx; }
  int sx = g_face > 0 ? g_fx + X * g_sc : g_fx - X * g_sc - g_sc, sy = g_top + Y * g_sc;
  for (int j = 0; j < g_sc; j++) for (int k = 0; k < g_sc; k++) pset(sx + k, sy + j, c);
}
static void part(const char **g, int gw, int gh, int ox, int oy, int mode, int skip) {
  int n = gh - skip;
  for (int r = skip; r < gh; r++) for (int c = 0; c < gw; c++) {
    int rr = r - skip; char ch = g[r][c];
    if (mode == 0) up(ox + c, oy + rr, ch);
    else if (mode == 1) up(ox + rr, oy + c, ch);
    else if (mode == 2) up(ox + c, oy + n - 1 - rr, ch);
    else up(ox - rr, oy + c, ch);
  }
}
static void text(const char *s, int x, int y, int sc, u32 c, int align);
typedef struct { int ox, oy, mode, skip; } P;
// head with a hinged jaw: the upper head stays, the chin drops by `jaw` rows
static void head(int ox, int oy, int jaw, int open) {
  if (jaw <= 0) { part(open ? HEAD : HEADC, 12, 17, ox, oy, 0, 0); return; }
  for (int r = 0; r < 13; r++) for (int c = 0; c < 12; c++) up(ox + c, oy + r, HEAD[r][c]);
  for (int j = 0; j < jaw; j++) {
    const char *row = ".SSMMMMMMSS.";
    if (j == 0) row = ".SSZZZZZZSS.";
    else if (jaw >= 5 && j >= jaw - 3 && j < jaw - 1) row = ".SSMPPPPMSS.";
    else if (jaw >= 3 && j == jaw - 1) row = ".SSZMMMMZSS.";
    for (int c = 0; c < 12; c++) up(ox + c, oy + 13 + j, row[c]);
  }
  for (int r = 13; r < 17; r++) for (int c = 0; c < 12; c++) up(ox + c, oy + r + jaw, HEAD[r][c]);
}
static void draw_fighter(int i) {
  F *a = &f[i];
  if (a->st == S_EATEN) return;
  int gx = (int)a->x;
  g_sc = a->boss ? 4 : 2;
  // shadow
  int sw = 15 - (int)(a->y / 10); if (sw < 6) sw = 6;
  if (a->st == S_KO && a->y <= 0) sw = 26;
  if (a->boss) sw *= 2;
  for (int y = -3; y <= 3; y++) for (int x = -sw; x <= sw; x++)
    if (x * x * 9 + y * y * sw * sw <= sw * sw * 9) darken(gx + x + (a->st == S_KO ? -7 * g_sc * a->face : 0), GY + y - 1, 170);
  g_pal = PAL[a->pal]; g_face = a->face; g_fx = gx; g_lie = 0; g_white = a->flash > 3; g_dim = 0;
  g_top = GY - (int)a->y - 41 * g_sc;
  int t = a->t, bx = 0, by = 0, hx = 0, hy = 0, mouth = 0, armsOnTop = 0, jaw = a->boss ? 2 : 0;
  P L1 = {-5, 29, 0, 0}, L2 = {1, 29, 0, 0}, A1 = {-8, 18, 0, 0}, A2 = {5, 18, 0, 0};
  switch (a->st) {
  case S_IDLE: by = (t / 22) & 1; A2.oy = A1.oy = 18 + by; break;
  case S_WALK: {
    int k = (t / 7) & 3;
    static const int d1[4] = {-6, -5, -4, -5}, d2[4] = {2, 1, 0, 1};
    L1.ox = d1[k]; L2.ox = d2[k];
    if (k == 1) L1.oy = 28; if (k == 3) L2.oy = 28;
    by = (k & 1); A1.oy = A2.oy = 18 + by; A2.ox = 5 + (k == 0 ? 1 : 0); break; }
  case S_CROUCH: by = 8; L1 = (P){-7, 37, 0, 8}; L2 = (P){3, 37, 0, 8}; A1.oy = A2.oy = 26; A2.ox = 5; break;
  case S_JUMP: L1 = (P){-5, 29, 0, 4}; L2 = (P){1, 28, 0, 4}; A1 = (P){-8, 7, 2, 0}; A2 = (P){5, 7, 2, 0}; mouth = 1; break;
  case S_JKICK: L1 = (P){-5, 29, 0, 5}; L2 = (P){1, 26, 1, 0}; bx = -1; A2 = (P){4, 20, 3, 0}; mouth = 1; break;
  case S_PUNCH:
    mouth = 1;
    if (t < 3) A2 = (P){3, 18, 0, 0};
    else if (t <= 10) { A2 = (P){5, 20, 1, 0}; bx = 1; L2.ox = 2; L1.ox = -6; }
    else A2 = (P){5, 18, 0, 0};
    break;
  case S_KICK:
    mouth = 1;
    if (t < 5) { L2 = (P){1, 26, 0, 3}; }
    else if (t <= 14) { L2 = (P){1, 27, 1, 0}; bx = -1; hx = -1; A2 = (P){2, 19, 3, 0}; }
    else L2 = (P){1, 27, 0, 2};
    break;
  case S_SPEC:
    mouth = 1;
    if (t < 12) { A1 = (P){-5, 20, 3, 0}; A2 = (P){-4, 21, 3, 0}; bx = -1; }
    else { A1 = (P){5, 19, 1, 0}; A2 = (P){5, 22, 1, 0}; bx = 1; L1.ox = -7; L2.ox = 2; }
    break;
  case S_HURT: bx = -1; hx = -2; hy = 1; A1 = (P){-9, 8, 2, 0}; A2 = (P){4, 9, 2, 0}; mouth = 1; L1.ox = -6; break;
  case S_BLOCK: by = 2; A1 = (P){1, 9, 2, 0}; A2 = (P){4, 8, 2, 0}; armsOnTop = 1; L1.ox = -6; L1.oy = L2.oy = 29; break;
  case S_WIN: {
    int hop = ((t / 10) & 1) && t < 80;
    g_top -= hop * 4; A2 = (P){5, 7, 2, 0}; mouth = 1; break; }
  case S_LOSE: by = 3; hy = 2; L1 = (P){-6, 31, 0, 2}; L2 = (P){2, 31, 0, 2}; A1.oy = A2.oy = 21; break;
  case S_GULP: {
    int op = t < 36 ? t / 3 : t <= 50 ? 12 : 12 - (t - 50) / 2;
    if (op < 0) op = 0;
    jaw = 2 + op; mouth = 1;
    by = t < 32 ? t / 4 : t <= 56 ? 8 : 8 - (t - 56) / 3; if (by < 0) by = 0;
    hx = by >= 4 ? 3 : 0;
    if (by >= 6) { L1 = (P){-7, 37, 0, 8}; L2 = (P){3, 37, 0, 8}; }
    A1 = (P){-5, 18 + by, 3, 0}; A2 = (P){-4, 20 + by, 3, 0};
    break; }
  case S_CHEW: jaw = ((t / 6) & 1) ? 1 : 0; by = (t / 6) & 1; A1.oy = A2.oy = 18 + by; break;
  case S_KO:
    if (a->y <= 0) g_lie = 1; else { hx = -2; A1 = (P){-9, 8, 2, 0}; A2 = (P){4, 9, 2, 0}; }
    mouth = 1; g_white = (a->t < 10) && (a->t & 2);
    break;
  }
  g_dim = 1;
  part(ARM, 3, 12, A1.ox + bx, A1.oy, A1.mode, 0);
  part(LEG, 4, 12, L1.ox, L1.oy, L1.mode, L1.skip);
  g_dim = 0;
  part(LEG, 4, 12, L2.ox, L2.oy, L2.mode, L2.skip);
  part(TORSO, 10, 11, -5 + bx, 18 + by, 0, 0);
  head(-6 + bx + hx, 1 + by + hy, jaw, mouth);
  if (armsOnTop) { g_dim = 1; part(ARM, 3, 12, A1.ox + bx, A1.oy, A1.mode, 0); g_dim = 0; }
  part(ARM, 3, 12, A2.ox + bx, A2.oy, A2.mode, 0);
  g_sc = 2;
  if (a->st == S_CHEW && (t / 16) % 2 == 0) text("CHOMP!", gx, g_top - 4 + ((t / 4) & 1) * 2, 3, C(0xff5fa8), 1);
  if (a->st == S_GULP && t < 36 && (t / 6) % 2 == 0) text("!", gx, g_top + 6, 3, C(0xffd23a), 1);
}

/* ---------------- text ---------------- */
static const char *GL[] = {
  "010101111101101", "110101110101110", "011100100100011", "110101101101110", "111100110100111", "111100110100100",
  "011100101101011", "101101111101101", "111010010010111", "001001001101010", "101101110101101", "100100100100111",
  "101111111101101", "110101101101101", "010101101101010", "110101110100100", "010101101110011", "110101110101101",
  "011100010001110", "111010010010010", "101101101101111", "101101101101010", "101101111111101", "101101010101101",
  "101101010010010", "111001010100111",
  "111101101101111", "010110010010111", "110001010100111", "110001010001110", "101101111001001", "111100110001110",
  "011100111101111", "111001010010010", "111101111101111", "111101111001110"};
static const char *glyph(char ch) {
  if (ch >= 'A' && ch <= 'Z') return GL[ch - 'A'];
  if (ch >= 'a' && ch <= 'z') return GL[ch - 'a'];
  if (ch >= '0' && ch <= '9') return GL[26 + ch - '0'];
  if (ch == '!') return "010010010000010";
  if (ch == '.') return "000000000000010";
  if (ch == '-') return "000000111000000";
  if (ch == '?') return "110001010000010";
  return "000000000000000";
}
static int tlen(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void glyphs(const char *s, int x, int y, int sc, u32 c) {
  for (int k = 0; s[k]; k++) {
    const char *g = glyph(s[k]);
    for (int r = 0; r < 5; r++) for (int q = 0; q < 3; q++)
      if (g[r * 3 + q] == '1') rect(x + k * 4 * sc + q * sc, y + r * sc, sc, sc, c);
  }
}
// align: 0 left, 1 center, 2 right
static void text(const char *s, int x, int y, int sc, u32 c, int align) {
  int w = tlen(s) * 4 * sc - sc;
  if (align == 1) x -= w / 2; else if (align == 2) x -= w;
  int o = sc > 2 ? 2 : 1;
  for (int dy = -o; dy <= o; dy++) for (int dx = -o; dx <= o; dx++) glyphs(s, x + dx, y + dy + (sc > 2 ? 1 : 0), sc, C(0x111111));
  if (sc > 2) glyphs(s, x, y + sc / 2, sc, mul(c, 150));
  glyphs(s, x, y, sc, c);
}
static void big(const char *s, int y, u32 c) {
  int sc = 7; while (sc > 3 && tlen(s) * 4 * sc > 380) sc--;
  text(s, W / 2, y, sc, c, 1);
}
static char *cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)); return d; }

/* ---------------- render ---------------- */
static void hud(void) {
  for (int i = 0; i < 2; i++) {
    F *a = &f[i];
    int x0 = i ? 222 : 12, w = 166, y0 = 9, hp = a->hp * w / 100, lag = (int)a->dhp * w / 100;
    rect(x0 - 2, y0 - 2, w + 4, 14, C(0x111111));
    rect(x0, y0, w, 10, C(0x5a1414));
    if (i == 0) { rect(x0 + w - lag, y0, lag, 10, C(0xff8a5c)); rect(x0 + w - hp, y0, hp, 10, C(0xf6d32b)); rect(x0 + w - hp, y0 + 6, hp, 4, C(0xdc9e1c)); }
    else { rect(x0, y0, lag, 10, C(0xff8a5c)); rect(x0, y0, hp, 10, C(0xf6d32b)); rect(x0, y0 + 6, hp, 4, C(0xdc9e1c)); }
    rect(x0, y0, w, 1, C(0xfff6c0));
    text(names[i], i ? 388 : 12, 25, 2, a->boss ? C(0xff8fc0) : (a->pal ? C(0xc9a8ff) : C(0xff9b7a)), i ? 2 : 0);
    for (int k = 0; k < a->wins; k++) {
      int sx = i ? 222 + k * 11 : 172 - k * 11;
      rect(sx - 1, 24, 10, 10, C(0x111111)); rect(sx, 25, 8, 8, C(0xffd23a)); rect(sx + 2, 27, 4, 4, C(0xfff4b0));
    }
    if (a->combo >= 2 && a->comboT > 0) {
      char buf[16] = {0}; int c = a->combo; buf[0] = '0' + (c / 10 % 10); buf[1] = '0' + c % 10; if (c < 10) { buf[0] = buf[1]; buf[1] = 0; }
      cat(buf, " HITS");
      text(buf, i ? 388 : 12, 48, 3, C(0xffe14a), i ? 2 : 0);
    }
  }
  int s = (tframes + 59) / 60; char tb[3] = {(char)('0' + s / 10), (char)('0' + s % 10), 0};
  rect(W / 2 - 17, 4, 34, 24, C(0x111111));
  text(tb, W / 2, 7, 4, s <= 10 && phase == 2 && (frame & 16) ? C(0xff5a4a) : C(0xffffff), 1);
}
EXPORT("render_boss_preview") void render_boss_preview(void) {
  F keep = f[1];
  f[1].x = 200; f[1].y = 0; f[1].st = S_IDLE; f[1].t = 0; f[1].pal = 2; f[1].boss = 1; f[1].face = -1; f[1].flash = 0;
  for (int k = 0; k < W * H; k++) fb[k] = bg[k];
  draw_fighter(1);
  f[1] = keep;
}
EXPORT("render") void render(void) {
  for (int k = 0; k < W * H; k++) fb[k] = bg[k];
  // draw the fighter being hit/attacking on top
  int first = (f[0].st >= S_PUNCH && f[0].st <= S_SPEC) ? 1 : 0;
  if (f[1].boss && !(f[1].st >= S_PUNCH && f[1].st <= S_SPEC) && f[1].st != S_GULP) first = 1;
  if (f[1].st == S_KO) first = 1; if (f[0].st == S_KO) first = 0;
  draw_fighter(first); draw_fighter(1 - first);
  for (int i = 0; i < 2; i++) if (bm[i].alive) {
    int bx = (int)bm[i].x, by = GY - (int)bm[i].y, fl = (bm[i].t >> 1) & 1;
    u32 o = i ? C(0x7a2bd0) : C(0xe0761c), m = i ? C(0xc884ff) : C(0x7dff5a);
    int d = bm[i].vx > 0 ? 1 : -1;
    for (int k = 1; k < 5; k++) rect(bx - d * (8 + k * 5) - 2, by - 3 + ((k + fl) & 1) * 2, 4 - k / 2, 3, m);
    rect(bx - 9, by - 6, 18, 12, C(0x111111));
    rect(bx - 8, by - 7, 16, 14, C(0x111111));
    rect(bx - 8, by - 5, 16, 10, o); rect(bx - 7, by - 6, 14, 12, o);
    rect(bx - 6, by - 4, 12, 8, m); rect(bx - 3 - fl, by - 2, 6 + fl * 2, 4, C(0xffffff));
  }
  for (int k = 0; k < 128; k++) if (pt[k].life > 0) {
    int sz = pt[k].life > 10 ? 3 : 2;
    rect((int)pt[k].x, GY - (int)pt[k].y, sz, sz, pt[k].c);
  }
  if (phase == 0) return;
  hud();
  char buf[48];
  if (phase == 1) {
    if (ptimer < 72 && boss_mode && round_no == 1) big("BOSS BATTLE", 80, C(0xff8fc0));
    else if (ptimer < 72) {
      buf[0] = 0; cat(buf, round_no >= 3 && f[0].wins == 1 && f[1].wins == 1 ? "FINAL ROUND" : "ROUND ");
      if (!(round_no >= 3 && f[0].wins == 1 && f[1].wins == 1)) { char n[2] = {(char)('0' + round_no), 0}; cat(buf, n); }
      big(buf, 80, C(0xffffff));
    } else big("FIGHT!", 76, C(0xffd23a));
  } else if (phase == 3) {
    if (ptimer < 100) big(timeout ? "TIME" : "K.O.", 76, timeout ? C(0xffffff) : C(0xff4a3a));
    else {
      buf[0] = 0;
      if (rwin < 0) cat(buf, "DRAW"); else { cat(buf, names[rwin]); cat(buf, " WINS"); }
      big(buf, 70, C(0xffffff));
      if (rwin >= 0 && f[rwin].hp >= 100) big("PERFECT!", 112, C(0xffd23a));
    }
  } else if (phase == 4) {
    buf[0] = 0; cat(buf, names[winner]); cat(buf, " WINS!");
    big(buf, 64, winner ? C(0xc9a8ff) : C(0xffd23a));
  }
}
