// Match rules, souls and progress, worked out from the original data and code. Plain data, no engine types.
#pragma once
#include <stdint.h>
namespace dgr {
/* Battle rules of Drunken Goddess Reflux. Sources: dgr-work/re/ notes (native code),
   dgr-work/gameplay.json (data assets), texts.json (rule and card texts). */

/* ---- drinks (DA_Drink_0010 .. 0120) */
enum { D_HELLMOUTH, D_HELLQUILA, D_WATER, D_HELLSPIRYTUS, D_LUCIFABSINTHE, D_BELPHEMEAD, D_ASMORETTO,
       D_SATAVODKA, D_MAMMOTREAU, D_LEVIAVIT, D_BEELZEBOURBON, D_ASTAQUILA, D_COUNT };
typedef struct {
	const char *name;
	int16_t abv;
	uint8_t special;       /* House Special */
	uint8_t transform_only;/* bDrawOnlyByTransform */
	int8_t card;           /* AdditionalSpecialSkill (C_*) or -1 */
	uint8_t img;
} drink_t;
extern const drink_t drinks[D_COUNT];

/* ---- Drunken Deception cards (DA_SkillItemV2_00NN) */
enum { C_CHECK, C_TWOHAND, C_COOLOFF, C_BLESSING, C_BELL, C_BREAK, C_DOPING, C_HEAVENHELL, C_PUKEYKISS,
       C_RESET, C_LIVER, C_BADBUZZ, C_COUNT };
typedef struct {
	const char *name;
	int8_t req[4];         /* RankRequiredAlcohol; relative to max for Pukey Kiss */
	uint8_t relative, passive, img;
} card_t;
extern const card_t cards[C_COUNT];

typedef struct { int8_t type, rank, turns, sealed; } hcard_t;
#define HAND_MAX 10

/* ---- Femme's Deception (DA_FamSkillItem_00NN) */
enum { R_NONE, R_DOUBLE, R_TRIPLE, R_CHASER, R_HELLSPIRYTUS, R_INFERNO, R_ASTAQUILA, R_CHAOS, R_SUDDEN,
       R_BRAINFOG, R_10, R_ARMAGEDDON, R_LIMIT, R_DECREE, R_LASTCALL, R_HANGOVER, R_BLIND, R_BLESSING,
       R_PROHIBITION, R_TAX, R_COUNT };

enum { WHO_NONE, WHO_PLAYER, WHO_FAM };

typedef struct {
	int16_t drink;
	int16_t abv;           /* alcohol actually in the glass (blessings, Double...) */
	bool known, removed;
	uint8_t taken;         /* WHO_* */
	uint8_t taken2;        /* second drinker (Bell of Confusion / Double-Fist) */
} glass_t;

enum { K_SILVER = 1, K_GOLD = 2, K_FRAGMENT = 4 };
/* EBCS_SearchModeInteractPointID values used by the bar menu */
enum { SP_GRAMOPHONE, SP_GRAMOBOX, SP_MIRROR, SP_PAINT_R, SP_PAINT_L, SP_ARMOR, SP_SHELF, SP_WALLET, SP_TOILET, SPOT_COUNT };
extern const uint8_t spot_ue_id[SPOT_COUNT];
extern const char *const spot_name[SPOT_COUNT];
/* where a bunny can hide (BCS_RabbitRule.Spots, CoinRabbitSpots) */
enum { RB_TABLE, RB_BOX, RB_BACKROOM, RB_UNDER, RB_CHEST, RB_TOILET, RB_ARMOR, RB_CHAIR, RABBIT_SPOTS };
extern const char *const rabbit_spot_name[RABBIT_SPOTS];

typedef struct {
	/* progress (saved) */
	int level, round, wins, difficulty;
	int lives, coins;
	int p_level, xp, run_xp, persist_max;
	uint16_t unlocked;     /* bit per D_* */
	int8_t rank[C_COUNT];  /* owned rank 0..3 */
	/* match */
	int p_alc, p_max, f_alc, f_max;
	int gauge;
	int turn, rerolls, free_changes;
	int glasses_drunk;     /* this match, by the player (Doping) */
	int16_t bottles[3];
	glass_t glass[3];
	hcard_t hand[HAND_MAX]; int hand_n, hand_limit;
	int last_bonus[3], last_coin;
	/* Femme's Deception */
	int rule[2], sugg[2], sugg_cost, rule_changes;
	int mult, cu_mult, cg_mult, gauge_mult;
	int req_add;           /* Brain Fog */
	int tax;               /* Trick Tax */
	int limit_type;        /* Limit: only this card type usable (-1 none) */
	bool blind, decree, lastcall, blessing, chaser, hellsp, armageddon, inferno, sudden, astaquila;
	/* pending effects */
	int pukey_rank;        /* -1 none: after next draw the hand becomes rank Checks */
	int extra_checks;      /* Breakthrough */
	bool pukey_now;        /* this turn's gain goes to Femme */
	bool fragment;         /* Femme defeated by Pukey Kiss this match */
	/* souls and key items (BCS_SoulSubsystem) */
	uint8_t soul_n[64];    /* AcquiredSoulCounts */
	uint8_t keys, keys_ever; /* K_* */
	int level_wins;
	bool tip_lust;         /* TipAcquired(LustSoul) */
	int nr_cg, nr_free, nr_max, nr_req, nr_draw; uint16_t nr_draw_mask, nr_boost; /* PendingNextRoundSoulIDs totals */
	int round_cg, round_req; uint16_t round_boost; /* ActiveRoundTotals */
	/* search mode (BCS_SearchModeSubsystem) */
	bool search_win; int searches, max_searches;
	int8_t spot_soul[SPOT_COUNT];
	int8_t old_rabbit;             /* unused, keeps older saves readable */
	uint16_t memos;                /* notes found, bit N = Memo0N0 */
	bool bar_drink_used, bar_drink_pending;
	int last_p_alc;
	/* story (event scripts) */
	uint16_t endings, endings_run; /* AchieveEnding bits (1 << id): ever / this run */
	uint8_t tips;          /* MarkTipAcquired: 1 LustSoul, 2/4/8 painting memos */
	uint8_t paintings;     /* MarkPaintingSeen: 1 Femme's room, 2 restroom, 4 bar */
	uint8_t one_nights;    /* RecordOneNight this run */
	uint8_t cooloff_uses;  /* Cool Off used this match (SelfDestructUseCount 3 -> END_050) */
	bool seen_opening, fam_in_room, in_room, morning_talk, docs_read, level_approved, level_advanced;
	/* Fields below were added later. A save from before them is read as a prefix (save.c), so new fields go
	   at the end, and this first one is aligned so it can't fall into the old struct's tail padding. */
	alignas(4) int8_t rabbit[RABBIT_SPOTS];   /* -2 nothing, -1 a bunny with coins only, else the note it brings */
	/* "99 Showdowns in Hell" (DA_GameLevel_05): its own save file; level stays 5 and round counts 1..99 */
	bool challenge, ch_l4;         /* this round is a LEVEL 4 battle */
	uint8_t ch_round, ch_max_il;   /* ChallengeBattleRound, MaxStartedInternalLevel */
	uint8_t f_phase;               /* CurrentPhase: set with Femme's idle animation, kept until the next one */
	int8_t doping_rank;            /* -1 none: Demon's Livers come with the next draw */
	uint8_t where;                 /* what Continue resumes: 0 match, 1 search */
	bool retry; uint8_t rabbits_met; uint32_t tip_bits;
	int16_t round_max;             /* ActiveRoundTotals.AlcoholMaxBonus */
	int8_t recent[5]; uint8_t recent_n; /* RecentAcquiredSoulIDs: the souls of this search, oldest first */
	alignas(4) bool fam_won;       /* bHasWonAgainstFam: the first win of a new game has its own scene */
} game_t;
static_assert(sizeof(game_t) == offsetof(game_t, fam_won) + 4, "LoadRun tells older saves by their size");
extern game_t G;
extern bool mod_free;           /* test menu: cards need no intoxication */

uint32_t rng(void);
int rnd(int n);
float frand(void);
void rng_seed(uint32_t s);

void game_new(int difficulty);
void game_new_challenge(void);
int fam_table_level(void);         /* the LEVEL whose animations, lines and Deceptions Femme uses */
bool challenge_can_skip(int n);
void challenge_skip(int n);        /* @AdvanceChallengeRounds 5 / 10 */
bool final_win_next(void);         /* a win now would clear the game (AdvanceCondition of LEVEL 4 / 5) */
void round_start(void);
void deal_bottles(void);
int reroll_cost(void);
bool reroll(void);
void bonus_parts(int *base, int *special, int *same); /* what the Challenge Bonus is made of */
void bonus_preview(void);           /* fills last_bonus and last_coin for the bottles on the tray */
int lock_in(void);
int start_hand(void), level_max_alc(void), level_lives(void); int level_stat(int lv, int k); /* bare level table: 0 limit, 1 starting tricks, 2 hand, 3 lives */   /* the level screen's stats */
void shuffle_glasses(void);
int fam_pick(int ex1, int ex2);
int glass_gain(int who, int g);
void drink_glass(int who, int g, bool halve);
int result(void);
int victory_coins(bool *overkill);
void add_coins(int n);
int gained(int n);
int spent(int n);
int apply_xp(void);
int xp_to_next(void);
int xp_span(void);
/* Femme's animation for a moment of the match, chosen like CT_MovieSource_Fam_V3 (game level x her intoxication) */
enum { FA_IDLE, FA_DRINK_WEAK, FA_DRINK_STRONG, FA_CHEER, FA_RESULT_STRONG, FA_RESULT_WEAK, FA_SUGGEST, FA_YES,
       FA_PUKE, FA_SHUFFLE, FA_WIN };

/* cards */
int card_need(int type, int rank); /* intoxication needed right now */
int card_rank(int i);           /* effective rank 0..3 for hand card i */
int card_required(int i);
bool card_usable(int i, const char **why);
int pick_basic_card(void);
void add_card(int type, int rank, int turns);
int draw_after_cheers(int glasses);      /* how many cards must be discarded */
int discard_card(int i);                 /* coins gained */
bool card_needs_glass(int type), card_ends_hand(int type);
int check_extra_pct(int rank), twohand_halve_pct(int rank), bell_pct(int rank);
void use_cooloff(int rank), use_blessing(int rank, int glass), use_break(int rank, int glass), use_heavenhell(bool water, int glass), use_reset(int rank);
bool blessing_after_cheers(int player_abv, int fam_abv);
void remove_card(int i);
void end_turn(void);

/* Femme's Deception */
bool rule_due(void);
void rule_suggest(bool first);
int rule_change_cost(void);
bool rule_change(void);
void rule_accept(void);
void rules_clear(void);

/* souls / search */
void search_begin(bool win);
bool soul_available(int s);
int soul_cost(int s);
bool souls_is_key(int s);
bool soul_acquire(int s, int spot);
int special_drinks_unlocked(void);
int card_known(int c);         /* its rank now, or -1: the card does not exist for you yet */
int hand_limit_calc(void);
void soul_bonus(int *mx, int *fr, int *hd); /* what the souls owned add: limit, cards at the start, hand size */
bool level_can_advance(void);
void level_advance(void);
void level_won(void);
/* generated by tools/gen_souls.py from DA_Soul_* */
typedef struct {
	const char *name, *speech, *accept, *text;
	uint8_t cat, cost, weight, series; int8_t req; uint8_t min_level, only_level, wins, specials, tip, on, guaranteed, spot;
	int8_t unlock; uint16_t rmask; uint8_t rank_to, key;
	int8_t p_max, p_free, p_hand;
	int8_t n_cg, n_free, n_max, n_req, n_draw; uint16_t n_draw_mask; int8_t n_boost; uint8_t ice, icon;
} soul_t;
#define SOUL_COUNT 54
extern const soul_t souls[SOUL_COUNT];
enum { SOUL_UNIQUE, SOUL_COMMON, SOUL_SPECIAL };
enum { APPEAR_WIN, APPEAR_LOSE, APPEAR_BOTH };
extern const char *const soul_ids[SOUL_COUNT];
}
