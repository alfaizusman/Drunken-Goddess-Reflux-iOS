#include "DGRules.h"
#include <string.h>
namespace dgr {
/* Battle rules. Numbers come from the original data assets and native code
   (dgr-work/gameplay.json, dgr-work/re/economy.md, battle.md, progress.md). */

game_t G;

const drink_t drinks[D_COUNT] = {
	{"Hellmouth", 1, 0, 0, -1, 0},       {"Hellquila", 5, 0, 0, -1, 0},
	{"Water", -3, 0, 1, -1, 0},          {"Hellspirytus", 9, 0, 1, -1, 0},
	{"Lucifabsinthe", 1, 1, 0, C_HEAVENHELL, 0}, {"Belphemead", 1, 1, 0, C_BELL, 0},
	{"Asmoretto", 1, 1, 0, C_PUKEYKISS, 0},      {"Satavodka", 5, 1, 0, C_BREAK, 0},
	{"Mammotreau", 5, 1, 0, C_BLESSING, 0},      {"Leviavit", 5, 1, 0, C_RESET, 0},
	{"Beelzebourbon", 5, 1, 0, C_DOPING, 0},    {"Astaquila", 0, 0, 1, -1, 0},
};

const card_t cards[C_COUNT] = {
	{"Check", {1, 13, 25, 37}, 0, 0, 0},
	{"Double-Fist", {2, 14, 26, 38}, 0, 0, 0},
	{"Cool Off", {2, 14, 26, 38}, 0, 0, 0},
	{"Demon's Blessing", {10, 22, 34, 46}, 0, 0, 0},
	{"Bell of Confusion", {10, 22, 34, 46}, 0, 0, 0},
	{"Breakthrough", {2, 14, 26, 38}, 0, 0, 0},
	{"Doping", {1, 13, 25, 37}, 0, 0, 0},
	{"Heaven or Hell", {2, 14, 26, 38}, 0, 0, 0},
	{"Pukey Kiss", {-4, -3, -2, -1}, 1, 0, 0},
	{"Resetting Shot", {2, 14, 26, 38}, 0, 0, 0},
	{"Demon's Liver", {0, 0, 0, 0}, 0, 1, 0},
	{"Bad Buzz", {0, 0, 0, 0}, 0, 1, 0},
};

/* xorshift32; frand() mirrors FMath::FRand's 15-bit resolution */
static uint32_t rs = 0x2545F491;
void rng_seed(uint32_t s) { rs = s ? s : 0x2545F491; }
uint32_t rng(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
int rnd(int n) { return n > 0 ? (int)(rng() % (uint32_t)n) : 0; }
float frand(void) { return (rng() & 0x7fff) / 32767.0f; }

/* DT_PlayerLevelStatus */
#define MAX_PLEVEL 20
static const int16_t lv_xp[] = {0, 0, 30, 33, 37, 41, 45, 50, 54, 59, 64, 69, 75, 80, 86, 92, 98, 105, 111, 118, 125};
static const int16_t lv_xp_hard[] = {0, 0, 33, 38, 44, 50, 57, 64, 71, 79, 87, 96, 105, 114, 124, 134, 145, 156, 167, 179, 191};
static const int8_t lv_alc[] = {0, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34};
static const int8_t lv_trick[] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 2, 2, 2, 2, 2};
static const int8_t lv_hand[] = {0, 2, 3, 3, 3, 3, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 6, 6, 6, 6, 7};
static const int8_t lv_lp[] = {0, 0, 0, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3};

/* DA_GameLevel_0N: FamAlcoholMax per round, RerollCostBase */
static const int16_t fam_max[5][3] = {{6, 12, 18}, {36, 42, 48}, {66, 72, 78}, {108, 138, 168}, {6, 7, 8}};
static const int8_t reroll_base[5] = {10, 20, 30, 40, 50};
/* DA_GameLevel_05: 99 rounds in groups of nine (InternalLevel 1..12, the first group is eight rounds); Femme's
   max starts each group at ch_max[] and goes up by one per round. Changing bottles costs 60 from round 11. */
static const int16_t ch_max[12] = {6, 23, 42, 62, 83, 105, 128, 152, 177, 203, 230, 258};
static int fam_max_base(void)
{
	if(!G.challenge) return fam_max[G.level - 1][G.round - 1 < 3 ? G.round - 1 : 2];
	int k = G.round / 9;
	return ch_max[k] + (k ? G.round % 9 : G.round - 1);
}
int fam_table_level(void)
{
	if(!G.challenge) return G.level;
	if(G.ch_l4 && G.ch_round == G.round) return 4;
	return G.round <= 26 ? 1 : G.round <= 53 ? 2 : 3;
}
bool final_win_next(void)
{
	return G.challenge ? G.level_wins + 1 >= 99 : G.level == 4 && G.level_wins + 1 >= 3;
}
/* ChallengeRoundSkip: 5 rounds for 400 coins, 10 for 800, never past round 99 */
static int skip_cost(int n) { return n == 5 ? 400 : 800; }
bool challenge_can_skip(int n) { return G.challenge && G.coins >= skip_cost(n) && G.level_wins + 1 + n <= 99; }
void challenge_skip(int n)
{
	if(!challenge_can_skip(n)) return;
	add_coins(-skip_cost(n));
	G.level_wins += n; G.round = G.level_wins + 1;
	G.ch_round = 0; G.ch_l4 = false;
}

/* DA_GameLevel_0N.FamSkillItems: rule, weight x2, WeightScaling (2 = HalfDouble), ChangeCost */
typedef struct { uint8_t r, w2, scaling; int16_t cost; } fsi_t;
static const fsi_t fs1[] = {{1, 4, 0, 100}, {3, 1, 0, 50}, {4, 4, 0, 100}, {5, 2, 0, 50}, {7, 2, 0, 100}, {0}};
static const fsi_t fs2[] = {{1, 2, 0, 100}, {3, 1, 0, 50}, {8, 3, 0, 100}, {19, 3, 0, 200}, {9, 3, 0, 200}, {5, 2, 0, 50}, {7, 2, 0, 100}, {0}};
static const fsi_t fs3[] = {{2, 2, 0, 100}, {8, 2, 0, 100}, {9, 2, 0, 200}, {11, 3, 0, 200}, {12, 3, 0, 200}, {19, 3, 0, 200},
	{13, 3, 0, 200}, {6, 4, 0, 200}, {14, 2, 2, 300}, {5, 2, 0, 50}, {7, 2, 0, 100}, {0}};
static const fsi_t fs4[] = {{2, 2, 0, 100}, {8, 2, 0, 100}, {9, 2, 0, 200}, {11, 2, 0, 200}, {12, 2, 0, 200}, {19, 3, 0, 200},
	{13, 3, 0, 200}, {14, 2, 2, 300}, {15, 3, 0, 200}, {16, 3, 0, 200}, {6, 4, 0, 200}, {17, 3, 0, 300}, {5, 2, 0, 50}, {7, 2, 0, 100}, {0}};
static const fsi_t fs5[] = {{2, 2, 0, 100}, {8, 2, 0, 100}, {9, 2, 0, 200}, {11, 2, 0, 200}, {12, 2, 0, 200}, {19, 3, 0, 200},
	{13, 3, 0, 200}, {14, 2, 2, 300}, {15, 3, 0, 200}, {16, 3, 0, 200}, {6, 4, 0, 200}, {17, 3, 0, 300}, {5, 2, 0, 50}, {7, 2, 0, 100}, {0}};
static const fsi_t *const fsk[5] = {fs1, fs2, fs3, fs4, fs5};
/* FamSkillCombos: a, b (0,0 = random pair), scaling, ChangeCost */
typedef struct { uint8_t a, b, scaling; int16_t cost; } fsc_t;
static const fsc_t fc2[] = {{8, 9, 0, 210}, {1, 19, 0, 210}, {8, 7, 0, 210}, {8, 1, 0, 140}, {3, 19, 0, 175}, {0, 0, 0, 0}, {255, 0, 0, 0}};
static const fsc_t fc3[] = {{2, 12, 0, 210}, {19, 11, 0, 280}, {14, 19, 2, 350}, {14, 12, 2, 350}, {14, 9, 2, 350}, {13, 11, 0, 280},
	{13, 6, 0, 280}, {13, 2, 0, 210}, {0, 0, 0, 0}, {255, 0, 0, 0}};
static const fsc_t fc4[] = {{17, 11, 0, 350}, {17, 6, 0, 350}, {17, 2, 0, 280}, {15, 19, 0, 280}, {15, 9, 0, 280}, {15, 2, 0, 210},
	{2, 12, 0, 210}, {19, 11, 0, 280}, {14, 19, 2, 350}, {14, 12, 2, 350}, {14, 9, 2, 350}, {13, 11, 0, 280}, {13, 6, 0, 280},
	{13, 2, 0, 210}, {0, 0, 0, 0}, {255, 0, 0, 0}};
static const fsc_t *const fcomb[5] = {0, fc2, fc3, fc4, 0};
static const int8_t combo_pct[5] = {0, 40, 70, 100, 0};

/* ------------------------------------------------------------------ coins */
void add_coins(int n)
{
	G.coins += n;
	if(G.coins < 0) G.coins = 0;
	if(G.coins > 999) G.coins = 999;
}
int gained(int n) { return n > 0 ? n * G.cg_mult * G.round_cg : n; }   /* ApplyCoinGainedMultiplier */
int spent(int n) { return n * G.cu_mult; }                /* ApplyCost (CoinUsedMultiplier) */

/* ------------------------------------------------------------------ XP */
int apply_xp(void)
{
	G.xp += G.run_xp; G.run_xp = 0;
	const int16_t *t = G.difficulty ? lv_xp_hard : lv_xp;
	int cum = 0, lv = MAX_PLEVEL;
	for(int L = 1; L <= MAX_PLEVEL; L++) { cum += t[L]; if(G.xp < cum) { lv = L - 1 < 1 ? 1 : L - 1; break; } }
	int old = G.p_level;
	if(lv > G.p_level) {
		G.lives += lv_lp[lv] - lv_lp[G.p_level];
		if(G.lives > lv_lp[lv]) G.lives = lv_lp[lv];
		G.p_level = lv;
	}
	G.hand_limit = hand_limit_calc();
	return G.p_level - old;
}
int xp_to_next(void)
{
	if(G.p_level >= MAX_PLEVEL) return 0;
	const int16_t *t = G.difficulty ? lv_xp_hard : lv_xp;
	int cum = 0; for(int L = 1; L <= G.p_level + 1; L++) cum += t[L];
	return cum - G.xp;
}
/* XP between the current level and the next (0 at the cap) */
int xp_span(void)
{
	if(G.p_level >= MAX_PLEVEL) return 0;
	return (G.difficulty ? lv_xp_hard : lv_xp)[G.p_level + 1];
}

/* ------------------------------------------------------------------ cards */
/* GetAdditionalSkillRandom over Check 70 / Double-Fist 20 / Cool Off 10 (decay 1.0 / 0.7 / 0.7) */
int pick_basic_card(void)
{
	float w[3] = {70, 20, 10};
	for(int i = 0; i < G.hand_n; i++) if(G.hand[i].type == C_TWOHAND) w[1] *= 0.7f; else if(G.hand[i].type == C_COOLOFF) w[2] *= 0.7f;
	float r = (rng() & 0x7fff) / 32768.0f * (w[0] + w[1] + w[2]);
	return r < w[0] ? C_CHECK : r < w[0] + w[1] ? C_TWOHAND : C_COOLOFF;
}

void add_card(int type, int rank, int turns)
{
	if(G.hand_n >= HAND_MAX) return;
	G.hand[G.hand_n++] = hcard_t{(int8_t)type, (int8_t)rank, (int8_t)turns, 0};
}

void remove_card(int i)
{
	for(int j = i; j < G.hand_n - 1; j++) G.hand[j] = G.hand[j + 1];
	G.hand_n--;
}

bool mod_free = false;
static int threshold(int type, int r)
{
	if(mod_free) return 0;
	int prev = 0, v = 0;
	for(int i = 0; i <= r; i++) {
		v = cards[type].req[i];
		if(cards[type].relative) v = G.p_max > 0 ? (v + G.p_max < 0 ? 0 : v + G.p_max) : 0;
		if(v < 0) v = 0;
		if(v < prev) v = prev;
		prev = v;
	}
	v += G.req_add + G.round_req;
	return v < 0 ? 0 : v;
}

int card_need(int type, int r) { return threshold(type, r); }
int card_rank(int i)
{
	int t = G.hand[i].type;
	if(cards[t].passive) return G.hand[i].rank;
	int owned = G.rank[t] > 3 ? 3 : G.rank[t];
	for(int d = owned; d >= 1; d--) if(G.p_alc >= threshold(t, d)) return d;
	return 0;
}
int card_required(int i) { return threshold(G.hand[i].type, 0); }

bool card_usable(int i, const char **why)
{
	hcard_t *c = &G.hand[i];
	*why = 0;
	if(cards[c->type].passive) { *why = "This card works on its own."; return false; }
	if(c->sealed) { *why = "Sealed by Prohibition this turn."; return false; }
	if(c->type == C_CHECK) {
		bool any = false; for(int g = 0; g < 3; g++) any |= !G.glass[g].known && !G.glass[g].removed;
		if(!any) { *why = "No unopened glass left."; return false; }
	}
	if(G.p_alc < card_required(i)) { *why = "Not drunk enough yet."; return false; }
	if(G.limit_type >= 0 && c->type != G.limit_type) { *why = "Limit: only one card type this turn."; return false; }
	if(G.tax && G.coins < spent(G.tax)) { *why = "Not enough coins for the Trick Tax."; return false; }
	return true;
}

/* DrawCard state: one card per glass drunk (plus a special drink's own card), queued Checks,
   Pukey Kiss replacing the hand; passive cards tick down. */
int draw_after_cheers(int n)
{
	/* Doping: one Demon's Liver of the card's rank per drink of this cheers */
	const int liver = G.doping_rank; G.doping_rank = -1;
	if(G.pukey_rank >= 0) {
		G.hand_n = 0;
		for(int i = 0; i < G.pukey_rank; i++) add_card(C_CHECK, 0, 0);
		G.pukey_rank = -1; G.extra_checks = 0;
		if(liver >= 0) for(int k = 0; k < n; k++) add_card(C_LIVER, liver, 2);
		return 0;
	}
	for(int k = 0; k < n; k++) add_card(pick_basic_card(), 0, 0);
	for(int g = 0; g < 3; g++) {
		glass_t *gl = &G.glass[g];
		if((gl->taken == WHO_PLAYER || gl->taken2 == WHO_PLAYER) && drinks[gl->drink].card >= 0) add_card(drinks[gl->drink].card, 0, 0);
	}
	for(; G.extra_checks > 0; G.extra_checks--) add_card(C_CHECK, 0, 0);
	if(liver >= 0) for(int k = 0; k < n; k++) add_card(C_LIVER, liver, 2);
	/* Hand Size Limit Exceeded: this many must go; the player picks them */
	return G.hand_n > G.hand_limit ? G.hand_n - G.hand_limit : 0;
}
int discard_card(int i) { remove_card(i); const int c = gained(20); add_coins(c); return c; }   /* HandDiscardCoinPerCard 20 */

void end_turn(void)
{
	/* Femme's rules last one turn (the owner's choice, as the guides and the rule texts say: "this turn"), not until her next
	   rule as the original's abilities do: the rule taken at the end of a turn ends with the following one */
	if(G.rule[0] || G.rule[1]) rules_clear();
	for(int i = 0; i < G.hand_n; i++) if(cards[G.hand[i].type].passive && --G.hand[i].turns <= 0) { remove_card(i); i--; }
	G.pukey_now = false;
}

/* ------------------------------------------------------------------ setup */
void game_new(int difficulty)
{
	G = (game_t){0};
	G.difficulty = difficulty;
	G.level = 1; G.round = 1; G.coins = 100; G.p_level = 1;
	G.lives = lv_lp[1]; G.hand_limit = lv_hand[1];
	G.unlocked = (1 << D_HELLMOUTH) | (1 << D_HELLQUILA);
	G.pukey_rank = -1;
	G.round_cg = 1;
	for(int i = 0; i < SPOT_COUNT; i++) G.spot_soul[i] = -1;
	for(int i = 0; i < RABBIT_SPOTS; i++) G.rabbit[i] = -2;
}

/* ChallengeInitialCoins 300; the final level always uses the hard modifiers */
void game_new_challenge(void)
{
	game_new(1);
	G.challenge = true; G.level = 5; G.coins = 300; G.ch_max_il = 1;
	G.level_advanced = true;   /* CS_Battle_Start plays CS_EVENT_CHALLENGE_000_00 before the first match */
}

void rules_clear(void)
{
	G.rule[0] = G.rule[1] = 0;
	G.mult = G.cu_mult = G.cg_mult = G.gauge_mult = 1;
	G.req_add = 0; G.tax = 0; G.limit_type = -1;
	for(int i = 0; i < G.hand_n; i++) G.hand[i].sealed = 0;
	G.blind = G.decree = G.lastcall = G.blessing = G.chaser = G.hellsp = G.armageddon = G.inferno = G.sudden = G.astaquila = false;
}

/* CachedPassiveTotals: every acquired soul's PassiveEffect; the Ice souls supersede each other */
static void passive_totals(int *mx, int *fr, int *hd)
{
	*mx = *fr = *hd = 0; int ice = 0, ice_free = 0;
	for(int s = 0; s < SOUL_COUNT; s++) {
		if(!G.soul_n[s]) continue;
		if(souls[s].ice) { if(souls[s].p_max > ice) ice = souls[s].p_max; ice_free = souls[s].p_free; continue; }
		*mx += souls[s].p_max; *fr += souls[s].p_free; *hd += souls[s].p_hand;
	}
	*mx += ice; *fr += ice_free;
}
void soul_bonus(int *mx, int *fr, int *hd) { passive_totals(mx, fr, hd); }
int level_max_alc(void) { return lv_alc[G.p_level] + G.persist_max; }
int level_stat(int lv, int k) { if(lv < 1) lv = 1; if(lv > MAX_PLEVEL) lv = MAX_PLEVEL; return k == 0 ? lv_alc[lv] : k == 1 ? lv_trick[lv] : k == 2 ? lv_hand[lv] : lv_lp[lv]; }
int level_lives(void) { return lv_lp[G.p_level]; }
int start_hand(void) { return lv_trick[G.p_level]; }
int hand_limit_calc(void) { int m, f, h; passive_totals(&m, &f, &h); return lv_hand[G.p_level] + h; }

void round_start(void)
{
	int pm, pf, ph; passive_totals(&pm, &pf, &ph);
	G.hand_limit = lv_hand[G.p_level] + ph;
	/* next-round souls become this round's totals (ActiveRoundTotals) */
	G.round_cg = G.nr_cg ? G.nr_cg : 1; G.round_req = G.nr_req; G.round_boost = G.nr_boost;
	G.free_changes = pf + G.nr_free;
	G.round_max = G.nr_max;
	G.p_max = lv_alc[G.p_level] + G.persist_max + pm + G.nr_max;
	if(G.p_max < 1) G.p_max = 1;
	if(G.challenge && G.ch_round != G.round) {
		/* the first time a new group of rounds is reached, Femme fights as on LEVEL 4 for that round */
		int il = G.round / 9 + 1;
		G.ch_l4 = il >= 2 && il > G.ch_max_il;
		if(il > G.ch_max_il) G.ch_max_il = il;
		G.ch_round = G.round;
	}
	int fm = fam_max_base();
	if(G.difficulty) fm = fm * 3 / 2;          /* HardModifiers.FamAlcoholMaxMultiplier 1.5 (floor) */
	G.f_max = fm < 1 ? 1 : fm;
	G.gauge = 0; G.turn = 0; G.glasses_drunk = 0; G.rule_changes = 0;
	G.pukey_rank = -1; G.extra_checks = 0; G.pukey_now = false; G.fragment = false; G.doping_rank = -1;
	rules_clear();
	G.p_alc = 0; G.f_alc = 0; G.cooloff_uses = 0;
	/* ApplyBattleStartBonus: the drink with Femme at the bar (+1 each, suggestion gauge +1) */
	if(G.bar_drink_pending) { G.p_alc = 1; G.f_alc = 1; G.gauge = 1; G.run_xp += 1; G.bar_drink_pending = false; }
	/* ResetCurrentSkillItemsToInitial (+ Blessed Soul's DrawSkillItemCount) */
	G.hand_n = 0;
	for(int i = 0; i < lv_trick[G.p_level]; i++) add_card(pick_basic_card(), 0, 0);
	for(int i = 0; i < G.nr_draw; i++) {
		int c[16], n = 0;
		for(int k = 0; k < C_COUNT; k++) if(G.nr_draw_mask >> k & 1) c[n++] = k;
		if(n) add_card(c[rnd(n)], 0, 0);
	}
	G.nr_cg = G.nr_free = G.nr_max = G.nr_req = G.nr_draw = 0; G.nr_draw_mask = G.nr_boost = 0;
	G.turn = 0;
}

/* ------------------------------------------------------------------ bottles */
static bool drawable(int d)
{
	if(G.unlocked & (1 << d)) return !drinks[d].transform_only;
	/* temporarily drawable through Femme's rules */
	if(d == D_WATER && G.chaser) return true;
	if(d == D_HELLSPIRYTUS && G.sudden) return true;   /* SuddenDeath: TemporarilyDrawableDrinks [Hellspirytus] */
	return false;
}
static int abv_of(int d) { return d == D_ASTAQUILA ? G.f_alc : drinks[d].abv; }
static bool allowed(int d) { int a = abv_of(d); return !G.sudden || a == 5 || a == 9; }

/* first matching transform rule (Femme's modifiers first, then DA_MainGameRule.DrinkTransformRules) */
static int transform(int d, bool strong)
{
	/* the GA_FamSkillEffect_* blueprints' DrinkDrawModifier.AdditionalTransformRules, in their order */
	struct { int src; int8_t type; int dst, rate; bool need_unlock; } r[10]; int n = 0;
	if(G.chaser) r[n++] = (__typeof__(r[0])){-1, 2, D_WATER, 30, false};
	if(G.hellsp) { r[n++] = (__typeof__(r[0])){1, 1, D_HELLSPIRYTUS, 20, false}; r[n++] = (__typeof__(r[0])){D_HELLMOUTH, 0, D_HELLSPIRYTUS, 100, false}; }
	if(G.astaquila) r[n++] = (__typeof__(r[0])){D_HELLQUILA, 0, D_ASTAQUILA, 100, false};
	if(G.armageddon) { r[n++] = (__typeof__(r[0])){1, 1, D_HELLSPIRYTUS, 100, false}; r[n++] = (__typeof__(r[0])){0, 1, D_WATER, 100, false}; }
	r[n++] = (__typeof__(r[0])){D_HELLMOUTH, 0, D_WATER, 30, true};
	r[n++] = (__typeof__(r[0])){D_HELLMOUTH, 0, D_HELLSPIRYTUS, 100, true};
	for(int i = 0; i < n; i++) {
		if(r[i].dst == d) continue;
		if(G.sudden && !allowed(r[i].dst)) continue;
		bool match = r[i].type == 0 ? r[i].src == d : r[i].type == 1 ? (r[i].src == 1) == strong : true;
		if(!match) continue;
		if(r[i].need_unlock && !(G.unlocked & (1 << r[i].dst))) continue;
		if(r[i].rate > 0 && (int)(frand() * 100) < r[i].rate) return r[i].dst;
		return d;   /* first matching rule decides */
	}
	return d;
}

/* DrawDrink(bStrong) */
static int draw_drink(bool strong)
{
	int base[D_COUNT], nb = 0, spec[D_COUNT], ns = 0;
	for(int d = 0; d < D_COUNT; d++) {
		if(!drawable(d)) continue;
		if(G.sudden) { if(!allowed(d)) continue; }
		else if((abv_of(d) >= 4) != strong) continue;
		if(drinks[d].special || d == D_ASTAQUILA) spec[ns++] = d; else base[nb++] = d;
	}
	int nkinds = 0;
	for(int d = 0; d < D_COUNT; d++) if(drinks[d].special && (G.unlocked & (1 << d))) nkinds++;
	int base_rate = 100 - 10 * nkinds;
	int lo = G.inferno ? 0 : 60;
	if(base_rate < lo) base_rate = lo; if(base_rate > 100) base_rate = 100;
	if(!nb) base_rate = 0;
	float w = 50.0f * (G.inferno ? 2 : 1), sw = w * ns;
	int d;
	/* SpecialDrinkRateBoosts multiply one special drink's weight */
	float wt[D_COUNT]; sw = 0;
	for(int i = 0; i < ns; i++) { wt[i] = w * ((G.round_boost >> spec[i] & 1) ? 2 : 1); sw += wt[i]; }
	float base_pct = (base_rate + sw) > 0 ? base_rate * 100.0f / (base_rate + sw) : 100;
	if(ns && (!nb || frand() * 100 >= base_pct)) {
		float r = frand() * sw; d = spec[ns - 1];
		for(int i = 0; i < ns; i++) { if(r < wt[i]) { d = spec[i]; break; } r -= wt[i]; }
	}
	else if(nb) d = base[rnd(nb)];
	else return strong ? D_HELLQUILA : D_HELLMOUTH;
	return transform(d, strong);
}

static void setup_deck(void)
{
	/* DrinkDeckPatterns: 1S2W 45, 2S1W 45, 0S3W 5, 3S0W 5 */
	int r = 1 + rnd(100), strong = r <= 45 ? 1 : r <= 90 ? 2 : r <= 95 ? 0 : 3;
	for(int i = 0; i < 3; i++) G.bottles[i] = draw_drink(i < strong);
	for(int i = 0; i < 3; i++) for(int j = i + 1; j < 3; j++) {
		int ai = abv_of(G.bottles[i]), aj = abv_of(G.bottles[j]);
		if(aj < ai || (aj == ai && G.bottles[j] < G.bottles[i])) { int t = G.bottles[i]; G.bottles[i] = G.bottles[j]; G.bottles[j] = t; }
	}
}

void deal_bottles(void) { G.turn++; G.rerolls = 0; setup_deck(); }

int reroll_cost(void)
{
	int k = G.rerolls - G.free_changes; if(k < 0) k = 0;
	return spent(k * (G.challenge && G.round > 10 ? 60 : reroll_base[G.level - 1]));
}

bool reroll(void)
{
	int c = reroll_cost();
	if(c > G.coins) return false;
	add_coins(-c);
	setup_deck();
	G.rerolls++;
	return true;
}

/* CalcDrinkDeckBonus; the panel shows it while you still choose (last_bonus, last_coin) */
void bonus_parts(int *pb, int *ps, int *pm)
{
	int base = 0, special = 0, maxsame = 1;
	for(int i = 0; i < 3; i++) {
		base += abv_of(G.bottles[i]);
		special += drinks[G.bottles[i]].special || G.bottles[i] == D_ASTAQUILA;
		int same = 0;
		for(int j = 0; j < 3; j++) same += abv_of(G.bottles[j]) == abv_of(G.bottles[i]);
		if(same > maxsame) maxsame = same;
	}
	*pb = base; *ps = special; *pm = maxsame;
}
void bonus_preview(void)
{
	int base, special, maxsame; bonus_parts(&base, &special, &maxsame);
	int total = base + 5 * special;
	if(maxsame == 2) total = total * 3 / 2;
	else if(maxsame == 3) total *= 2;
	if(total < 0) total = 0;
	total = gained(total);
	G.last_bonus[0] = base; G.last_bonus[1] = maxsame == 3 ? 20 : maxsame == 2 ? 15 : 10; G.last_bonus[2] = 5 * special;
	G.last_coin = total;
}

int lock_in(void)
{
	bonus_preview();
	add_coins(G.last_coin);
	return G.last_coin;
}

void shuffle_glasses(void)
{
	for(int i = 0; i < 3; i++) {
		int a = abv_of(G.bottles[i]) * G.mult;
		if(a > 99) a = 99; if(a < -99) a = -99;
		G.glass[i] = glass_t{G.bottles[i], (int16_t)a, false, false, WHO_NONE, WHO_NONE};
	}
	for(int i = 2; i > 0; i--) { int j = rnd(i + 1); glass_t t = G.glass[i]; G.glass[i] = G.glass[j]; G.glass[j] = t; }
}

/* ------------------------------------------------------------------ Femme's glass */
int fam_pick(int ex1, int ex2)
{
	int c[3], n = 0;
	for(int i = 0; i < 3; i++) if(i != ex1 && i != ex2 && !G.glass[i].removed && G.glass[i].taken == WHO_NONE) c[n++] = i;
	if(!n) return -1;
	for(int k = 0; k < n; k++) if(G.glass[c[k]].drink == D_ASMORETTO) return c[k];   /* AmarettoPickChance 1.0 */
	bool opened = false;
	for(int i = 0; i < 3; i++) opened |= G.glass[i].known;
	if(!opened) return c[rnd(n)];
	bool center_ok = false;
	for(int k = 0; k < n; k++) center_ok |= c[k] == 1;
	int ca = G.glass[1].abv, fa = G.f_alc, fm = G.f_max;
	if(ca <= 1 && center_ok) {
		if(frand() < 0.5f) return 1;
		if(G.p_alc <= 3) return 1;
		if(fm - fa < 5 || (fm > 0 && fa * 10 > fm * 8)) return 1;
	}
	if(fa + ca <= fm) return c[rnd(n)];
	int s[2], m = 0;
	for(int k = 0; k < n; k++) if(c[k] != 1) s[m++] = c[k];
	return m ? s[rnd(m)] : c[rnd(n)];
}

/* ------------------------------------------------------------------ drinking */
/* per-glass result for the player: Demon's Liver / Bad Buzz offsets (Water keeps only increases) */
int glass_gain(int who, int g)
{
	int v = G.glass[g].abv;
	if(who != WHO_PLAYER) return v;
	int base = v;
	for(int i = 0; i < G.hand_n; i++) {
		int t = G.hand[i].type, lv = G.hand[i].rank + 1;
		int nv = t == C_LIVER ? v - lv : t == C_BADBUZZ ? v + lv : v;
		if(G.glass[g].drink == D_WATER && nv < v) continue;
		v = nv;
	}
	if(G.glass[g].drink != D_WATER && base >= 0 && v < 0) v = 0;
	return v;
}

void drink_glass(int who, int g, bool halve)
{
	int a = glass_gain(who, g);
	if(halve) a /= 2;
	if(G.glass[g].taken == WHO_NONE) G.glass[g].taken = who; else G.glass[g].taken2 = who;
	if(who == WHO_PLAYER) {
		G.glasses_drunk++;
		if(G.pukey_now) { G.f_alc += a; if(G.f_alc < 0) G.f_alc = 0; return; }   /* Pukey Kiss */
		G.p_alc += a; if(G.p_alc < 0) G.p_alc = 0;
		if(a > 0) G.run_xp += a;
	} else {
		if(G.decree) a = -a;   /* Demon's Decree: her intoxication drops by the ABV */
		G.f_alc += a; if(G.f_alc < 0) G.f_alc = 0;
		G.gauge += G.gauge_mult;
	}
}

int result(void)
{
	if(G.lastcall && G.f_alc >= G.f_max && G.f_alc - G.f_max < 10) G.f_alc = G.f_max - 6 < 0 ? 0 : G.f_max - 6;
	bool f = G.f_alc >= G.f_max, p = G.p_alc >= G.p_max;
	return f && p ? 3 : f ? 1 : p ? 2 : 0;
}

int victory_coins(bool *overkill)
{
	int raw = (G.p_alc + G.f_alc) * 2;
	int over = G.f_alc - G.f_max;
	*overkill = over >= 10 && G.p_alc < G.p_max;
	if(*overkill) raw += over * 5;
	return gained(raw);
}

/* ------------------------------------------------------------------ Femme's Deception */
bool rule_due(void) { return G.gauge >= 3; }

static bool rule_ok(int r)
{
	switch(r) {
	case R_INFERNO: case R_10: case R_BLIND: return false;   /* switched off in the original's data */
	case R_CHAOS: return special_drinks_unlocked() >= 2;
	case R_ASTAQUILA: return (G.unlocked >> D_ASTAQUILA & 1) && 2 * G.f_alc >= G.f_max;
	default: return true;
	}
}

static int rule_weight2(const fsi_t *f)
{
	if(!rule_ok(f->r)) return 0;
	int w = f->w2;
	if(f->scaling == 2 && 2 * G.f_alc >= G.f_max) w *= 2;   /* HalfDouble */
	return w;
}

static int single_cost(int r)
{
	for(const fsi_t *f = fsk[fam_table_level() - 1]; f->r; f++) if(f->r == r) return f->cost;
	return 0;
}

void rule_suggest(bool first)
{
	(void)first;
	const int tl = fam_table_level();
	const fsi_t *list = fsk[tl - 1];
	const fsc_t *cl = fcomb[tl - 1];
	G.sugg[0] = G.sugg[1] = 0;
	float ratio = G.f_max ? (float)G.f_alc / G.f_max : 0; if(ratio > 1) ratio = 1; if(ratio < 0) ratio = 0;
	if(cl && frand() < combo_pct[tl - 1] / 100.0f * ratio) {
		int tot = 0, n = 0;
		auto cw = [](const fsc_t *c) { return c->a && (!rule_ok(c->a) || !rule_ok(c->b)) ? 0 : (c->scaling == 2 && 2 * G.f_alc >= G.f_max) ? 2 : 1; };
		for(const fsc_t *c = cl; c->a != 255; c++, n++) tot += cw(c);
		int r = rnd(tot);
		for(const fsc_t *c = cl; c->a != 255; c++) {
			r -= cw(c);
			if(r >= 0 || !cw(c)) continue;
			if(c->a) { G.sugg[0] = c->a; G.sugg[1] = c->b; G.sugg_cost = c->cost; }
			else {
				int ok[24], cnt = 0; for(const fsi_t *f = list; f->r; f++) if(rule_ok(f->r)) ok[cnt++] = f->r;
				int a = rnd(cnt), b = rnd(cnt - 1); if(b >= a) b++;
				G.sugg[0] = ok[a]; G.sugg[1] = ok[b];
				G.sugg_cost = (single_cost(G.sugg[0]) + single_cost(G.sugg[1])) * 70 / 100;
			}
			return;
		}
	}
	int tot = 0;
	for(const fsi_t *f = list; f->r; f++) if(f->r != G.rule[0] || !first) tot += rule_weight2(f);
	int r = rnd(tot);
	for(const fsi_t *f = list; f->r; f++) {
		if(f->r == G.rule[0] && first) continue;
		if(!rule_weight2(f)) continue;
		r -= rule_weight2(f);
		if(r < 0) { G.sugg[0] = f->r; G.sugg_cost = f->cost; return; }
	}
}

int rule_change_cost(void) { return spent(G.sugg_cost); }

bool rule_change(void)
{
	int c = rule_change_cost();
	add_coins(-c);   /* PayFamRuleChangeCost does not check the balance */
	G.rule_changes++;
	int old0 = G.sugg[0], old1 = G.sugg[1];
	for(int tries = 0; tries < 8; tries++) {
		rule_suggest(false);
		if(G.sugg[0] != old0 || G.sugg[1] != old1) break;
	}
	return true;
}

static void apply_rule(int r)
{
	switch(r) {
	/* each MultiplyGlassAlcohol multiplies the glass again, so Double and Triple together make x6 (rules_clear puts them back to 1) */
	case R_DOUBLE: G.mult *= 2; if(G.cu_mult < 2) G.cu_mult = G.cg_mult = G.gauge_mult = 2; break;
	case R_TRIPLE: G.mult *= 3; G.cu_mult = G.cg_mult = G.gauge_mult = 3; break;   /* MultiplyGlassAlcohol only sets the gauge multiplier (round(3) = 3): one drink of hers fills it */
	case R_CHASER: G.chaser = true; break;
	case R_HELLSPIRYTUS: G.hellsp = true; break;
	case R_INFERNO: G.inferno = true; break;
	case R_ASTAQUILA: G.f_alc /= 2; G.astaquila = true; break;
	case R_CHAOS: {
		/* every usable card becomes a random one from the pool (passives excluded) */
		int pool[C_COUNT], n = 0;
		for(int c = 0; c < 3; c++) pool[n++] = c;
		for(int d = 0; d < D_COUNT; d++) if(drinks[d].card >= 0 && (G.unlocked & (1 << d))) pool[n++] = drinks[d].card;
		/* ChangeAllCurrentSkillItemsByRandom: each one a new card (MakeSkillItemInstance), so no longer sealed */
		for(int i = 0; i < G.hand_n; i++) if(!cards[G.hand[i].type].passive) { G.hand[i].type = pool[rnd(n)]; G.hand[i].sealed = 0; }
		break; }
	case R_SUDDEN: G.sudden = true; break;
	case R_BRAINFOG: G.req_add = 20; break;
	case R_ARMAGEDDON: G.armageddon = true; break;
	case R_LIMIT: {
		/* LockRandomTrickType (0x144dd31e0): one of the usable card types in hand, each type once; a Check is drawn again
		   with CheckRerollChance 1/3 (constructor 0x144dd2d76). The lock lasts until the rule ends (OnSkillAbilityEnded). */
		int n = 0, types[HAND_MAX];
		for(int i = 0; i < G.hand_n; i++) if(!cards[G.hand[i].type].passive) {
			bool seen = false; for(int k = 0; k < n; k++) seen |= types[k] == G.hand[i].type;
			if(!seen) types[n++] = G.hand[i].type;
		}
		int k = n ? rnd(n) : -1;
		if(k >= 0 && types[k] == C_CHECK && frand() < 1.0f / 3) k = rnd(n);
		G.limit_type = k >= 0 ? types[k] : -1;
		break; }
	case R_DECREE: G.decree = true; break;
	case R_LASTCALL: G.lastcall = true; break;
	case R_HANGOVER: {
		int n = 0, idx[HAND_MAX];
		/* ReplaceRandomTrick: any card in hand except a Bad Buzz (bExcludeReplacementFromTargets, constructor 0x144dd5ba5), Demon's Liver too */
		for(int i = 0; i < G.hand_n; i++) if(G.hand[i].type != C_BADBUZZ) idx[n++] = i;
		if(n) G.hand[idx[rnd(n)]] = (hcard_t){C_BADBUZZ, 0, 2, 0};   /* DA_SkillItemV2_0201: Lv. 1, AutoRemoveRemainTurn 2 */
		break; }
	case R_BLIND: {
		G.blind = true;
		for(int i = G.hand_n - 1; i > 0; i--) { int j = rnd(i + 1); hcard_t t = G.hand[i]; G.hand[i] = G.hand[j]; G.hand[j] = t; }
		break; }
	case R_BLESSING: G.blessing = true; break;
	case R_PROHIBITION:
		for(int i = 0; i < G.hand_n; i++) if(frand() < (G.hand[i].type == C_CHECK ? 0.25f : 1.0f / 3)) G.hand[i].sealed = 1;
		break;
	case R_TAX: G.tax = 100; break;
	}
}

void rule_accept(void)
{
	rules_clear();
	/* the gauge restarts, keeping any overflow */
	G.gauge = G.gauge > 3 ? (G.gauge - 3 > 3 ? 3 : G.gauge - 3) : 0;
	G.rule[0] = G.sugg[0]; G.rule[1] = G.sugg[1];
	apply_rule(G.rule[0]);
	if(G.rule[1]) apply_rule(G.rule[1]);
}

/* ------------------------------------------------------------------ search mode and souls */
const uint8_t spot_ue_id[SPOT_COUNT] = {3, 4, 6, 7, 8, 9, 10, 11, 12};
const char *const spot_name[SPOT_COUNT] = {"Gramophone", "Record box", "Wall mirror", "Painting (R)",
	"Painting (L)", "Suit of armor", "Counter shelf", "Femme's wallet", "WC mirror"};
const char *const rabbit_spot_name[RABBIT_SPOTS] = {"bar table", "box", "back room", "under a table", "chest",
	"restroom", "armor's stool", "chair"};

/* DA_MainGameRule.RabbitRules: where a bunny may hide, the notes it may bring, how likely it is (percent) */
static const struct { uint8_t spots; uint16_t notes; uint8_t pct; bool lose; uint8_t min_level; bool needs_first; } rabbit_rules[] = {
	{1 << RB_ARMOR, 1 << 0, 100, false, 0, false},                                          /* Someone's Notes */
	{1 << RB_TABLE | 1 << RB_BOX | 1 << RB_BACKROOM | 1 << RB_UNDER | 1 << RB_CHEST,
		0x3fe | 1 << 11, 50, false, 0, true},                                               /* in the bar */
	{1 << RB_TOILET, 1 << 10, 100, true, 0, true},                                          /* restroom, after a loss */
	{1 << RB_BOX, 1 << 12, 100, false, 3, false},                                           /* LEVEL 3, box under the counter */
	{1 << RB_CHAIR, 1 << 14, 100, false, 0, false},                                         /* chair in Femme's room */
};
#define RABBIT_NOTES 0x5fff   /* every note a bunny can bring */

static int rnd_bit(unsigned m)
{
	int n = 0; for(unsigned k = m; k; k &= k - 1) n++;
	if(!n) return -1;
	int r = rnd(n);
	for(int i = 0; i < 16; i++) if(m >> i & 1 && r-- == 0) return i;
	return -1;
}

static void hide_rabbits(void)
{
	for(int i = 0; i < RABBIT_SPOTS; i++) G.rabbit[i] = -2;
	if(G.challenge) {
		/* no notes in the 99 rounds: one bunny with coins, RabbitAppearChance 0.3 */
		if(rnd(100) < 30) G.rabbit[G.search_win ? rnd_bit(1 << RB_TABLE | 1 << RB_BOX | 1 << RB_UNDER) : RB_TOILET] = -1;
		return;
	}
	const int n = sizeof rabbit_rules / sizeof *rabbit_rules;
	unsigned todo[sizeof rabbit_rules / sizeof *rabbit_rules], reserved = 0, used = 0;
	for(int k = 0; k < n; k++) {
		bool ok = rabbit_rules[k].lose != G.search_win && G.level >= rabbit_rules[k].min_level
			&& (!rabbit_rules[k].needs_first || (G.memos & 1));
		todo[k] = ok ? rabbit_rules[k].notes & ~G.memos : 0;
		/* a rule with a single spot keeps it free of the others' bunnies */
		if(todo[k] && !(rabbit_rules[k].spots & (rabbit_rules[k].spots - 1))) reserved |= rabbit_rules[k].spots;
	}
	for(int k = 0; k < n; k++) {
		if(!todo[k] || rnd(100) >= rabbit_rules[k].pct) continue;
		unsigned s = rabbit_rules[k].spots;
		if(s & (s - 1)) s &= ~reserved;
		int sp = rnd_bit(s & ~used);
		if(sp < 0) continue;
		G.rabbit[sp] = rnd_bit(todo[k]); used |= 1u << sp;
	}
	/* CoinRabbitChance 0.5: with every note found, a bunny still brings coins after a win */
	if(G.search_win && (G.memos & RABBIT_NOTES) == RABBIT_NOTES && rnd(100) < 50) {
		int sp = rnd_bit(rabbit_rules[1].spots & ~used);
		if(sp >= 0) G.rabbit[sp] = -1;
	}
}

/* UnlockedSkillItems: the three basic cards and those of the unlocked drinks */
int card_known(int c)
{
	bool k = c < 3; for(int d = 0; d < D_COUNT; d++) if(drinks[d].card == c && (G.unlocked >> d & 1)) k = true;
	return !k ? -1 : G.rank[c] > 3 ? 3 : G.rank[c];
}
int special_drinks_unlocked(void)
{
	int n = 0; for(int d = 0; d < D_COUNT; d++) if(drinks[d].special && (G.unlocked >> d & 1)) n++;
	return n;
}

static bool soul_offered(int s)
{
	for(int i = 0; i < SPOT_COUNT; i++) if(G.spot_soul[i] == s) return true;
	return false;
}

/* AppearCondition, AppearOn and "already owned" */
bool soul_available(int s)
{
	const soul_t *o = &souls[s];
	if(o->cat != SOUL_COMMON && G.soul_n[s]) return false;
	if(G.search_win ? o->on == APPEAR_LOSE : o->on == APPEAR_WIN) return false;
	/* the challenge has no key souls and asks only for the souls that come before */
	if(G.challenge) return !o->key && (o->req < 0 || G.soul_n[o->req]);
	if(o->min_level && G.level < o->min_level) return false;
	if(o->only_level && G.level != o->only_level) return false;
	if(G.level_wins < o->wins) return false;
	if(special_drinks_unlocked() < o->specials) return false;
	if(o->tip && !G.tip_lust) return false;
	if(o->req >= 0 && !G.soul_n[o->req]) return false;
	if(o->key && (G.keys & o->key)) return false;
	return true;
}
int soul_cost(int s) { return souls[s].cost; }
bool souls_is_key(int s) { return souls[s].key != 0; }

static int free_spot(void)
{
	int f[SPOT_COUNT], n = 0;
	for(int i = 0; i < SPOT_COUNT; i++) if(G.spot_soul[i] < 0 && (i == SP_PAINT_L || i == SP_PAINT_R || i == SP_GRAMOPHONE || i == SP_ARMOR)) f[n++] = i; /* SoulSpotCandidates */
	return n ? f[rnd(n)] : -1;
}

/* draw over one category (0x144e2f890): first a DrawSeriesID, as likely as its heaviest soul, then any soul of it.
   Souls without a series stand alone. A series stays in after one of its souls has been drawn. */
static int draw_soul(int cat)
{
	int c[SOUL_COUNT], n = 0, tot = 0, w[SOUL_COUNT] = {0}; /* w: by the first soul of each series */
	for(int s = 0; s < SOUL_COUNT; s++) if(souls[s].cat == cat && !souls[s].guaranteed && soul_available(s) && !soul_offered(s)) c[n++] = s;
	auto Group = [&](int i) { for(int j = 0; souls[c[i]].series && j < i; j++) if(souls[c[j]].series == souls[c[i]].series) return j; return i; };
	for(int i = 0; i < n; i++) { int g = Group(i), v = souls[c[i]].weight ? souls[c[i]].weight : 1; if(v > w[g]) w[g] = v; }
	for(int i = 0; i < n; i++) tot += w[i];
	if(!n) return -1;
	int r = rnd(tot), g = 0;
	while(g < n - 1 && r >= w[g]) r -= w[g++];
	int m[SOUL_COUNT], k = 0;
	for(int i = 0; i < n; i++) if(Group(i) == g) m[k++] = c[i];
	return m[rnd(k)];
}

void search_begin(bool win)
{
	G.search_win = win;
	/* MaxSearchCount: clamp(alcohol / 5 + 1, 1, 4) after a win, 1 after a loss */
	int n = G.last_p_alc / 5 + 1; if(n > 4) n = 4; if(n < 1) n = 1;
	G.max_searches = G.searches = win ? n : 1;
	G.bar_drink_used = false; G.recent_n = 0;
	for(int i = 0; i < SPOT_COUNT; i++) G.spot_soul[i] = -1;
	/* bGuaranteedWhenAvailable souls take their FixedSpotCandidates */
	for(int s = 0; s < SOUL_COUNT; s++) {
		if(!souls[s].guaranteed || !soul_available(s)) continue;
		for(int i = 0; i < SPOT_COUNT; i++) if(spot_ue_id[i] == souls[s].spot && G.spot_soul[i] < 0) { G.spot_soul[i] = s; break; }
	}
	/* SoulDropCount 3 after a win, UniqueSoulDrawRate 80, else Common (BCS_GameLevelDataAsset constructor 0x144de6a20) */
	if(win) for(int k = 0; k < 3; k++) {
		int sp = free_spot(); if(sp < 0) break;
		int s = draw_soul(rnd(100) < 80 ? SOUL_UNIQUE : SOUL_COMMON);
		if(s < 0) s = draw_soul(SOUL_UNIQUE);
		if(s < 0) s = draw_soul(SOUL_COMMON);
		if(s >= 0) G.spot_soul[sp] = s;
	}
	hide_rabbits();
}

/* soul acquired: AcquireEffect now, PassiveEffect permanently, NextRoundEffect for the next round */
bool soul_acquire(int s, int spot)
{
	const soul_t *o = &souls[s];
	/* the key souls (Category Special) never cost a search, so a level can always be cleared */
	bool free = o->cat == SOUL_SPECIAL;
	if((!free && G.searches <= 0) || G.coins < o->cost) return false;
	add_coins(-o->cost);
	if(!free) G.searches--;
	if(spot >= 0) G.spot_soul[spot] = -1;
	if(G.soul_n[s] < 255) G.soul_n[s]++;
	if(G.recent_n >= 5) { for(int i = 0; i < 4; i++) G.recent[i] = G.recent[i + 1]; G.recent_n = 4; }
	G.recent[G.recent_n++] = (int8_t)s;
	if(o->unlock >= 0) G.unlocked |= 1 << o->unlock;
	for(int c = 0; c < C_COUNT; c++) if(o->rmask >> c & 1 && G.rank[c] < o->rank_to) G.rank[c] = o->rank_to;
	if(o->key) { G.keys |= o->key; G.keys_ever |= o->key; }
	if(o->n_cg) G.nr_cg = (G.nr_cg ? G.nr_cg : 1) * o->n_cg;
	G.nr_free += o->n_free; G.nr_max += o->n_max; G.nr_req += o->n_req;
	G.nr_draw += o->n_draw; G.nr_draw_mask |= o->n_draw_mask;
	if(o->n_boost >= 0) G.nr_boost |= 1 << o->n_boost;
	G.hand_limit = hand_limit_calc();
	return true;
}

/* DA_GameLevel_0N.AdvanceCondition */
bool level_can_advance(void)
{
	switch(G.level) {
	case 1: return G.keys & K_SILVER;
	case 2: return G.keys & K_GOLD;
	case 3: return G.level_approved;   /* bRequireScriptApproval: CS_EVENT_220_00 @ApproveLevelAdvance */
	case 4: return G.level_wins >= 3;
	default: return G.level_wins >= 99;
	}
}

void level_advance(void)
{
	G.level_approved = false; G.level_advanced = true;
	G.level++; G.level_wins = 0; G.round = 1;
	/* DA_GameLevel_03.KeyItemsLostOnLevelStart */
	if(G.level == 3) G.keys &= ~(K_SILVER | K_GOLD);
}

void level_won(void)
{
	G.level_wins++;
	/* Goddess Fragment: GrantOnFamDefeatedBy Pukey Kiss; first grant unlocks Astaquila */
	if(G.fragment && !(G.keys & K_FRAGMENT)) {
		if(!(G.keys_ever & K_FRAGMENT)) G.unlocked |= 1 << D_ASTAQUILA;
		G.keys |= K_FRAGMENT; G.keys_ever |= K_FRAGMENT;
	}
	/* DA_GameLevel_03.KeyItemsReturnedOnWin at 3 wins */
	if(G.level == 3 && G.level_wins == 3) G.keys |= G.keys_ever & (K_SILVER | K_GOLD);
	int r = G.level_wins + 1, last = G.challenge ? 99 : 3; G.round = r > last ? last : r;
}

/* generated by tools/gen_souls.py from DA_Soul_* */
const soul_t souls[SOUL_COUNT] = {
	/* SOULS_COMMON_BLESSED01 */ {"Blessed Soul", "If you desire the power of blessing, kindly confess your repentance for the sins you have committed.", "In honor of your repentance, I shall entrust my soul to you. Kindly drink this blessing down in one breath.", "For the next round only, your starting hand size will be increased by 1. Also, the Drunken Deception cards' required intoxication will be decreased by 3.",
		1, 50, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, -3, 1, 7, -1, 0, 0},
	/* SOULS_COMMON_DRUNKARD01 */ {"Drunkard's Soul", "If you... want power, admit the sin of drowning in drink and confess...", "You who drown in drink. In light of that weakness... I'll entrust my soul to you. Drink it down in one breath... Bleeeurgh.", "For the next round only, your max intoxication will be increased by 6.",
		1, 50, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 6, 0, 0, 0, -1, 0, 0},
	/* SOULS_COMMON_ENVY05 */ {"Envious Soul V", "If you want my power, please confess the Sin of Envy carved into your soul.", "You who worship sin. For the sake of that sin, I'll entrust my soul to you. Please, drink it down in one breath.", "During the next round, Hell's liquor \"Leviavit\" will be more likely to show up.",
		1, 50, 0, 0, 19, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 9, 0, 11},
	/* SOULS_COMMON_GLUTTONY05 */ {"Gluttonous Soul V", "Want my power, pal? Then confess the Sin of Gluttony carved into your soul.", "You who worship sin. For that sin, I'll hand my soul over to you. Chug it down in one go.", "During the next round, Hell's liquor \"Beelzebourbon\" will be more likely to show up.",
		1, 50, 0, 0, 24, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 10, 0, 12},
	/* SOULS_COMMON_GREED05 */ {"Greedy Soul V", "If you desire Our power, confess the Sin of Greed carved into your soul.", "You who worship sin. In consideration of that sin, We shall entrust Our soul to you. Drain it in a single breath.", "During the next round, Hell's liquor \"Mammotreau\" will be more likely to show up.",
		1, 50, 0, 0, 28, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 8, 0, 10},
	/* SOULS_COMMON_LUST05 */ {"Lustful Soul V", "If you want my power, dear, confess the Sin of Lust carved into your soul.", "You who worship sin. For the sake of that sin, I'll give my soul over to you. Now drink it down in one breath, won't you?", "During the next round, Hell's liquor \"Asmoretto\" will be more likely to show up.",
		1, 50, 0, 0, 37, 0, 0, 0, 0, 1, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 6, 0, 8},
	/* SOULS_COMMON_MISER01 */ {"Miser's Soul", "If you want my power, youngster, admit your fixation on money and confess.", "You who are chained to money. In light of that fixation, I'll entrust my soul to you. Drink it down in one breath, go on.", "For the next round only, coins gained will be doubled.",
		1, 50, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		2, 0, 0, 0, 0, 0, -1, 0, 0},
	/* SOULS_COMMON_PRIDE05 */ {"Prideful Soul V", "If you desire my power, confess the Sin of Pride carved into your soul.", "You who worship vice. In deference to that sin, I entrust my soul to you. Drain it in a single breath.", "During the next round, Hell's liquor \"Lucifabsinthe\" will be more likely to show up.",
		1, 50, 0, 0, 42, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 4, 0, 6},
	/* SOULS_COMMON_REJECTION01 */ {"Intolerant Soul", "If you seek my power, admit the sin of intolerance and confess.", "You who reject others. In light of that narrowness of mind, I shall entrust my soul to you. Drink it down in one breath.", "For the next round only, you can use \"Change\" one additional time per turn at no cost.",
		1, 50, 0, 0, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 1, 0, 0, 0, 0, -1, 0, 0},
	/* SOULS_COMMON_SLOTH05 */ {"Slothful Soul V", "If you desire my power... Confess the Sin of Sloth carved into your soul...", "You who worship sin. In deference to that sin, I shall entrust my soul to you. Drink it down in one breath, if you would...", "During the next round, Hell's liquor \"Belphemead\" will be more likely to show up.",
		1, 50, 0, 0, 47, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 5, 0, 7},
	/* SOULS_COMMON_WRATH05 */ {"Wrathful Soul V", "You want my power? Then confess the Sin of Wrath carved into your soul.", "You who worship sin. For that sin, I'll hand my soul over to you. Drink it down in one go.", "During the next round, Hell's liquor \"Satavodka\" will be more likely to show up.",
		1, 50, 0, 0, 51, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 7, 0, 9},
	/* SOULS_UNIQUE_CHARITY01 */ {"Benevolent Soul", "If you desire the power of benevolence, confess your repentance for the sins you have committed, child.", "In honor of your repentance, I shall entrust my soul to you. Drink this benevolence down in one breath.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_COURAGE01 */ {"Courageous Soul", "If you desire the power of courage, confess your repentance for the sins you have committed.", "In honor of your repentance, I entrust my soul to you. With courage, drink it down in one breath.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 5, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_DAREKA01 */ {"Lost Soul I", "(If you desire power, confess the sin sleeping in your soul.)", "(You who bear sin. To take back your power, drink this soul down in one breath.)", "The \"Check,\" \"Double-Fist,\" and \"Cool Off\" Drunken Deception cards will be enhanced. Their Lv. 2 effects become available once your intoxication is high enough.",
		0, 50, 10, 2, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 7, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 2},
	/* SOULS_UNIQUE_DAREKA02 */ {"Lost Soul II", "(If you desire power, confess the sin eating away at your soul.)", "(You who are cursed by sin. To take back your power, drink this soul down in one breath.)", "The \"Check,\" \"Double-Fist,\" and \"Cool Off\" Drunken Deception cards will be enhanced, and their Lv. 3 effects become available once your intoxication is high enough.",
		0, 50, 10, 2, 13, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 7, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 2},
	/* SOULS_UNIQUE_DAREKA03 */ {"Lost Soul III", "(If you desire power, confess your sin to prove who you are.)", "(You who exist alongside sin. To take back your power, drink this soul down in one breath.)", "The \"Check,\" \"Double-Fist,\" and \"Cool Off\" Drunken Deception cards will be enhanced, and their Lv. MAX effects become available once your intoxication is high enough.",
		0, 50, 10, 2, 14, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 7, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 2},
	/* SOULS_UNIQUE_ENVY01 */ {"Envious Soul I", "If you want my power, please admit the Sin of Envy and confess.", "You who bear sin. For the sake of that sin, I'll entrust my soul to you. Please, drink it down in one breath.", "Hell's liquor \"Leviavit\" can now show up in Russian roulette. After you drink it, you will obtain the \"Resetting Shot\" Drunken Deception card during the next draw phase.",
		0, 50, 5, 3, -1, 0, 0, 0, 4, 0, 0, 0, 0,
		9, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 11},
	/* SOULS_UNIQUE_ENVY02 */ {"Envious Soul II", "If you want my power, please nurture the Sin of Envy and confess.", "You who pile sin upon sin. For the sake of that sin, I'll entrust my soul to you. Please, drink it down in one breath.", "The \"Resetting Shot\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 5, 3, 16, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 512, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 11},
	/* SOULS_UNIQUE_ENVY03 */ {"Envious Soul III", "If you want my power, please let yourself be held captive by the Sin of Envy and confess.", "You who are held captive by sin. For the sake of that sin, I'll entrust my soul to you. Please, drink it down in one breath.", "The \"Resetting Shot\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 5, 3, 17, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 512, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 11},
	/* SOULS_UNIQUE_ENVY04 */ {"Envious Soul IV", "If you want my power, please confess the Sin of Envy that can no longer be redeemed.", "You who make a faith of sin. For the sake of that sin, I'll entrust my soul to you. Please, drink it down in one breath.", "The \"Resetting Shot\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 5, 3, 18, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 512, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 11},
	/* SOULS_UNIQUE_FAITH01 */ {"Faithful Soul", "If you desire the power of faith, confess your repentance for the sins you have committed.", "In honor of your repentance, I entrust my soul to you. For faith, drink it down in one breath.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 3, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_GLUTTONY01 */ {"Gluttonous Soul I", "Want my power, pal? Then own up to the Sin of Gluttony and confess.", "You who bear sin. For that sin, I'll hand my soul over to you. Chug it down in one go.", "Hell's liquor \"Beelzebourbon\" can now show up in Russian roulette. After you drink it, you will obtain the \"Doping\" Drunken Deception card during the next draw phase.",
		0, 50, 10, 4, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		10, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 12},
	/* SOULS_UNIQUE_GLUTTONY02 */ {"Gluttonous Soul II", "Want my power, pal? Then savor the Sin of Gluttony and confess.", "You who pile sin upon sin. For that sin, I'll hand my soul over to you. Chug it down in one go.", "The \"Doping\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 10, 4, 21, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 64, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 12},
	/* SOULS_UNIQUE_GLUTTONY03 */ {"Gluttonous Soul III", "Want my power, pal? Then gorge on the Sin of Gluttony and confess.", "You who gorge on sin. For that sin, I'll hand my soul over to you. Chug it down in one go.", "The \"Doping\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 10, 4, 22, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 64, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 12},
	/* SOULS_UNIQUE_GLUTTONY04 */ {"Gluttonous Soul IV", "Want my power, pal? Then confess the Sin of Gluttony that can no longer be redeemed.", "You who make a faith of sin. For that sin, I'll hand my soul over to you. Chug it down in one go.", "The \"Doping\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 10, 4, 23, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 64, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 12},
	/* SOULS_UNIQUE_GREED01 */ {"Greedy Soul I", "If you desire Our power, admit the Sin of Greed and confess.", "You who bear sin. In consideration of that sin, We shall entrust Our soul to you. Drain it in a single breath.", "Hell's liquor \"Mammotreau\" can now show up in Russian roulette. After you drink it, you will obtain the \"Demon's Blessing\" Drunken Deception card during the next draw phase.",
		0, 50, 15, 5, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		8, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 10},
	/* SOULS_UNIQUE_GREED02 */ {"Greedy Soul II", "If you desire Our power, covet the Sin of Greed and confess.", "You who pile sin upon sin. In consideration of that sin, We shall entrust Our soul to you. Drain it in a single breath.", "The \"Demon's Blessing\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 15, 5, 25, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 8, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 10},
	/* SOULS_UNIQUE_GREED03 */ {"Greedy Soul III", "If you desire Our power, devour the Sin of Greed and confess.", "You who devour sin. In consideration of that sin, We shall entrust Our soul to you. Drain it in a single breath.", "The \"Demon's Blessing\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 15, 5, 26, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 8, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 10},
	/* SOULS_UNIQUE_GREED04 */ {"Greedy Soul IV", "If you desire Our power, confess the Sin of Greed that can no longer be redeemed.", "You who make a faith of sin. In consideration of that sin, We shall entrust Our soul to you. Drain it in a single breath.", "The \"Demon's Blessing\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 15, 5, 27, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 8, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 10},
	/* SOULS_UNIQUE_HOPE01 */ {"Hopeful Soul", "If you desire the power of hope, confess your repentance for the sins you have committed.", "In honor of your repentance, I entrust my soul to you. Drink this hope down in one breath.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 2, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_ICE01 */ {"Cursed Soul I", "Heehee... If you wish to live, even at the cost of denying yourself, admit the Sin of Existing and confess...", "Foolish soul, denying your own self. Let my soul defile you...", "Your max intoxication will be increased by 5. You can use \"Change\" one additional time per turn at no cost.",
		0, 10, 0, 0, -1, 0, 0, 0, 0, 0, 1, 1, 12,
		-1, 0, 0, 0, 5, 1, 0,
		0, 0, 0, 0, 0, 0, -1, 1, 4},
	/* SOULS_UNIQUE_ICE02 */ {"Cursed Soul II", "Heehee... If you wish to live, even at the cost of denying yourself, admit the Sin of Existing and confess...", "Foolish soul, denying your own self. Let my soul ravish you...", "Your max intoxication will be increased by 8. You can use \"Change\" one additional time per turn at no cost.",
		0, 10, 0, 0, 30, 0, 0, 0, 0, 0, 1, 1, 12,
		-1, 0, 0, 0, 8, 1, 0,
		0, 0, 0, 0, 0, 0, -1, 1, 4},
	/* SOULS_UNIQUE_ICE03 */ {"Cursed Soul III", "Heehee... If you wish to live, even at the cost of denying yourself, admit the Sin of Existing and confess...", "Foolish soul, denying your own self. Let my soul swallow you whole...", "Your max intoxication will be increased by 12. You can use \"Change\" one additional time per turn at no cost.",
		0, 10, 0, 0, 31, 0, 0, 0, 0, 0, 1, 1, 12,
		-1, 0, 0, 0, 12, 1, 0,
		0, 0, 0, 0, 0, 0, -1, 1, 4},
	/* SOULS_UNIQUE_JUSTICE01 */ {"Just Soul", "If you desire the power of justice, confess your repentance for the sins you have committed!", "In honor of your repentance, I entrust my soul to you! For justice, drink it down in one gulp!", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 4, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_LUST01 */ {"Lustful Soul I", "If you want my power, dear, admit the Sin of Lust and confess.", "You who bear sin. For the sake of that sin, I'll give my soul over to you. Now drink it down in one breath, won't you?", "Hell's liquor \"Asmoretto\" can now show up in Russian roulette. After you drink it, you will obtain the \"Pukey Kiss\" Drunken Deception card during the next draw phase.",
		0, 50, 5, 6, -1, 0, 0, 0, 0, 1, 0, 0, 0,
		6, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 8},
	/* SOULS_UNIQUE_LUST02 */ {"Lustful Soul II", "If you want my power, dear, crave the Sin of Lust and confess.", "You who pile sin upon sin. For the sake of that sin, I'll give my soul over to you. Now drink it down in one breath, won't you?", "The \"Pukey Kiss\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 5, 6, 34, 0, 0, 0, 0, 1, 0, 0, 0,
		-1, 256, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 8},
	/* SOULS_UNIQUE_LUST03 */ {"Lustful Soul III", "If you want my power, dear, drown in the Sin of Lust and confess.", "You who drown in sin. For the sake of that sin, I'll give my soul over to you. Now drink it down in one breath, won't you?", "The \"Pukey Kiss\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 5, 6, 35, 0, 0, 0, 0, 1, 0, 0, 0,
		-1, 256, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 8},
	/* SOULS_UNIQUE_LUST04 */ {"Lustful Soul IV", "If you want my power, dear, confess the Sin of Lust that can no longer be redeemed.", "You who make a faith of sin. For the sake of that sin, I'll give my soul over to you. Now drink it down in one breath, won't you?", "The \"Pukey Kiss\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 5, 6, 36, 0, 0, 0, 0, 1, 0, 0, 0,
		-1, 256, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 8},
	/* SOULS_UNIQUE_ORDER01 */ {"Disciplined Soul", "If you desire order in your power, confess your repentance for the sins you have committed.", "In honor of your repentance, this soul is hereby entrusted to you. Drink it down in due order.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 5, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_PRIDE01 */ {"Prideful Soul I", "If you desire my power, admit the Sin of Pride and confess.", "You who bear sin. In deference to that sin, I entrust my soul to you. Drain it in a single breath.", "Hell's liquor \"Lucifabsinthe\" can now show up in Russian roulette. After you drink it, you will obtain the \"Heaven or Hell\" Drunken Deception card during the next draw phase.",
		0, 50, 15, 7, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		4, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 6},
	/* SOULS_UNIQUE_PRIDE02 */ {"Prideful Soul II", "If you desire my power, boast of the Sin of Pride and confess.", "You who pile sin upon sin. In deference to that sin, I entrust my soul to you. Drain it in a single breath.", "The \"Heaven or Hell\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 15, 7, 39, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 128, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 6},
	/* SOULS_UNIQUE_PRIDE03 */ {"Prideful Soul III", "If you desire my power, glory in the Sin of Pride and confess.", "You who are steeped in sin. In deference to that sin, I entrust my soul to you. Drain it in a single breath.", "The \"Heaven or Hell\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 15, 7, 40, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 128, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 6},
	/* SOULS_UNIQUE_PRIDE04 */ {"Prideful Soul IV", "If you desire my power, confess the Sin of Pride that can no longer be redeemed.", "You who make a faith of sin. In deference to that sin, I entrust my soul to you. Drain it in a single breath.", "The \"Heaven or Hell\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 15, 7, 41, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 128, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 6},
	/* SOULS_UNIQUE_PRUDENCE01 */ {"Prudent Soul", "If you desire the power of prudence, confess your repentance for the sins you have committed.", "In honor of your repentance, I entrust this soul to you. Think it through, then drink it down.", "Your max intoxication will be increased by 5.",
		0, 50, 10, 1, -1, 4, 0, 0, 0, 0, 0, 0, 0,
		-1, 0, 0, 0, 5, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 3},
	/* SOULS_UNIQUE_SLOTH01 */ {"Slothful Soul I", "If you desire my power... Admit the Sin of Sloth and confess...", "You who bear sin. In deference to that sin, I shall entrust my soul to you. Drink it down in one breath, if you would...", "Hell's liquor \"Belphemead\" can now show up in Russian roulette. After you drink it, you will obtain the \"Bell of Confusion\" Drunken Deception card during the next draw phase.",
		0, 50, 10, 8, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		5, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 7},
	/* SOULS_UNIQUE_SLOTH02 */ {"Slothful Soul II", "If you desire my power... Indulge in the Sin of Sloth and confess...", "You who pile sin upon sin. In deference to that sin, I shall entrust my soul to you. Drink it down in one breath, if you would...", "The \"Bell of Confusion\" Drunken Deception card will be enhanced. Its Lv. 2 effect becomes available once your intoxication is high enough.",
		0, 50, 10, 8, 44, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 16, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 7},
	/* SOULS_UNIQUE_SLOTH03 */ {"Slothful Soul III", "If you desire my power... Wallow in the Sin of Sloth and confess...", "You who wallow in sin. In deference to that sin, I shall entrust my soul to you. Drink it down in one breath, if you would...", "The \"Bell of Confusion\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 10, 8, 45, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 16, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 7},
	/* SOULS_UNIQUE_SLOTH04 */ {"Slothful Soul IV", "If you desire my power... Confess the Sin of Sloth that can no longer be redeemed...", "You who make a faith of sin. In deference to that sin, I shall entrust my soul to you. Drink it down in one breath, if you would...", "The \"Bell of Confusion\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 10, 8, 46, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 16, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 7},
	/* SOULS_UNIQUE_WRATH01 */ {"Wrathful Soul I", "You want my power? Then admit the Sin of Wrath and confess.", "You who bear sin. For that sin, I'll hand my soul over to you. Drink it down in one go.", "Hell's liquor \"Satavodka\" can now show up in Russian roulette. After you drink it, you will obtain the \"Breakthrough\" Drunken Deception card during the next draw phase.",
		0, 50, 20, 9, -1, 0, 0, 0, 0, 0, 0, 0, 0,
		7, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 9},
	/* SOULS_UNIQUE_WRATH02 */ {"Wrathful Soul II", "You want my power? Then glorify the Sin of Wrath and confess.", "You who pile sin upon sin. For that sin, I'll hand my soul over to you. Drink it down in one go.", "The \"Breakthrough\" Drunken Deception card will be enhanced. Its Lv. 2 effect will be unlocked depending on your intoxication.",
		0, 50, 20, 9, 48, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 32, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 9},
	/* SOULS_UNIQUE_WRATH03 */ {"Wrathful Soul III", "You want my power? Then burn with the Sin of Wrath and confess.", "You who burn with sin. For that sin, I'll hand my soul over to you. Drink it down in one go.", "The \"Breakthrough\" Drunken Deception card will be enhanced. Its Lv. 3 effect becomes available once your intoxication is high enough.",
		0, 50, 20, 9, 49, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 32, 2, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 9},
	/* SOULS_UNIQUE_WRATH04 */ {"Wrathful Soul IV", "You want my power? Then confess the Sin of Wrath that can no longer be redeemed.", "You who make a faith of sin. For that sin, I'll hand my soul over to you. Drink it down in one go.", "The \"Breakthrough\" Drunken Deception card will be enhanced. Its Lv. MAX effect becomes available once your intoxication is high enough.",
		0, 50, 20, 9, 50, 0, 0, 0, 0, 0, 0, 0, 0,
		-1, 32, 3, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, -1, 0, 9},
	/* SOULS_SPECIAL_GOLD01 */ {"Golden Soul", "I am a part of you. A fragment of a sin that was never forgiven. If you have the courage to swallow me, I shall grant you the Key.", "Thy sins are forgiven.", "Your max hand size will be increased by 1. You will be able to bring forth a special key.",
		2, 0, 0, 0, -1, 2, 2, 3, 0, 0, 0, 1, 6,
		-1, 0, 0, 2, 0, 0, 1,
		0, 0, 0, 0, 0, 0, -1, 0, 1},
	/* SOULS_SPECIAL_SILVER01 */ {"Silver Soul", "I am a part of you. A fragment of a sin you forgot. If you have the courage to swallow me, I shall grant you the Key.", "Repent, for the kingdom of heaven is at hand.", "Your max hand size will be increased by 1. You will be able to bring forth a special key.",
		2, 0, 0, 0, -1, 0, 1, 3, 0, 0, 0, 1, 6,
		-1, 0, 0, 1, 0, 0, 1,
		0, 0, 0, 0, 0, 0, -1, 0, 5},
};

/* text key of each soul */
const char *const soul_ids[SOUL_COUNT] = {"SOULS_COMMON_BLESSED01", "SOULS_COMMON_DRUNKARD01", "SOULS_COMMON_ENVY05", "SOULS_COMMON_GLUTTONY05", "SOULS_COMMON_GREED05", "SOULS_COMMON_LUST05", "SOULS_COMMON_MISER01", "SOULS_COMMON_PRIDE05", "SOULS_COMMON_REJECTION01", "SOULS_COMMON_SLOTH05", "SOULS_COMMON_WRATH05", "SOULS_UNIQUE_CHARITY01", "SOULS_UNIQUE_COURAGE01", "SOULS_UNIQUE_DAREKA01", "SOULS_UNIQUE_DAREKA02", "SOULS_UNIQUE_DAREKA03", "SOULS_UNIQUE_ENVY01", "SOULS_UNIQUE_ENVY02", "SOULS_UNIQUE_ENVY03", "SOULS_UNIQUE_ENVY04", "SOULS_UNIQUE_FAITH01", "SOULS_UNIQUE_GLUTTONY01", "SOULS_UNIQUE_GLUTTONY02", "SOULS_UNIQUE_GLUTTONY03", "SOULS_UNIQUE_GLUTTONY04", "SOULS_UNIQUE_GREED01", "SOULS_UNIQUE_GREED02", "SOULS_UNIQUE_GREED03", "SOULS_UNIQUE_GREED04", "SOULS_UNIQUE_HOPE01", "SOULS_UNIQUE_ICE01", "SOULS_UNIQUE_ICE02", "SOULS_UNIQUE_ICE03", "SOULS_UNIQUE_JUSTICE01", "SOULS_UNIQUE_LUST01", "SOULS_UNIQUE_LUST02", "SOULS_UNIQUE_LUST03", "SOULS_UNIQUE_LUST04", "SOULS_UNIQUE_ORDER01", "SOULS_UNIQUE_PRIDE01", "SOULS_UNIQUE_PRIDE02", "SOULS_UNIQUE_PRIDE03", "SOULS_UNIQUE_PRIDE04", "SOULS_UNIQUE_PRUDENCE01", "SOULS_UNIQUE_SLOTH01", "SOULS_UNIQUE_SLOTH02", "SOULS_UNIQUE_SLOTH03", "SOULS_UNIQUE_SLOTH04", "SOULS_UNIQUE_WRATH01", "SOULS_UNIQUE_WRATH02", "SOULS_UNIQUE_WRATH03", "SOULS_UNIQUE_WRATH04", "SOULS_SPECIAL_GOLD01", "SOULS_SPECIAL_SILVER01"};

/* ------------------------------------------------------------------ what the cards do (SkillEffects of DA_SkillItemV2_00NN) */
static int pool_card(void)
{
	int pool[C_COUNT], n = 0;
	for(int c = 0; c < 3; c++) pool[n++] = c;
	for(int d = 0; d < D_COUNT; d++) if(drinks[d].card >= 0 && (G.unlocked & (1 << d))) pool[n++] = drinks[d].card;
	return pool[rnd(n)];
}
bool card_needs_glass(int t) { return t == C_CHECK || t == C_BLESSING || t == C_BREAK || t == C_HEAVENHELL; }
bool card_ends_hand(int t) { return t == C_TWOHAND || t == C_BELL; }
int check_extra_pct(int r) { static const int p[4] = {0, 30, 60, 90}; return p[r & 3]; }
int twohand_halve_pct(int r) { static const int p[4] = {0, 10, 25, 50}; return p[r & 3]; }
int bell_pct(int r) { static const int p[4] = {50, 70, 90, 100}; return p[r & 3]; }
void use_cooloff(int r)
{
	static const int a[4] = {8, 8, 8, 10}, m[4] = {3, 2, 1, 1};
	G.p_alc -= a[r & 3]; if(G.p_alc < 0) G.p_alc = 0;
	G.p_max -= m[r & 3]; if(G.p_max < 1) G.p_max = 1;
	G.cooloff_uses++;
}
void use_blessing(int r, int g) { int v = G.glass[g].abv * (2 + (r & 3)); G.glass[g].abv = v > 99 ? 99 : v < -99 ? -99 : v; }
void use_break(int r, int g)
{
	static const int n[4] = {0, 1, 1, 2};
	G.glass[g].removed = true;
	if((r & 3) != 1 || rnd(100) < 50) G.extra_checks += n[r & 3];
}
void use_heavenhell(bool water, int g) { G.glass[g].drink = water ? D_WATER : D_HELLSPIRYTUS; { int v = drinks[G.glass[g].drink].abv * G.mult; G.glass[g].abv = v > 99 ? 99 : v < -99 ? -99 : v; } G.glass[g].known = true; }   /* the new drink is multiplied like any glass on the board */
void use_reset(int r)
{
	for(int i = 0; i < G.hand_n; i++) if(!cards[G.hand[i].type].passive) { G.hand[i].type = (int8_t)pool_card(); G.hand[i].sealed = 0; }
	if(rnd(100) < (r & 3 ? (r == 1 ? 25 : r == 2 ? 50 : 100) : 0)) G.extra_checks++;
}
/* Femme's Blessing: the limit drops by 10 unless the player's drink was stronger than hers */
bool blessing_after_cheers(int player_abv, int fam_abv)
{
	if(!G.blessing || player_abv > fam_abv) return false;
	G.p_max -= 10; if(G.p_max < 1) G.p_max = 1; return true;
}
}
