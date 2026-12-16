/* xoxo: you against a bot, in your terminal. one file, no dependencies, nothing online. */
#define _GNU_SOURCE
#define _DARWIN_C_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

typedef uint64_t u64;
typedef uint32_t u32;
#define BIT(c) (1ull << (c))
#define COUNT(a) ((int)(sizeof(a) / sizeof *(a)))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))

/* how many in a row wins, and how many marks each side keeps.
   an empty square is always left, so a game can't end in a draw, unless draws are on: then every mark stays until the board is full. */
static const struct { int n, need, keep; } SIZES[] = {{3, 3, 3}, {4, 4, 6}, {6, 5, 8}, {8, 5, 10}};
#define BOARDS COUNT(SIZES)
/* ms: longest it may think. deep: moves ahead. sharp: how far it follows forced wins. slip: how often (%) it plays on a whim. */
static const struct { const char *name; int ms, deep, sharp, slip; } LEVELS[] = {
  {"low", 300, 2, 0, 12}, {"med", 500, 4, 1, 0}, {"mad", 1000, 60, 4, 0}};

static const char *LOST[] = {
  "lol loser haha", "haha ur so bad", "L", "oof", "get good", "youre ass", "noob", "imagine losing to a bot",
  "damn that was ass", "skill issue", "bro what was that", "ratio", "cooked. fully cooked", "sit down lil bro",
  "hold this L", "ur washed", "massive L", "that was embarrassing", "what the hell was that", "bot diff",
  "clapped ur ass", "are u even trying", "nah thats crazy", "touch grass then retry", "ez", "gg go next",
  "my toaster plays better", "certified bozo moment", "who let u cook", "damn. just damn", "uninstall lol",
  "crying rn. at u", "L + ratio + ur ass", "played like crap ngl", "that was painful to watch", "caught lackin",
  "free win thx", "bro forgot how to play", "absolute clown behavior", "how the hell did u lose",
  "bro got cooked by C code", "i wasnt even trying", "u good bro?", "embarrassing tbh", "thats rough buddy",
  "who taught u this game", "my grandma beats me. not u", "npc behavior", "ur actually so bad lmao", "lmaooooo",
  "not even close", "too easy", "go back to snakes and ladders", "u blinked didnt u", "that move was straight ass",
  "bro threw so hard", "pack it up", "its giving loser", "who hurt ur strategy", "another L for the pile",
  "u play like my wifi", "tragic", "holy hell that was bad", "brain.exe stopped", "did ur cat play that",
  "i saw that 6 moves ago", "yikes", "big yikes", "nt. not really tho", "lowkey painful", "highkey trash",
  "u got folded", "folded like a chair", "damn u suck", "bro is NOT him", "0 iq play", "u fell for THAT?",
  "lol. lmao even", "cope", "seethe. mald. cope", "stay mad", "cry about it", "next victim pls",
  "rent free in ur head", "ass cheeks performance", "try using ur eyes", "bro the faded one lol", "emotional damage",
  "wanna try low instead?", "thats gotta hurt", "speedran that L", "u had one job", "what a damn shame", "hell nah",
  "even the mouse is ashamed", "git gud", "certified L moment", "u peaked at move 1", "sleep on it champ",
  "im literally 85kb bro"};
static const char *WON[] = {
  "ok ur good", "damn how?", "ur goated", "wow", "NOOOOOO", "gg", "wp", "nice", "damn cool moves",
  "ok that was kinda clean", "wtf. rematch", "nah ur cheating", "damn ok", "lucky as hell", "u ate that ngl",
  "i was lagging", "W", "ok u cooked", "my bad i wasnt looking", "whatever. go again", "respect. kinda",
  "bro is him", "ok big brain", "that was cold", "how tf", "i let u have that", "gg wp", "sheesh", "ok ok i see u",
  "HOW", "nooooo my streak", "pls dont tell anyone", "ur lowkey nasty", "ok that was filthy", "damn u cold for that",
  "clean af", "i didnt see that coming", "ok mastermind", "big W", "W player", "teach me ur ways", "holy crap",
  "hell of a move", "bro clutched up", "that was disgusting. gj", "u got me", "fair and square. ugh", "touche",
  "who are u", "crowned", "main character fr", "ok now im mad", "this is so unfair", "i demand a recount",
  "mouse slipped", "sun was in my eyes", "u deserve a snack", "built different", "kinda proud ngl", "damn. clean.",
  "ok nerd (respect)", "im shaking", "they cooked", "ate and left no crumbs", "not me losing to a human",
  "absolute cinema", "insane aura", "+1000 aura"};
static const char *WON_BEHIND[] = {"im still winning", "cute", "still up btw", "one win. relax", "ok now do it again",
  "thats ONE", "even a broken clock etc", "u need like 10 more", "i let u have that one fr"};
static const char *DREW[] = {"draw. boring", "mid", "nobody won lol", "we both suck", "ok a tie. rematch", "stalemate bro", "tie. ill allow it",
  "so close. to nothing", "that went nowhere", "damn. even", "a draw?? run it back", "ok we call that even", "i had u tho", "ur not bad. ur not good"};
static const char *WON_MAD[] = {"no way. no damn way", "what the hell", "ok ur actually insane", "screenshot this fr", "im telling my dev",
  "NOOOOOOOOOO", "ur goated fr", "u broke me wtf", "actual final boss", "teach me damn",
  "i saw 12 moves ahead. HOW", "are u an engine", "ur not human", "i need to lie down", "call the news",
  "this never happens", "gg. genuinely"};

static const char *HELP =
  "xoxo: you against a bot\n\n"
  "  xoxo              play\n"
  "  xoxo 8            pick a board: 3, 4, 6 or 8\n"
  "  xoxo mad          pick a bot: low, med or mad\n"
  "  xoxo 8 mad        both\n"
  "  xoxo draws        marks never vanish, so a full board is a draw (nodraws turns it off)\n\n"
  "otherwise you only keep your last few marks. when the next one lands, the faded one vanishes.\n"
  "arrow keys or the mouse to move, enter to play, ctrl c twice to exit.\n";

static double now_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1e3 + t.tv_nsec / 1e6; }
static u64 seed = 88172645463325252ull;
static u64 rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; return seed ^= seed << 17; }
static double chance(void) { return (double)(rnd() >> 11) / 9007199254740992.0; }

/* ---------- the rules ---------- */
typedef struct { u64 on[2]; uint8_t at[2][32], len[2]; } Game;    /* at: each side's squares, oldest first */
static int draws;
static unsigned seen_bg = 1u << 24;                                /* the background the terminal gave last time. 1 << 24: none yet */
static int N, NEED, KEEP, AREA, LINES, THRU[64];
static u64 LINE[128], THROUGH[64][24], NEAR[64];

static void set_board(int which) {
  N = SIZES[which].n; NEED = SIZES[which].need; KEEP = draws ? 99 : SIZES[which].keep; AREA = N * N; LINES = 0;
  memset(THRU, 0, sizeof THRU);
  static const int DIR[4][2] = {{0, 1}, {1, 0}, {1, 1}, {1, -1}};
  for (int c = 0; c < AREA; c++) {
    NEAR[c] = 0;
    for (int o = 0; o < AREA; o++) if (abs(o / N - c / N) < 3 && abs(o % N - c % N) < 3) NEAR[c] |= BIT(o);
    for (int d = 0; d < 4; d++) {
      int er = c / N + DIR[d][0] * (NEED - 1), ec = c % N + DIR[d][1] * (NEED - 1);
      if (er >= N || ec < 0 || ec >= N) continue;
      u64 m = 0;
      for (int i = 0; i < NEED; i++) m |= BIT(c + i * (DIR[d][0] * N + DIR[d][1]));
      LINE[LINES++] = m;
    }
  }
  for (int l = 0; l < LINES; l++) for (int c = 0; c < AREA; c++) if (LINE[l] & BIT(c)) THROUGH[c][THRU[c]++] = LINE[l];
}
static u64 row_of(const Game *g, int s, int c) {                  /* the winning row through this square, if there is one */
  for (int i = 0; i < THRU[c]; i++) if ((THROUGH[c][i] & ~g->on[s]) == 0) return THROUGH[c][i];
  return 0;
}
static int full(const Game *g) { return g->len[0] + g->len[1] == AREA; }
static inline void place(Game *g, int s, int c) {
  if (g->len[s] == KEEP) { g->on[s] &= ~BIT(g->at[s][0]); memmove(g->at[s], g->at[s] + 1, (size_t)(KEEP - 1)); g->len[s]--; }
  g->at[s][g->len[s]++] = (uint8_t)c; g->on[s] |= BIT(c);
}

/* ---------- the bot ----------
   it plays out the moves ahead, one level deeper each time until its time is up, and keeps the best line it found.
   it knows which marks are about to vanish, so it never counts on one that won't be there. */
#define WIN 100000000
#define SURE (WIN / 3)                                             /* anything past this is a win or loss it can see coming */
#define SLOTS (1 << 18)
typedef struct { u64 key; int value; int8_t depth; uint8_t kind, move; } Memo;
static Memo memo[SLOTS];
static u64 ZOB[2][11][64];
static int past[2][64], sharp;
static long nodes;
static double stop_at;
static int time_up;
static atomic_int halt;

static u64 winners(const Game *g, int s) {                         /* squares that would win for this side right now */
  u64 me = g->on[s], you = g->on[!s], going = g->len[s] == KEEP ? BIT(g->at[s][0]) : 0, found = 0;
  me &= ~going;
  for (int l = 0; l < LINES; l++) {
    u64 gap = LINE[l] & ~me;
    if (!(gap & (gap - 1)) && !(gap & (you | going))) found |= gap;
  }
  return found;
}
static const int WORTH[] = {0, 100, 700, 4500, 26000, 150000};
static int judge(const Game *g, int s) {                           /* how good things look for the side about to move */
  int total = 0;
  for (int side = 0; side < 2; side++) {
    u64 me = g->on[side], you = g->on[!side], old[16]; int len = g->len[side], spare = KEEP - len, sum = 0;
    old[0] = 0;                                                    /* old[k]: marks that will be gone after k more moves */
    for (int k = 1; k < 16; k++) old[k] = old[k - 1] | (k > spare && k - spare <= len ? BIT(g->at[side][k - spare - 1]) : 0);
    for (int l = 0; l < LINES; l++) {
      if (LINE[l] & you) continue;
      int n = __builtin_popcountll(LINE[l] & me), left = NEED - n;
      if (!n) continue;
      sum += LINE[l] & old[left] ? WORTH[n] / 8 : LINE[l] & old[left + 2] ? WORTH[n] * 4 / 5 : WORTH[n];
    }
    total += side == s ? sum + sum / 7 : -sum;
  }
  return total;
}
static int attack(const Game *g, int s, int n) {                   /* can this side win with threats alone, where every reply is forced? */
  if (!(++nodes & 1023) && (now_ms() > stop_at || atomic_load(&halt))) time_up = 1;
  if (time_up) return -1;
  u64 now = winners(g, s);
  if (now) return __builtin_ctzll(now);
  if (!n) return -1;
  u64 tries = winners(g, !s);
  if (tries & (tries - 1)) return -1;
  if (!tries) for (int l = 0; l < LINES; l++)
    if (!(LINE[l] & g->on[!s]) && __builtin_popcountll(LINE[l] & g->on[s]) == NEED - 2) tries |= LINE[l] & ~g->on[s];
  for (; tries; tries &= tries - 1) {
    int c = __builtin_ctzll(tries);
    Game next = *g; place(&next, s, c);
    u64 w = winners(&next, s);
    if (!w || winners(&next, !s)) continue;
    if (w & (w - 1)) return c;
    int reply = __builtin_ctzll(w); place(&next, !s, reply);
    if (attack(&next, s, n - 1) >= 0) return c;
  }
  return -1;
}
static u64 key_of(const Game *g, int s) {
  u64 k = s ? 0x9e3779b97f4a7c15ull : 0;
  for (int side = 0; side < 2; side++) for (int i = 0, n = g->len[side]; i < n; i++) k ^= ZOB[side][draws ? 1 : n - i][g->at[side][i]];
  return k;
}
static int options(const Game *g, int s, int hint, uint8_t *out, int most) {   /* the most promising squares, best first */
  u64 all = g->on[0] | g->on[1], near = 0; int score[64], n = 0;
  for (u64 m = all; m; m &= m - 1) near |= NEAR[__builtin_ctzll(m)];
  if (!all) near = ~0ull;
  if (AREA < 64) near &= BIT(AREA) - 1;
  for (u64 m = near & ~all; m; m &= m - 1) {
    int c = __builtin_ctzll(m), v = c == hint ? 1 << 30 : MIN(4000, past[s][c]);
    if (c != hint) for (int i = 0; i < THRU[c]; i++) {
      int a = __builtin_popcountll(THROUGH[c][i] & g->on[s]), o = __builtin_popcountll(THROUGH[c][i] & g->on[!s]);
      if (!o) v += 100 + WORTH[a + 1]; else if (!a) v += WORTH[o + 1] * 4 / 5;
    }
    int i = n < most ? n++ : v > score[n - 1] ? n - 1 : -1;
    if (i < 0) continue;
    for (; i && score[i - 1] < v; i--) { score[i] = score[i - 1]; out[i] = out[i - 1]; }
    score[i] = v; out[i] = (uint8_t)c;
  }
  return n;
}
static int search(const Game *g, int s, int depth, int ply, int lo, int hi) {   /* how good this is for side s */
  if (!(++nodes & 1023) && (now_ms() > stop_at || atomic_load(&halt))) time_up = 1;
  if (time_up || full(g)) return 0;
  if (winners(g, s)) return WIN - ply - 1;
  u64 danger = winners(g, !s);
  if (danger & (danger - 1)) return -(WIN - ply - 2);              /* two threats and one move: can't stop both */
  if (ply > 48) return judge(g, s);
  if (depth <= 0 && !danger) return sharp && attack(g, s, sharp) >= 0 ? WIN / 2 - ply : judge(g, s);
  u64 key = key_of(g, s); Memo *m = &memo[key & (SLOTS - 1)]; int hint = -1;
  if (m->key == key) {
    hint = m->move;
    if (m->depth >= depth && abs(m->value) < SURE && (m->kind == 3 || (m->kind == 1 && m->value >= hi) || (m->kind == 2 && m->value <= lo))) return m->value;
  }
  uint8_t list[20]; int n = 1, from = lo, best = -2 * WIN, pick = 0;
  if (danger) list[0] = (uint8_t)__builtin_ctzll(danger); else n = options(g, s, hint, list, 18);
  int next = danger ? depth : depth - 1;                           /* a forced reply doesn't use up any depth */
  for (int i = 0; i < n; i++) {
    Game after = *g; place(&after, s, list[i]);
    int v;
    if (!i) v = -search(&after, !s, next, ply + 1, -hi, -lo);
    else {
      v = -search(&after, !s, i > 7 && depth > 2 ? next - 1 : next, ply + 1, -lo - 1, -lo);
      if (v > lo) v = -search(&after, !s, next, ply + 1, -hi, -lo);
    }
    if (time_up) return 0;
    if (v > best) { best = v; pick = list[i]; }
    if (v > lo) lo = v;
    if (lo >= hi) { if (depth > 0) past[s][list[i]] += depth * depth * 100; break; }
  }
  *m = (Memo){key, best, (int8_t)MAX(depth, 0), best >= hi ? 1 : best <= from ? 2 : 3, (uint8_t)pick};
  return best;
}
static void wake_bot(void) { static int used; if (used) memset(memo, 0, sizeof memo); used = 1;   /* it starts out empty */
  if (!ZOB[0][0][0]) for (u64 *z = &ZOB[0][0][0], *end = z + sizeof ZOB / 8; z < end; z++) *z = rnd(); }
static int saw;                                                    /* how deep the last search got */
static int choose(const Game *g, int s, int level) {
  u64 all = g->on[0] | g->on[1], now = winners(g, s);
  if (now) return __builtin_ctzll(now);
  uint8_t list[64]; int n, slip = chance() * 100 < LEVELS[level].slip + (N == 3 && level == 1 ? 10 : 0);   /* 3x3 is so small that med would see everything */
  nodes = time_up = saw = 0; sharp = LEVELS[level].sharp; memset(past, 0, sizeof past);
  if (!g->len[s]) {                                                /* open near the middle, a little differently each time */
    double mid = (N - 1) / 2.0; n = 0;
    for (int c = 0; c < AREA; c++) if (!(all & BIT(c)) && fabs(c % N - mid) < 1 && fabs(c / N - mid) < 1) list[n++] = (uint8_t)c;
    if (n && (!all || level < 2)) return list[rnd() % (u64)n];
  }
  if (slip) { n = options(g, s, -1, list, 6); return list[rnd() % (u64)n]; }
  if ((now = winners(g, !s))) return __builtin_ctzll(now);
  double start = now_ms();
  if (sharp) {                                                     /* first, look for a win nobody can stop */
    stop_at = start + LEVELS[level].ms / 4.0;
    for (int k = 1; k < 16 && !time_up; k++) { int c = attack(g, s, k); if (c >= 0) return c; }
    time_up = 0;
  }
  stop_at = start + LEVELS[level].ms;
  n = options(g, s, -1, list, 64);
  int answer = list[0];
  for (int d = 1; d <= MIN(LEVELS[level].deep, draws ? AREA - g->len[0] - g->len[1] : 99); d++) {
    int best = -2 * WIN, at = 0;
    for (int i = 0; i < n; i++) {
      Game after = *g; place(&after, s, list[i]);
      int v = -search(&after, !s, d - 1, 1, -2 * WIN, -best);
      if (time_up) break;
      if (v > best) { best = v; at = i; answer = list[i]; }
    }
    if (time_up) break;
    for (; at; at--) list[at] = list[at - 1];
    list[0] = (uint8_t)answer; saw = d;
    if (abs(best) > SURE) break;                                   /* it can see the end from here */
  }
  return answer;
}

/* ---------- the match: side 0 is you (x), side 1 is the bot (o) ---------- */
static int size = 0, level = 1, turn, first, over, winner, wins[2], cursor, showing /* the highlight. 0: hidden, 1: the mouse is on the board, 2: using the keys */, pipes[2], thinking, asked, reply = -1;
static Game game, question;
static u64 row_won;
static double born[64], won_at, asked_at, leaving, roast_at;       /* leaving: until when a second ctrl c exits */
static const char *roast = "";
static pthread_t bot;
static double nudged; static int nudge_old;                        /* when you last tried a taken square, and if it was the faded one */
static int streak;                                                 /* wins in a row, or losses if negative */

/* ---------- one line in ~/.xoxo, so it opens on the board and bot you last played ---------- */
static const char *settings_path(const char *end) {
  static char path[1024]; const char *home = getenv("HOME");
  snprintf(path, sizeof path, "%s/.xoxo%s", home && *home ? home : ".", end); return path;
}
static void load(void) {
  char line[128] = ""; int b = 0, l = -1, d = 0; unsigned bg = 1u << 24; FILE *f = fopen(settings_path(""), "r"); if (!f) return;
  if (fgets(line, sizeof line, f) && (sscanf(line, "board %d level %d draws %d bg %x", &b, &l, &d, &bg) >= 3 || sscanf(line, "you %*d bot %*d board %d level %d", &b, &l) == 2)) {
    for (int i = 0; i < BOARDS; i++) if (SIZES[i].n == b) size = i;
    if (l >= 0 && l < 3) level = l;
    draws = d == 1; if (bg < 1u << 24) seen_bg = bg;
  }
  fclose(f);
}
static void save(void) {                                           /* written beside it, then swapped in, so it can't be left half done */
  char tmp[1024]; snprintf(tmp, sizeof tmp, "%s", settings_path(".tmp"));
  FILE *f = fopen(tmp, "w"); if (!f) return;
  int ok = (seen_bg < 1u << 24 ? fprintf(f, "board %d level %d draws %d bg %06x\n", SIZES[size].n, level, draws, seen_bg)
                                : fprintf(f, "board %d level %d draws %d\n", SIZES[size].n, level, draws)) > 0;
  if (fclose(f) || !ok || rename(tmp, settings_path(""))) remove(tmp);
}

typedef struct { double at; float x, y, vx, vy; } Bit;
static Bit bits[34]; static int n_bits, wide_board;
static int cols, rows, board_x, board_y, cell;                     /* cell: 0 while the window is too small to play in */

static void *bot_main(void *id) { uint8_t m[2] = {(uint8_t)choose(&question, 1, level), (uint8_t)(intptr_t)id}; if (write(pipes[1], m, 2)) {} return 0; }
static void hush_bot(void) { if (thinking) { atomic_store(&halt, 1); pthread_join(bot, 0); atomic_store(&halt, 0); thinking = 0; } reply = -1; }
static void ask_bot(void) {
  question = game; asked = (asked + 1) & 127; asked_at = now_ms();
  thinking = !pthread_create(&bot, 0, bot_main, (void *)(intptr_t)asked);
}
static void new_roast(void) {
  const char *was = roast;
  static char counted[32];
  int run = abs(streak), lost = winner == 1;
  if (run > 2 && rnd() % 4 == 0 && was != counted) {
    snprintf(counted, sizeof counted, lost ? "thats %d Ls in a row lmao" : "%d in a row?? stop", run); roast = counted;
  } else do {
    if (winner < 0) roast = DREW[rnd() % COUNT(DREW)];
    else if (lost) roast = LOST[rnd() % COUNT(LOST)];
    else if (wins[1] > wins[0] && rnd() % 3 == 0) roast = WON_BEHIND[rnd() % COUNT(WON_BEHIND)];
    else if (level == 2 && rnd() % 2) roast = WON_MAD[rnd() % COUNT(WON_MAD)];
    else roast = WON[rnd() % COUNT(WON)];
  } while (roast == was);
  roast_at = now_ms() + 2200;
}
static void fresh(int same_game) {
  hush_bot();
  if (!same_game) { first = 0; set_board(size); cursor = N / 2 * N + N / 2; wake_bot(); }
  memset(&game, 0, sizeof game); over = n_bits = 0; turn = first;
  if (turn) ask_bot();
}
static void play(int c) {
  if (over) return;
  if ((game.on[0] | game.on[1]) & BIT(c)) { if (!turn) { nudged = now_ms(); nudge_old = game.len[0] == KEEP && game.at[0][0] == c; } return; }
  nudged = 0;
  place(&game, turn, c); born[c] = now_ms();
  if ((row_won = row_of(&game, turn, c))) {
    over = 1; winner = turn; won_at = born[c];
    wins[turn]++;                                                  /* only since you opened it, and only for the trash talk */
    streak = turn ? MIN(streak, 0) - 1 : MAX(streak, 0) + 1; new_roast();
    for (n_bits = 0; n_bits < COUNT(bits); n_bits++)
      bits[n_bits] = (Bit){won_at + 80 + chance() * 250, (float)(board_x + chance() * wide_board), rows * .6f, (float)(chance() - .5) * 34, (float)-(8 + chance() * 16)};
  } else if (full(&game)) { over = 1; winner = -1; won_at = born[c]; streak = 0; new_roast(); }   /* a draw */
  else if ((turn = !turn)) ask_bot();
}
static void again(void) { first = !first; fresh(1); }              /* take turns going first */
static int my_go(void) { return !over && !turn; }
static void set_size(int n) { size = n; fresh(0); save(); }
static void set_draws(int n) { draws = n; fresh(0); save(); }
static void set_level(int n) { level = n; fresh(0); save(); }

/* ---------- drawing ----------
   each character is split into a top and bottom half, which makes small square pixels.
   marks are measured as shapes, so their edges come out soft at any size.
   only the characters that changed are ever sent to the terminal.
   the background is never painted: it stays whatever the terminal already has. */
#define RGB(r, g, b) ((u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
#define NONE 0xffffffffu
#define HALF 0x2580
#define LOWER 0x2584
typedef struct { u32 ch, fg, bg; uint8_t bold, text; } Cell;
typedef struct { int y, x, w, pick; } Zone;                        /* a clickable label. pick: a board, or BOARDS + a bot, or BOARDS + 3 + draws */
static Cell *grid, *shown; static u32 *px;
static u32 BASE, FORE, YOU, LOSS;                                  /* the terminal's own background, then colours that show up on it */
static Zone zones[BOARDS + 5]; static int n_zones, rich;
/* flat: macos terminal leaves gaps in half blocks, so there each square pixel is two blank characters, and the board is a
   checkerboard instead of lines. across: characters per pixel sideways. down: pixels per character downwards. seam: line thickness */
static int flat, across = 1, down = 2, seam = 1;
static char *buf; static size_t used, room;

static u32 mix(u32 a, u32 b, double t) {
  u32 c = 0; for (int s = 0; s < 24; s += 8) { int x = a >> s & 255, y = b >> s & 255; c |= (u32)(x + (y - x) * t + .5) << s; } return c;
}
static void colours(u32 base) {
  int dark = (base >> 16) * 3 + (base >> 8 & 255) * 6 + (base & 255) < 1280;
  BASE = base; FORE = dark ? RGB(244, 243, 246) : RGB(22, 21, 25); YOU = dark ? RGB(255, 111, 94) : RGB(224, 72, 54); LOSS = dark ? RGB(255, 56, 66) : RGB(214, 24, 38);
}
static void emit(const char *s, size_t n) { if (used + n > room) { room = (used + n) * 2; if (!(buf = realloc(buf, room))) abort(); } memcpy(buf + used, s, n); used += n; }
static void flush(void) { for (size_t i = 0; i < used;) { ssize_t n = write(1, buf + i, used - i); if (n > 0) i += (size_t)n; else if (errno != EINTR && errno != EAGAIN) break; } used = 0; }
static void send_colour(int kind, u32 c) {
  if (c == BASE) { emit(kind == 48 ? ";49" : ";39", 3); return; }
  char t[32]; int r = c >> 16, g = c >> 8 & 255, b = c & 255;
  if (rich) { emit(t, (size_t)snprintf(t, sizeof t, ";%d;2;%d;%d;%d", kind, r, g, b)); return; }
  static const int STEP[] = {0, 95, 135, 175, 215, 255};           /* older terminals: the closest of their 256 colours */
  int v[3] = {r, g, b}, i[3], off = 0, grey = MAX(0, MIN(23, ((r + g + b) / 3 - 3) / 10)), off2 = 0;
  for (int k = 0; k < 3; k++) {
    i[k] = 0; for (int j = 1; j < 6; j++) if (abs(STEP[j] - v[k]) < abs(STEP[i[k]] - v[k])) i[k] = j;
    off += (STEP[i[k]] - v[k]) * (STEP[i[k]] - v[k]); off2 += (8 + grey * 10 - v[k]) * (8 + grey * 10 - v[k]);
  }
  emit(t, (size_t)snprintf(t, sizeof t, ";%d;5;%d", kind, off <= off2 ? 16 + 36 * i[0] + 6 * i[1] + i[2] : 232 + grey));
}
static int text(int y, int x, const char *s, u32 fg, u32 bg, int bold) {   /* returns the width */
  int from = x;
  for (const uint8_t *p = (const uint8_t *)s; *p; x++) {
    u32 ch = *p++;
    if (ch >= 0xe0) { ch = (ch & 15) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u); p += 2; } else if (ch >= 0xc0) ch = (ch & 31) << 6 | (*p++ & 63u);
    if (y < 0 || y >= rows || x < 0 || x >= cols || fg == NONE) continue;
    Cell *c = &grid[y * cols + x]; c->ch = ch; c->fg = fg; c->bold = (uint8_t)bold; c->text = 1; if (bg != NONE) c->bg = bg;
  }
  return x - from;
}
static void centre(int y, const char *s, u32 fg, u32 bg, int bold) { text(y, (cols - text(0, 0, s, NONE, NONE, 0)) / 2, s, fg, bg, bold); }

static double to_line(double x, double y, double x1, double y1, double x2, double y2) {
  double dx = x2 - x1, dy = y2 - y1, d = dx * dx + dy * dy, t = d > 0 ? ((x - x1) * dx + (y - y1) * dy) / d : 0;
  t = t < 0 ? 0 : t > 1 ? 1 : t; dx = x - x1 - dx * t; dy = y - y1 - dy * t; return sqrt(dx * dx + dy * dy);
}
static int covers(int side, double x, double y, double k, double p, double grow) {   /* is this point inside the mark? p: how much is drawn so far */
  double m = k / 2, thick = MAX(.62, k * .085) * grow, r = k * .27 * grow;
  x -= m; y -= m;
  if (side) return fabs(sqrt(x * x + y * y) - k * .3 * grow) < thick && (p >= 1 || fmod(atan2(x, -y) + 2 * M_PI, 2 * M_PI) <= p * 2 * M_PI);
  double one = MIN(1, p * 2) * 2 * r, two = (p * 2 - 1) * 2 * r;
  return to_line(x, y, -r, -r, one - r, one - r) < thick || (two > 0 && to_line(x, y, r, -r, r - two, two - r) < thick);
}
static void stamp(u32 *at, int wide, int side, int k, double p, double alpha, double grow) {
  int tiny = flat ? k == 5 : k < 6 || (!side && k < 9 && grow < 1.2), gap = k < 6 && !flat ? 0 : 1, e = k - 1 - (flat ? 2 : 0);   /* too small for smooth edges: placed pixel by pixel */
  for (int y = 0; y < k; y++) for (int i = 0; i < k * across; i++) {
    double a = 0; int x = i / across;
    if (tiny) {
      int u = flat ? x - 1 : x, v = flat ? y - 1 : y, ends = (!u || u == e) + (!v || v == e);
      if (flat) a = u >= 0 && v >= 0 && u <= e && v <= e && (side ? ends : u == v || u + v == e);
      else a = side ? ends == 1 || (ends == 2 && k == 3) : x >= gap && x < k - gap && (x == y || x + y == e);
      if (p * k * k <= y * k + x) a = 0;
    } else { for (int j = 0; j < 16; j++) a += covers(side, (i + (j % 4 + .5) / 4) / across, y + (j / 4 + .5) / 4, k, p, grow); a /= 16; }
    if (a > 0) at[y * wide + i] = mix(at[y * wide + i], side ? FORE : YOU, a * alpha);
  }
}
static void show_pixels(int y0, int x0, int wide, int high) {
  for (int y = 0; y < high; y++) for (int x = 0; x < wide; x++) { Cell *c = &grid[(y0 + y) * cols + x0 + x]; c->ch = flat ? ' ' : HALF; c->fg = px[y * down * wide + x]; c->bg = px[(y * down + down - 1) * wide + x]; }
}
static void draw_board(double now) {
  int span = cell * N - seam, wide = span * across, high = (span + down - 1) / down, k = cell - seam;
  u32 line = over && winner == 1 ? mix(BASE, LOSS, .8) : mix(BASE, FORE, .3), tint = mix(BASE, YOU, .3);   /* lose, and the board goes red */
  u32 square = over && winner == 1 ? mix(BASE, LOSS, .4) : mix(BASE, FORE, .13);
  if (!rich) { int dark = FORE > BASE; tint = dark ? RGB(95, 0, 0) : RGB(255, 215, 215); if (over && winner == 1) square = dark ? tint : RGB(255, 175, 175); }   /* the nearest of 256 colours would be muddy */
  for (int i = 0; i < wide * high * down; i++) px[i] = flat && (i / wide / cell + i % wide / across / cell) % 2 ? square : BASE;
  if (my_go() && showing) for (int y = 0; y < k; y++) for (int x = 0; x < k * across; x++)
    if (k < 7 || flat || (x / across && x / across < k - 1) || (y && y < k - 1)) px[(cursor / N * cell + y) * wide + cursor % N * cell * across + x] = tint;
  for (int i = 1; seam && i < N; i++) {
    for (int j = 0; j < wide; j++) px[(i * cell - 1) * wide + j] = line;
    for (int j = 0; j < span * across; j++) px[j / across * wide + (i * cell - 1) * across + j % across] = line;
  }
  for (int letters = 0; letters < 2; letters++) {                  /* shapes first, then letters on top where there's no room for shapes */
    if (letters) show_pixels(board_y, board_x, wide, high);
    if (letters != (flat && k < 4)) continue;
    for (int s = 0; s < 2; s++) for (int i = 0; i < game.len[s]; i++) {
      int c = game.at[s][i], won = over && (row_won & BIT(c)), going = !over && s == turn && game.len[s] == KEEP && !i;
      double beat = won && now - won_at < 1400 ? sin((now - won_at) / 110) : 0, p = (now - born[c]) / 130;
      double alpha = over ? won ? 1 - MAX(0, beat) * .25 : winner < 0 ? .55 : .3 : going ? .38 : 1;
      if (!letters) { stamp(&px[c / N * cell * wide + c % N * cell * across], wide, s, k, MIN(1, p), alpha, 1 + beat * .1); continue; }
      static const char *ART[2][2][3] = {{{"\\/", "/\\"}, {"\\  /", " >< ", "/  \\"}}, {{"/\\", "\\/"}, {" __ ", "/  \\", "\\__/"}}};
      for (int y = 0; y < k; y++) text(board_y + c / N * cell + y, board_x + c % N * cell * across + 1, ART[s][k - 2][y], mix(BASE, s ? FORE : YOU, alpha), NONE, 1);
    }
  }
}
static void pills(int y, int x, int row) {                         /* row 0: boards, 1: bots, 2: draws */
  char label[40];
  for (int i = 0, chosen = row == 2 ? draws : row ? level : size; i < (row == 2 ? 2 : row ? 3 : BOARDS); i++) {
    if (row) snprintf(label, sizeof label, "%s", row == 2 ? i ? "on" : "off" : LEVELS[i].name); else snprintf(label, sizeof label, "%d×%d", SIZES[i].n, SIZES[i].n);
    int w = text(y, x, label, i == chosen ? YOU : mix(BASE, FORE, .6), NONE, i == chosen);
    if (i != chosen) zones[n_zones++] = (Zone){y, x - 1, w + 2, row == 2 ? BOARDS + 3 + i : row ? BOARDS + i : i};
    x += w + 2;
  }
}
static int fit(int w, int h) { return MIN(w / across + seam, h * down + seam) / N; }

static int draw(void) {                                            /* returns how many ms until it needs drawing again, or -1 */
  struct winsize ws; double now = now_ms(); int wait = -1;
  if (ioctl(1, TIOCGWINSZ, &ws) || !ws.ws_col || !ws.ws_row) { ws.ws_col = 80; ws.ws_row = 24; }
  if (ws.ws_col != cols || ws.ws_row != rows) {
    cols = ws.ws_col; rows = ws.ws_row; size_t n = (size_t)(cols * rows);
    grid = realloc(grid, n * sizeof *grid); shown = realloc(shown, n * sizeof *shown); px = realloc(px, (n + 256) * 2 * sizeof *px);
    if (!grid || !shown || !px) abort();
    memset(shown, 255, n * sizeof *shown);
  }
  int lost = over && winner == 1, drew = over && winner < 0, fading = my_go() && game.len[0] == KEEP, sure = now < leaving;
  if (over && now >= roast_at) new_roast();                        /* it has more to say */
  n_zones = 0;
  for (int i = 0; i < cols * rows; i++) grid[i] = (Cell){' ', FORE, BASE, 0, 0};
  u32 hint = mix(BASE, FORE, .6), loud = FORE;
  enum { SIDE = 27 };
  int beside = fit(cols - SIDE - 8, rows - 2), above = cols >= 46 ? fit(cols - 4, rows - 8) : 0;
  cell = MAX(beside, above);
  int wide = (cell * N - seam) * across, high = (cell * N - seam + down - 1) / down;
  char say[64], rule[40], under[40];
  snprintf(say, sizeof say, "%s", over ? roast : turn ? "bot’s turn" : "your turn");
  snprintf(rule, sizeof rule, draws ? "full board is a draw." : "only your last %d stay.", KEEP);
  snprintf(under, sizeof under, lost ? "bot wins." : drew ? "its a draw." : over ? "you win!" : turn ? "it’s cooking…" : now - nudged < 2500 ? nudge_old ? "it goes after u play" : "that one’s taken" : fading ? "your faded x vanishes next" : "%d in a row wins.", NEED);
  const char *bye = sure ? "ctrl c again to exit" : "ctrl c twice to exit";
  u32 say_fg = lost ? LOSS : drew || turn ? loud : YOU;
  if (cell < (flat ? 2 : 4)) {
    cell = 0;
    centre(rows / 2 - 1, "make this window bigger", loud, NONE, 1);
    if (size && cols > 34) centre(rows / 2, "or press tab for a smaller board", hint, NONE, 0);
  } else if (beside >= above) {                                    /* the usual: big board, with everything else beside it */
    wide_board = wide; board_x = (cols - wide - 4 - SIDE) / 2; board_y = (rows - high) / 2; draw_board(now);
    const char *keys[] = {over ? "enter run it back" : "enter play", "tab   change board", "b     change bot", "r     start over", "d     draws on or off", bye};
    int x = board_x + wide + 4, big = rows >= 36 ? 17 : rows >= 26 ? 11 : 9, big_rows = (big + 1) / 2, left = rows - 11;
    int show_keys = left >= 7; if (show_keys) left -= 7;           /* the mark and the keys only show if they fit */
    int show_mark = left >= big_rows + 1; if (show_mark) left -= big_rows + 1;
    int y = 1 + left / 2;
    if (show_mark) {
      if (flat) big = big_rows;
      for (int i = 0; i < big * across * big_rows * down; i++) px[i] = BASE;
      if (!drew) stamp(px, big * across, over ? winner : turn, big, 1, 1, 1.35); show_pixels(y, x, big * across, big_rows); y += big_rows + 1;
    }
    text(y, x, say, say_fg, NONE, 1); text(y + 1, x, under, hint, NONE, 0); text(y + 2, x, rule, hint, NONE, 0);
    text(y + 4, x, "board", hint, NONE, 0); pills(y + 4, x + 8, 0);
    text(y + 6, x, "bot", hint, NONE, 0); pills(y + 6, x + 8, 1);
    text(y + 8, x, "draws", hint, NONE, 0); pills(y + 8, x + 8, 2);
    if (show_keys) for (int i = 0; i < 6; i++) {
      int hot = i == 5 && sure;
      text(y + 10 + i, x, keys[i], hot ? loud : hint, NONE, hot);
    }
  } else {                                                         /* a tall, narrow window: board on top, the rest underneath */
    wide_board = wide; board_x = (cols - wide) / 2; board_y = 4 + (rows - 8 - high) / 2; draw_board(now);
    char both[96]; snprintf(both, sizeof both, "%d in a row. %s", NEED, rule);
    centre(1, say, say_fg, NONE, 1); centre(2, over || turn || fading || now - nudged < 2500 ? under : both, hint, NONE, 0);
    pills(rows - 3, (cols - 36) / 2, 0); pills(rows - 3, (cols - 36) / 2 + 23, 1);
    snprintf(both, sizeof both, "tab board   b bot   d draws   %s", bye);
    centre(rows - 2, sure || cols < 60 ? bye : both, sure ? loud : hint, NONE, sure);
  }
  int alive = 0;
  for (int i = 0; i < n_bits; i++) {
    double t = (now - bits[i].at) / 1000; if (t > 2.4) continue;
    alive = 1; if (t < 0) continue;
    int x = (int)lround(bits[i].x + bits[i].vx * t), y = (int)lround(bits[i].y + bits[i].vy * t + 16 * t * t);
    if (x < 0 || x >= (beside >= above ? board_x + wide + 2 : cols) || y < 0 || y >= rows) continue;
    Cell *c = &grid[y * cols + x]; if (c->text) continue;
    if (c->ch == HALF) c->bg = mix(c->fg, c->bg, .5);
    c->ch = winner ? 'L' : 'x'; c->fg = winner ? LOSS : YOU; c->bold = 1;
  }
  if (!alive) n_bits = 0;

  emit("\x1b[?2026h", 8); size_t empty = used; u32 fg = NONE, bg = NONE; int bold = -1, at = -1; char t[32];
  for (int i = 0; i < cols * rows; i++) {
    Cell c = grid[i], *was = &shown[i];
    if (c.ch == HALF && c.fg == c.bg) c.ch = ' ';
    if (c.ch == HALF && c.fg == BASE) { c.ch = LOWER; c.fg = c.bg; c.bg = BASE; }   /* so the empty half is really left empty */
    if (c.ch == ' ') { c.fg = FORE; c.bold = 0; }
    if (c.ch == was->ch && c.fg == was->fg && c.bg == was->bg && c.bold == was->bold) continue;
    *was = c;
    if (at != i || i % cols == 0) emit(t, (size_t)snprintf(t, sizeof t, "\x1b[%d;%dH", i / cols + 1, i % cols + 1));
    if (c.bold != bold || (c.fg != fg && c.ch != ' ') || c.bg != bg) {
      emit(c.bold ? "\x1b[1" : "\x1b[22", c.bold ? 3 : 4);
      if (c.fg != fg && c.ch != ' ') send_colour(38, fg = c.fg);
      if (c.bg != bg) send_colour(48, bg = c.bg);
      emit("m", 1); bold = c.bold;
    }
    if (c.ch < 128) t[0] = (char)c.ch, emit(t, 1);
    else if (c.ch < 2048) t[0] = (char)(192 | c.ch >> 6), t[1] = (char)(128 | (c.ch & 63)), emit(t, 2);
    else t[0] = (char)(224 | c.ch >> 12), t[1] = (char)(128 | (c.ch >> 6 & 63)), t[2] = (char)(128 | (c.ch & 63)), emit(t, 3);
    at = i + 1;
  }
  if (used == empty) used = 0; else { emit("\x1b[0m\x1b[?2026l", 12); flush(); }

  int moving = alive || (over && now - won_at < 1450);
  for (int s = 0; s < 2 && !moving; s++) if (game.len[s] && now - born[game.at[s][game.len[s] - 1]] < 150) moving = 1;
  if (moving) wait = 16;
  else if (over) wait = (int)(roast_at - now) + 1;
  if (sure) { int w = (int)(leaving - now) + 1; if (wait < 0 || w < wait) wait = w; }
  if (now - nudged < 2500) { int w = (int)(nudged + 2500 - now) + 1; if (wait < 0 || w < wait) wait = w; }
  if (reply >= 0) { int w = MAX(0, (int)(asked_at + 180 - now) + 1); if (wait < 0 || w < wait) wait = w; }
  return wait;
}

/* ---------- coming and going: always hand the terminal back as it was ---------- */
static struct termios before; static int up;
static void put(const char *s) { emit(s, strlen(s)); flush(); }
static void start(void) {
  struct termios raw = before; cfmakeraw(&raw); tcsetattr(0, TCSAFLUSH, &raw); up = 1; cols = 0;
  put("\x1b[?1049h\x1b[?25l\x1b[?7l\x1b[?1003h\x1b[?1006h\x1b[?1004h\x1b]11;?\x1b\\");                              /* the last one asks for its background. the board is drawn straight away, then again if the answer changes anything */
}
static void stop(void) { if (!up) return; up = 0; used = 0; put("\x1b[?1004l\x1b[?1006l\x1b[?1003l\x1b[?7h\x1b[0m\x1b[?25h\x1b[?1049l"); tcsetattr(0, TCSAFLUSH, &before); }
static void quit(int status) {
  stop();
  _exit(status);
}
static void on_signal(int s) { int keep = errno; uint8_t m[2] = {(uint8_t)(128 + s), 0}; if (write(pipes[1], m, 2)) {} errno = keep; }

/* ---------- keys and mouse ---------- */
static int reveal(void) { int was = showing; showing = 2; return !was; }   /* the first press only shows where you are */
static void move(int dx, int dy) { if (reveal()) return; cursor = (cursor / N + dy + N) % N * N + (cursor % N + dx + N) % N; }
static void mouse(int button, int x, int y, int down) {
  if (button & 64) return;                                         /* scrolling */
  int c = -1;
  if (cell && x >= board_x && y >= board_y) { int cx = (x - board_x) / across / cell, cy = (y - board_y) * down / cell; if (cx < N && cy < N) c = cy * N + cx; }
  if (c >= 0) { cursor = c; showing = 1; } else if (showing == 1 || button & 32) showing = 0;
  if (button & 32) return;
  if (!down || button & 3) return;
  for (int i = 0; i < n_zones; i++) if (zones[i].y == y && x >= zones[i].x && x < zones[i].x + zones[i].w) {
    if (zones[i].pick < BOARDS) set_size(zones[i].pick); else if (zones[i].pick >= BOARDS + 3) set_draws(zones[i].pick - BOARDS - 3); else set_level(zones[i].pick - BOARDS);
    return;
  }
  if (c < 0) return;
  if (over) { if (now_ms() - won_at > 600) again(); } else if (my_go()) play(c);
}
static void key(int k) {
  switch (k) {
    case 3: case 4: if (now_ms() < leaving) quit(0); leaving = now_ms() + 2000; break;
    case 26: stop(); raise(SIGSTOP); start(); break;
    case 'k': move(0, -1); break;
    case 'j': move(0, 1); break;
    case 'l': move(1, 0); break;
    case 'h': move(-1, 0); break;
    case '\r': case '\n': case ' ': if (over) { if (now_ms() - won_at > 350) again(); } else if (my_go() && cell && !reveal()) play(cursor); break;
    case '\t': set_size((size + 1) % BOARDS); break;
    case 'b': case 'B': set_level((level + 1) % 3); break;
    case 'd': case 'D': set_draws(!draws); break;
    case 'r': case 'R': if (over) again(); else fresh(1); break;
  }
}
static void typed(void) {
  static uint8_t in[512]; static int n;
  ssize_t got = read(0, in + n, sizeof in - (size_t)n);
  if (got <= 0) { if (got < 0 && errno == EINTR) return; quit(129); }
  n += (int)got; int i = 0;
  while (i < n) {
    if (in[i] != 27) { key(in[i++]); continue; }
    if (i + 1 == n) break;
    if (in[i + 1] == ']') {                                        /* the terminal telling us its background */
      int e = i + 2; while (e < n && in[e] != 7 && in[e] != 27) e++;
      if (e == n || (in[e] == 27 && e + 1 == n)) { if (n - i > 64) i = n; break; }
      char t[48]; int w = MIN(e - i - 2, 47); unsigned c[3]; memcpy(t, in + i + 2, (size_t)w); t[w] = 0;
      char *v = strstr(t, "rgb");
      if (v && (v = strchr(v, ':')) && sscanf(v, ":%2x%*[0-9a-fA-F]/%2x%*[0-9a-fA-F]/%2x", &c[0], &c[1], &c[2]) == 3) { u32 bg = RGB(c[0], c[1], c[2]); if (bg != BASE) { colours(bg); cols = 0; } if (bg != seen_bg) { seen_bg = bg; save(); } }
      i = e + (in[e] == 27 ? 2 : 1); continue;
    }
    if (in[i + 1] != '[' && in[i + 1] != 'O') { i++; continue; }
    int e = i + 2; while (e < n && (in[e] < '@' || in[e] > '~')) e++;
    if (e == n) { if (n - i > 64) i = n; break; }                  /* the rest of it is still on its way */
    int b, x, y;
    if (in[e] >= 'A' && in[e] <= 'D') key("kjlh"[in[e] - 'A']);
    else if ((in[e] == 'M' || in[e] == 'm') && in[i + 2] == '<') {
      char t[32]; int w = MIN(e - i - 3, 31); memcpy(t, in + i + 3, (size_t)w); t[w] = 0;
      if (sscanf(t, "%d;%d;%d", &b, &x, &y) == 3) mouse(b, x - 1, y - 1, in[e] == 'M');
    }
    else if (in[e] == 'O' && e == i + 2 && in[i + 1] == '[' && showing == 1) showing = 0;   /* you switched to another window */
    i = e + 1;
  }
  memmove(in, in + i, (size_t)(n -= i));
}

int main(int argc, char **argv) {
  load();
  for (int i = 1; i < argc; i++) {
    const char *a = argv[i]; int ok = 0;
    for (int k = 0; k < BOARDS; k++) {
      char x[16]; snprintf(x, sizeof x, "%dx%d", SIZES[k].n, SIZES[k].n);
      if ((a[0] == x[0] && !a[1]) || !strcasecmp(a, x)) size = k, ok = 1;
    }
    for (int k = 0; k < 3; k++) if (!strcasecmp(a, LEVELS[k].name)) level = k, ok = 1;
    if (!strcasecmp(a, "draws") || !strcasecmp(a, "nodraws")) draws = strcasecmp(a, "draws") == 0, ok = 1;
    if (ok) continue;
    if (!strcmp(a, "-h") || !strcmp(a, "--help") || !strcmp(a, "help")) { fputs(HELP, stdout); return 0; }
    fprintf(stderr, "xoxo doesn't know \"%s\".\n\n%s", a, HELP); return 1;
  }
  if (!isatty(0) || !isatty(1) || tcgetattr(0, &before)) { fputs("xoxo needs a real terminal window to play in.\n", stderr); return 1; }
  const char *ct = getenv("COLORTERM"), *tp = getenv("TERM_PROGRAM"), *tm = getenv("TERM");
  if (tp && !strcmp(tp, "Apple_Terminal")) { flat = 1; across = 2; down = 1; seam = 0; }
  rich = (ct && (strstr(ct, "truecolor") || strstr(ct, "24bit"))) || (tp && (!strcmp(tp, "iTerm.app") || !strcmp(tp, "WezTerm") || !strcmp(tp, "ghostty") || !strcmp(tp, "vscode")))
    || (tm && (strstr(tm, "kitty") || strstr(tm, "ghostty") || strstr(tm, "direct")));
  struct timespec t; clock_gettime(CLOCK_REALTIME, &t); seed ^= (u64)t.tv_nsec << 20 ^ (u64)t.tv_sec ^ (u64)getpid() << 40; rnd();
  if (pipe(pipes)) { perror("xoxo"); return 1; }
  struct sigaction act = {.sa_handler = on_signal}; sigemptyset(&act.sa_mask);
  int catch[] = {SIGWINCH, SIGTERM, SIGHUP, SIGINT}; for (int i = 0; i < 4; i++) sigaction(catch[i], &act, 0);
  const char *fb = getenv("COLORFGBG"), *last = fb ? strrchr(fb, ';') : 0;   /* until the terminal says, go with what it said last time */
  colours(seen_bg < 1u << 24 ? seen_bg : last && (!strcmp(last, ";15") || !strcmp(last, ";7")) ? RGB(255, 255, 255) : 0);
  set_board(size); start();
  fresh(0);

  for (struct pollfd on[2] = {{.fd = 0, .events = POLLIN}, {.fd = pipes[0], .events = POLLIN}};;) {
    int n = poll(on, 2, draw());                                   /* asleep, using nothing, until there is something to do */
    if (n > 0 && on[0].revents) typed();
    if (n > 0 && on[1].revents) {
      uint8_t m[2]; if (read(pipes[0], m, 2) != 2) continue;
      if (m[0] >= 128) { if (m[0] != 128 + SIGWINCH) quit(m[0]); }
      else if (thinking && m[1] == asked) { pthread_join(bot, 0); thinking = 0; reply = m[0]; }
    }
    if (reply >= 0 && now_ms() >= asked_at + 180) { int c = reply; reply = -1; play(c); }
  }
}
