#pragma once
#include "badges_data.hpp"
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace uya_arena {
namespace badges = ::arena::badges;

// Verified NTSC-U (SCUS_973.53) memory addresses for Level 7 (Annihilation Nation)
namespace addr {
inline constexpr uint32_t RAM_LOW           = 0x00010000u;
inline constexpr uint32_t RAM_HIGH          = 0x04000000u;

// Core hero & inventory (shared across story levels, NTSC-U)
inline constexpr uint32_t HERO              = 0x001A4BE0u;
inline constexpr uint32_t HERO_SPEED_TARGET = HERO + 0x1B0u;
inline constexpr uint32_t HERO_SPEED        = HERO + 0x1B4u;
inline constexpr uint32_t HERO_POS          = HERO + 0x80u;
inline constexpr uint32_t HERO_STATE        = HERO + 0x25C4u;
inline constexpr uint32_t HERO_STATE_TYPE   = HERO + 0x25CCu;
inline constexpr uint32_t HERO_BODY_PTR     = HERO + 0x25C0u;
inline constexpr uint32_t HERO_HEALTH       = HERO + 0x2850u; // 0x001A7430
inline constexpr uint32_t HERO_MAX_HEALTH   = 0x00142668u;
inline constexpr uint32_t HELD_ITEM         = 0x001A5E08u; // 9 = wrench, 0 while switching
inline constexpr uint32_t HAND_STATE        = 0x001A5E04u;
inline constexpr uint32_t EQUIPPED_GUN      = 0x001D4C40u;

inline constexpr uint32_t PLAYER_BOLTS      = 0x00142660u;
inline constexpr uint32_t STORY_FLAGS       = 0x001426E0u;
inline constexpr uint32_t ARENA_WINS_BASE   = STORY_FLAGS + 0x8Eu; // 0x0014276E, 31 bytes (chal 0..30)
inline constexpr uint32_t ARENA_ALL_DONE    = STORY_FLAGS + 0xBCu; // 0x0014279C
inline constexpr int      ARENA_WINS_COUNT  = 31;

inline constexpr uint32_t ITEM_WEAPON_ROWS  = 0x001425C0u; // u8 per item (row index)
inline constexpr uint32_t ITEM_AMMO         = 0x001427F0u; // s32 per item
inline constexpr uint32_t ITEM_OWNED        = 0x00142CA0u; // u8 per item
inline constexpr int      ITEM_COUNT        = 0xA0;

// Level 7 (Annihilation Nation) specific
inline constexpr int      LEVEL_ANNIHILATION = 7;
inline constexpr uint32_t CHAL_TABLE         = 0x002B0D40u; // 16 bytes/entry
inline constexpr uint32_t CHAL_0_ROWS        = 0x002AFAD0u; // 10 rounds * 12 bytes
inline constexpr uint32_t ARENA_MENU_TABLE   = 0x002BC920u; // 31 entries * 36 bytes (0x24)
inline constexpr int      ARENA_MENU_COUNT   = 31;
inline constexpr uint32_t ARENA_MENU_STRIDE  = 0x24u;
inline constexpr uint32_t TEXT_TABLE_PTR     = 0x001D9A20u; // guest ptr -> TextEntry[] (16B each)
inline constexpr uint32_t ARENA_MENU_CURSOR  = 0x001DE594u; // u8
inline constexpr uint32_t ARENA_MENU_SCROLL  = 0x001DE595u; // u8
inline constexpr uint32_t GAME_MODE_CURRENT      = 0x001D6694u;
inline constexpr uint32_t PAUSE_MENU_EXIT_ACTION = 0x002EBF1Cu;
inline constexpr uint32_t ARENA_SCREEN_STATE     = 0x001D9100u; // class_message_screen: 2 = leaving
inline constexpr uint32_t ARENA_SCREEN_TIMER     = 0x001D9102u;
inline constexpr uint32_t SCREEN_FADE_LEVEL      = 0x001DED50u;
inline constexpr uint32_t HERO_PAD_PTR       = 0x001D52FCu; // guest ptr -> pad (+0x1C4 pressed)
inline constexpr int32_t  HEADER_TEXT_ID     = 0x0C44;      // "CHALLENGES"
inline constexpr int      MOD_ROW_BASE       = 4;           // rows 4..8 (>=4 bypasses unwon_title overrides)
inline constexpr uint32_t MOBY_SIZE          = 0x100u;
inline constexpr uint32_t MOBY_STATE         = 0x20u;
inline constexpr uint32_t MOBY_MODE          = 0x34u;
inline constexpr uint32_t MOBY_PVARS         = 0x68u;
inline constexpr uint32_t MOBY_OCLASS        = 0xAAu;

inline constexpr uint16_t CLASS_ARENA_CTRL   = 6616u;
inline constexpr uint16_t CLASS_TERMINAL     = 6865u;
inline constexpr uint16_t CLASS_CRATE_MIN    = 500u;
inline constexpr uint16_t CLASS_CRATE_MAX    = 540u;

// Arena controller pvar offsets & level 7 spawn tables
inline constexpr uint32_t MOBY_BASE_PTR      = 0x001DF41Cu; // u32 -> annihilation_moby_base
inline constexpr uint32_t LAST_GROUP_ID_ADDR = 0x001DF458u; // s32
inline constexpr uint32_t GROUP_MEMBERS_TBL  = 0x0021C020u; // u32[group_id] -> u16[]
inline constexpr uint32_t CTRL_PV_SPAWNERS   = 0x00u;       // s32[7] (0..5 regular cages, 6 boss hatch)
inline constexpr uint32_t CTRL_PV_GROUPS     = 0x1Cu;       // s32[7] enemy group IDs
inline constexpr uint32_t CTRL_PV_LONE_BOSS  = 0x38u;       // s32[3] (0=Scorpio, 1=Gary, 2=Helen)
inline constexpr uint32_t CTRL_PV_CHALLENGE  = 0x9Eu;
inline constexpr uint32_t CTRL_PV_ROUND      = 0x9Fu;
inline constexpr uint32_t CTRL_PV_RESULT     = 0xA8u;
inline constexpr uint32_t CTRL_PV_TRACKED_N  = 0xA9u;       // u8 count of arena_tracked_mobys (max 2 slots!)

// DamageRecord offsets (first u32 of pvars when mode & 0x20)
inline constexpr uint32_t DMGREC_HEALTH      = 0x00u; // f32
inline constexpr uint32_t DMGREC_WEAPON      = 0x17u; // u8 (0xFF = non-weapon / chained death)
inline constexpr uint32_t DMGREC_ATTACKER    = 0x18u; // u32 moby addr
} // namespace addr

// Memory abstraction so core logic is 100% unit-testable without OpenRAC
struct IMemory {
    virtual ~IMemory() = default;
    virtual bool ok(uint32_t a, uint32_t size = 4) const = 0;
    virtual uint8_t  read_u8 (uint32_t a) const = 0;
    virtual uint16_t read_u16(uint32_t a) const = 0;
    virtual uint32_t read_u32(uint32_t a) const = 0;
    virtual int32_t  read_i32(uint32_t a) const = 0;
    virtual float    read_f32(uint32_t a) const = 0;
    virtual void write_u8 (uint32_t a, uint8_t  v) = 0;
    virtual void write_u16(uint32_t a, uint16_t v) = 0;
    virtual void write_u32(uint32_t a, uint32_t v) = 0;
    virtual void write_i32(uint32_t a, int32_t  v) = 0;
    virtual void write_f32(uint32_t a, float    v) = 0;
};

// 8 RC2 modifiers + One-Hit Death (bit 8)
enum ModBit : uint16_t {
    MOD_NONE         = 0,
    MOD_ARMORED_FOES = 1u << 0, // [EXP] depends on post_hit
    MOD_GLASS_CANNON = 1u << 1, // 2x incoming damage via take_damage health delta
    MOD_LOW_AMMO     = 1u << 2, // 2x ammo use via take_ammo
    MOD_TURBO        = 1u << 3, // 1.40x speed from target (non-compounding)
    MOD_IRON_RATCHET = 1u << 4, // 0.50x incoming damage via take_damage health delta
    MOD_NANO_LEECH   = 1u << 5, // +1 HP per player kill via record_death
    MOD_HEAVY_HITTER = 1u << 6, // [EXP] depends on post_hit
    MOD_BOTTOMLESS   = 1u << 7, // 0 ammo use via take_ammo
    MOD_ONE_HIT      = 1u << 8, // 1-hit death via take_damage health delta
};

struct ModifierDef {
    ModBit bit;
    const char* key;
    const char* name;
    const char* code;
    bool is_debuff;
    bool is_buff;
    bool experimental; // true if depends on unconfirmed post_hit
    double rigor;
    badges::BadgeId badge;
    uint32_t color_rgba;
};

inline constexpr int NUM_MODIFIERS = 9; // 8 RC2 modifiers + One-Hit Death
extern const ModifierDef MODIFIER_DEFS[NUM_MODIFIERS];
inline constexpr double ONE_HIT_DEATH_MULT = 2.50;
inline constexpr double BOLT_MULT_MIN = 0.50;
inline constexpr double BOLT_MULT_MAX = 3.00;

enum class ArenaMode : uint8_t {
    Retail = 0,
    Modded = 1,
};

enum class MenuPage : uint8_t {
    Challenges = 0,
    Modifiers  = 1,
    Bet        = 2,
};

inline constexpr int NUM_NATIVE_MODIFIERS = 7;
// Indices into MODIFIER_DEFS for the 7 confirmed (non-experimental) modifiers on the native Modifiers page:
// Debuffs first (raise bolts), then Buffs (lower bolts)
inline constexpr int NATIVE_MODIFIER_INDICES[NUM_NATIVE_MODIFIERS] = {
    1, // Double Damage (Debuff x1.15)
    2, // Low Ammo      (Debuff x1.15)
    8, // One-Hit Death (Debuff x2.50)
    3, // Turbo         (Buff   x0.90)
    4, // Iron Ratchet  (Buff   x0.90)
    5, // Nano Leech    (Buff   x0.90)
    7, // Bottomless    (Buff   x0.85)
};

enum ChallengeSlot : uint8_t {
    SLOT_AMMO_KARMA       = 0,
    SLOT_MOD_ROULETTE     = 1,
    SLOT_PAY_TO_SPRAY     = 2,
    SLOT_DOUBLE_NOTHING   = 3,
    SLOT_STERNALJET_GAUNT = 4,
    NUM_SLOTS             = 5,
};

struct ChallengeDef {
    ChallengeSlot slot;
    const char* name;
    const char* subtitle;
    bool implemented;
    bool ammo_karma;
    bool mod_roulette;
    int  host_challenge; // vanilla challenge index (0 = 10-round combat challenge)
    int  base_bonus_bolts;
    double mode_mult;
};

extern const ChallengeDef CHALLENGE_DEFS[NUM_SLOTS];

// Ammo Karma depends on limited ammunition, so Bottomless Ammo is unavailable there.
inline constexpr bool modifier_allowed(ChallengeSlot slot, uint16_t bit) {
    return !(slot == SLOT_AMMO_KARMA && (bit & MOD_BOTTOMLESS) != 0);
}
inline constexpr uint16_t allowed_modifiers(ChallengeSlot slot, uint16_t mods) {
    return slot == SLOT_AMMO_KARMA ? static_cast<uint16_t>(mods & ~static_cast<uint16_t>(MOD_BOTTOMLESS)) : mods;
}
inline constexpr uint16_t toggle_modifier(ChallengeSlot slot, uint16_t mods, uint16_t bit) {
    if (slot == SLOT_MOD_ROULETTE || slot == SLOT_STERNALJET_GAUNT || !modifier_allowed(slot, bit))
        return allowed_modifiers(slot, mods);
    return allowed_modifiers(slot, static_cast<uint16_t>(mods ^ bit));
}

// 20 UYA guns (exact item IDs from OpenRAC tools.c & save_edit_rac3.rs)
inline constexpr int NUM_UYA_GUNS = 20;
extern const int UYA_GUNS[NUM_UYA_GUNS];

const char* weapon_name(int item_id);
int weapon_max_ammo_for_row(uint8_t row);
int weapon_max_ammo(const IMemory& mem, int item_id);

// Deterministic xorshift32 PRNG for MOD ROULETTE
struct Rng {
    uint32_t state = 0x55594131u;
    void seed(uint32_t s) { state = s ? s : 0x55594131u; }
    uint32_t next();
    int range(int lo, int hi);
};

// Rigor-weighted bolt multiplier & bonus calculation
double compute_rigor_multiplier(uint16_t active_mask);
int compute_bolt_bonus(const ChallengeDef& ch, uint16_t active_mask);
inline constexpr int MOD_PRIZE_BASE = 50000;
inline constexpr int32_t GAME_MAX_BOLTS = 99999999; // UYA's own player bolt limit
inline constexpr int32_t PAY_TO_SPRAY_POT = 300000;
inline constexpr int32_t PAY_TO_SPRAY_POT_CAP = 375000;
inline constexpr int32_t PAY_TO_SPRAY_WRENCH_BONUS = 2000;
inline constexpr int32_t PAY_TO_SPRAY_SCALE = 20;
int32_t rounded_prize(double value);
int32_t limited_award(int32_t current_bolts, int32_t payout);
inline constexpr uint32_t BUFF_COLOR = 0x48F076FFu;
inline constexpr uint32_t DEBUFF_COLOR = 0xFF4C3EFFu;
struct ChallengeRecord {
    uint32_t clears = 0;
    uint32_t repeats = 0; // clears at or below the best since the best was set
    double best_multiplier = 0.0;
    uint32_t best_round = 0;   // Gauntlet: highest round cleared (0..100)
    uint32_t partial_runs = 0; // Gauntlet: non-new-best partial payouts since best_round was set
};

bool has_any_debuff(uint16_t mask);
double repeat_tier(const ChallengeRecord& rec, double multiplier);
int32_t compute_tiered_payout_from_base(double base, double mult, const ChallengeRecord& rec);
void record_modded_clear(ChallengeRecord& rec, double multiplier, bool is_gauntlet = false);
void record_gauntlet_partial(ChallengeRecord& rec, int rounds_cleared);

struct ModdedWinStore {
    std::map<std::string, std::array<ChallengeRecord, NUM_SLOTS>> profiles;
    ChallengeRecord get(const std::string& profile, int slot) const;
    std::string serialize() const;
    bool deserialize(const std::string& text);
};

int compute_tiered_bonus(const ChallengeDef& ch, uint16_t active_mask, const ChallengeRecord& rec);
int32_t compute_gauntlet_tiered_payout(int rounds_cleared, double rigor_mult, const ChallengeRecord& rec, bool doubled = false);

int native_display_prize(const IMemory& mem, int row, int desired, bool challenge_mode);
void suppress_native_mod_prizes(IMemory& mem);

// Roll one confirmed (non-experimental) modifier for MOD ROULETTE
ModBit roll_roulette_modifier(Rng& rng, uint16_t exclude_mask);

// Incoming damage adjustment using ACTUAL health delta (not reported amount)
// Returns the new health value to write to HERO_HEALTH.
int32_t adjust_health_after_damage(int32_t before_hp, int32_t after_hp, uint16_t active_mask);

// Non-compounding Turbo speed computation from game's speed_target
bool compute_turbo_speed(float target, float mult, float& out_speed);

// Turbo only boosts stick-driven running (including strafing) and ordinary jumps.
// Every other state is driven by the game and must keep its own movement.
inline constexpr float TURBO_MULTIPLIER = 1.40f;
inline constexpr float TURBO_MAX_BASE_SPEED = 0.16f;
inline constexpr float TURBO_MAX_SPEED  = 0.22f; // horizontal units per frame
inline constexpr float TURBO_MAX_STEP   = 0.30f;
bool turbo_state_allowed(int32_t state, int32_t type);

struct TurboState {
    bool applied = false;
    float base_target = 0.0f;
    float written = 0.0f;
    bool have_pos = false;
    float x = 0.0f, y = 0.0f;
    int32_t prev_state = -1;

    void restore(IMemory& mem);
    // Returns true when Turbo boosted this frame.
    bool update(IMemory& mem, bool enabled);
};

// Ammo Karma kill handler
// Tune Ammo Karma scarcity here.
inline constexpr int KARMA_START_AMMO_PERCENT = 25;
inline constexpr int KARMA_KILL_REFILL_PERCENT = 10;
inline constexpr int KARMA_MIN_KILL_REFILL = 1;
inline constexpr int KARMA_MAX_AMMO_PERCENT = 50;
int karma_start_ammo(int max_ammo);
int karma_kill_refill(int max_ammo);
int karma_ammo_cap(int max_ammo);

struct AmmoKarmaResult {
    bool valid_kill = false;
    uint8_t killer_weapon = 0xFF;
    int guns_refilled = 0;
    int refilled_gun = -1;
    int refilled_amount = 0;
};

struct AmmoKarmaState {
    bool active = false;
    std::array<int32_t, addr::ITEM_COUNT> allowed_ammo{};
    int total_kills = 0;
    int total_refills = 0;
    uint8_t last_killer_weapon = 0xFF;
    std::array<int32_t, addr::ITEM_COUNT> saved_ammo{};
    std::array<bool, addr::ITEM_COUNT> saved_guns{};
    IMemory* bound_mem = nullptr;
    Rng rng;

    void begin(IMemory& mem);
    void end();
    void note_ammo_spent(int item_id, int32_t new_ammo);
    // Clamps any unauthorized ammo increase (e.g. vendor "Max out Ammo" direct memory write)
    int enforce_ammo_ceiling(IMemory& mem);
    // Processes a record_death event: refills one random owned gun EXCEPT killer_weapon
    AmmoKarmaResult on_record_death(IMemory& mem, uint32_t moby_addr);
    // Direct helper when killer_weapon is already extracted (for unit tests / diagnostics)
    AmmoKarmaResult apply_kill_refill(IMemory& mem, uint8_t killer_weapon);
};

// Save-safe win count guard (restores story_flags[0x8E..0xAC] and [0xBC] if raised during a modded run)
struct WinCountGuard {
    bool active = false;
    std::array<uint8_t, addr::ARENA_WINS_COUNT> saved_wins{};
    uint8_t saved_all_done = 0;
    int restores = 0;

    void snapshot(const IMemory& mem);
    bool enforce(IMemory& mem);
    void clear();
};

// Round-record backup & restore for vanilla challenge slot 0 (10 rounds * 12 bytes = 120 bytes)

// --- Slot 3: PAY TO SPRAY ---
inline constexpr uint8_t WRENCH_ITEM_ID = 9u;

struct PayToSprayState {
    bool active = false;
    bool standard_25 = false;
    int32_t pot = 0;
    int32_t start_pot = PAY_TO_SPRAY_POT;
    int32_t shots_fired = 0;
    int32_t bolts_spent = 0;
    int32_t wrench_kills = 0;
    int32_t bolts_earned = 0;

    static int32_t per_shot_cost(int32_t max_ammo);
    static int32_t standard_shot_cost(uint8_t weapon_id, int32_t max_ammo);
    void begin_standard(int32_t initial_pot = PAY_TO_SPRAY_POT);
    void begin(int32_t initial_pot = PAY_TO_SPRAY_POT);
    void end();
    int32_t on_gun_shot(uint8_t weapon_id, int32_t max_ammo);
    int32_t on_kill(uint8_t weapon_id);
    int32_t final_payout(double rigor_mult, double tier = 1.0) const;
    int32_t final_payout_tiered(double rigor_mult, const ChallengeRecord& rec) const;
};

// Temporary native HUD feedback for the Pay to Spray pot.
struct PayToSprayHud {
    static constexpr int DURATION_FRAMES = 90;
    static constexpr uint32_t GOLD   = 0x8075D5FFu;
    static constexpr uint32_t RED    = 0x803030FFu;
    static constexpr uint32_t GREEN  = 0x8060FF80u;
    static constexpr uint32_t ORANGE = 0x8020A0FFu;

    int32_t spent = 0;
    int32_t gained = 0;
    int spent_frames = 0;
    int gained_frames = 0;
    bool max_reached = false;

    void clear() { *this = PayToSprayHud{}; }
    void spend(int32_t n) {
        if (n <= 0) return;
        if (spent_frames <= 0) spent = 0;
        spent = static_cast<int32_t>(std::min<int64_t>(1000000000, static_cast<int64_t>(spent) + n));
        spent_frames = DURATION_FRAMES;
    }
    void gain(int32_t n, int32_t pot) {
        if (gained_frames <= 0) gained = 0;
        if (n > 0) gained = static_cast<int32_t>(std::min<int64_t>(1000000000, static_cast<int64_t>(gained) + n));
        max_reached = pot >= PAY_TO_SPRAY_POT_CAP;
        gained_frames = DURATION_FRAMES;
    }
    void tick() {
        if (spent_frames > 0 && --spent_frames == 0) spent = 0;
        if (gained_frames > 0 && --gained_frames == 0) { gained = 0; max_reached = false; }
    }
    static bool low(int32_t pot, int32_t start) {
        return static_cast<int64_t>(std::max<int32_t>(0, pot)) * 4 < std::max<int32_t>(0, start);
    }
    static std::string pot_text(int32_t pot);
    std::string spent_text() const;
    std::string second_text(int32_t pot, int32_t start) const;
    uint32_t second_color(int32_t pot, int32_t start) const;
};

// --- Slot 4: DOUBLE OR NOTHING ---
inline constexpr int WAGER_PCT_TIERS[3] = { 10, 25, 50 };
inline constexpr int32_t DON_BET_WINNINGS_CAP = 650000;

struct DoubleOrNothingState {
    int tier_idx = 0; // 0 = 10%, 1 = 25%, 2 = 50%
    bool run_active = false;
    bool wager_deducted = false;
    bool wager_settled = false;
    int32_t wager_amount = 0;

    int wager_pct() const { return WAGER_PCT_TIERS[tier_idx % 3]; }
    void cycle_tier() { tier_idx = (tier_idx + 1) % 3; }
    static bool is_wager_win_capped(int32_t wager, double rigor_mult);
    int32_t preview_wager(int32_t current_bolts) const;
    int32_t lock_wager(int32_t current_bolts);
    int32_t settle_win(int32_t base_prize, double rigor_mult);
    int32_t settle_loss(); // returns lost wager amount (0 if already settled)
    void reset_run();
};

int32_t wager_for_tier(int tier, int32_t current_bolts);
int menu_page_rows(MenuPage page, ChallengeSlot selected, int32_t current_bolts, int gauntlet_resume_round = 0);

// --- Slot 5: STERNALJET GAUNTLET (100-round procedural finale) ---
inline constexpr int GAUNTLET_TOTAL_ROUNDS = 100;
inline constexpr int STANDARD_TOTAL_ROUNDS = 25;
inline constexpr int GAUNTLET_ROULETTE_START = 51; // 1-based round where Mod Roulette turns on

enum class SpecialRound : uint8_t {
    Normal = 0,
    Breather = 1,
    BossScorpio = 2,
    BossTwins = 3,
    BossTwinsPhase2 = 4, // Round 50: Gary & Helen -> Scorpio phase 2 on first twin death
    BossBoth = 5,        // Round 100: Scorpio + Gary & Helen together
    AmmoKarma = 6,       // Rounds 15, 35, 65, 85
    PayToSpray = 7,      // Rounds 25, 45, 68, 88 (shifted off boss rounds 70/90)
    WrenchOnly = 8,      // Rounds 38, 78 (shifted off boss rounds 40/80)
    Checkpoint = 9,      // Round 75: Double or Nothing checkpoint (R1=Bet Pot, L1=Cash Out)
    Dodge = 10,          // Round 76: No firing allowed, survive timer
    Flood = 11,          // Arena Floor Flood: opens ALL 6 regular spawn cages simultaneously
};

// Verified Annihilation Nation (Level 7) arena enemy pool caps & per-cage pvar limits
inline constexpr int POOL_TRAIL       = 4;  // enemies[2] -> Group 2  (class 6590)
inline constexpr int POOL_BEAM        = 10; // enemies[3] -> Group 3  (class 6589)
inline constexpr int POOL_NINJA       = 9;  // enemies[4] -> Group 1  (class 5993)
inline constexpr int POOL_GLADIATOR   = 8;  // enemies[5] -> Group 17 (class 6494; types 3..5 share group 17)
inline constexpr int POOL_HOVER       = 24; // enemies[8] -> Group 7  (class 6610)
inline constexpr int CAGE_MAX_GROUND  = 4;  // EnemySpawnerReleaseEnemySpawnerVars::group[4]
inline constexpr int CAGE_MAX_HOVER   = 4;  // EnemySpawnerReleaseEnemySpawnerVars::special[4]
inline constexpr int REGULAR_CAGES    = 6;

struct CageLoad {
    std::array<uint8_t, 7> counts{}; // 0=Trail, 1=Beam, 2=Ninja, 3..5=Gladiator, 6=Hover
};

struct GauntletRound {
    int round_1based = 1;
    SpecialRound kind = SpecialRound::Normal;
    const char* banner = "";
    const char* theme_name = "";
    std::array<uint8_t, 12> enemies{};
    std::array<uint8_t, 12> obstacles{};
};

const char* special_round_name(SpecialRound kind);
std::array<CageLoad, REGULAR_CAGES> distribute_all_six_cages(const std::array<uint8_t, 12>& enemies);

inline constexpr const char* MOD_VERSION_TAG = "1.0.1";
inline constexpr int RESUME_FORMAT_VERSION = 2;
inline constexpr int PENDING_BET_FORMAT_VERSION = 1;
inline constexpr int GAUNTLET_RESUME_LIMIT = 2;

struct GauntletResumeData {
    bool valid = false;
    int round_1based = 1;
    int max_round_reached = 1;
    uint16_t roulette_mods = MOD_NONE;
    bool r75_bet_all = false;
    uint32_t rng_state = 0x57E21E71u;
    uint32_t gauntlet_seed = 0x57E21E71u;
    int resumes_used = 0;
    bool in_progress = false;
    double cleared_mult_sum = 0.0;
    int cleared_mult_count = 0;
    int format_version = RESUME_FORMAT_VERSION;
    std::string mod_version = MOD_VERSION_TAG;
};

enum class ResumeLoadStatus { Missing = 0, Ok = 1, BadFormat = 2, Corrupt = 3 };

std::string serialize_gauntlet_resume(const GauntletResumeData& d);
ResumeLoadStatus deserialize_gauntlet_resume(const std::string& text, GauntletResumeData& out);
int gauntlet_resumes_left(int resumes_used);
// Completed records and pending bets are separate and survive this check.
inline bool gauntlet_resume_version_compatible(const GauntletResumeData& d) {
    return d.mod_version == MOD_VERSION_TAG || d.mod_version == "1.0.0"; // 1.0.1 leaves the Gauntlet unchanged.
}
// Arena challenge controller states: 2-3 intro, 4 round setup, 5 spawning, 6 combat until the
// wave is dead, 7 round cleared (next round or win). The challenge ends in state 8 (death, quit,
// broken rule, or final win) and returns to 1. State 6 is normal combat, not an ending.
bool arena_controller_in_fight(uint8_t ctrl_state);
// The controller ends a challenge in state 8. Its result byte is 4 while running, 0 on a win,
// and 1-3 for a failed rule. Death leaves the result at 0 but the controller is already back at 1
// by the time the run is seen to end, so a win is state 8 with result 0.
bool arena_challenge_won(uint8_t ctrl_state, uint8_t result);
double gauntlet_average_multiplier(double cleared_mult_sum, int cleared_mult_count);

struct PendingBetRecord {
    bool valid = false;
    int32_t amount = 0;
    int64_t timestamp = 0;
    std::string profile;
    int format_version = PENDING_BET_FORMAT_VERSION;
    std::string mod_version = MOD_VERSION_TAG;
};

std::string serialize_pending_bet(const PendingBetRecord& d);
ResumeLoadStatus deserialize_pending_bet(const std::string& text, PendingBetRecord& out);
int32_t bolts_after_pending_bet_loss(int32_t current_bolts, int32_t bet_amount);

std::string format_native_hud_readout(uint16_t active_mods, double mult, bool is_pay_to_spray,
                                      int32_t pot, bool roulette_splash, uint16_t roulette_mods);
enum class ResultBet { None, Doubled, WagerWon, Lost };
// Uses the record from BEFORE this run was recorded.
std::string format_payout_reason(ChallengeSlot slot, int32_t base_prize, double mult,
                                 const ChallengeRecord& previous, int rounds_cleared = GAUNTLET_TOTAL_ROUNDS,
                                 ResultBet bet = ResultBet::None, bool wallet_capped = false);
std::string format_clear_results(int32_t base_prize, double mult, int32_t final_payout,
                                 bool average_mult = false, int resumes_used = -1,
                                 const std::string& reason = std::string());
std::string format_don_risk_line(int32_t risk, int32_t max_win);

GauntletRound generate_gauntlet_round(int round_1based, Rng& rng);
std::vector<GauntletRound> generate_gauntlet_100(uint32_t seed);
uint16_t roll_gauntlet_roulette_mods(Rng& rng, uint16_t player_mods);
int32_t compute_gauntlet_payout(int rounds_cleared, double rigor_mult);

inline constexpr bool is_standard_challenge(ChallengeSlot slot) {
    return slot >= SLOT_AMMO_KARMA && slot < SLOT_STERNALJET_GAUNT && CHALLENGE_DEFS[slot].implemented;
}
std::vector<GauntletRound> generate_standard_25();

struct RoundPatchGuard {
    bool patched = false;
    bool chal0_hdr_patched = false;
    std::array<uint8_t, 120> vanilla_bytes{};
    std::array<uint8_t, 16> vanilla_chal0_hdr{};

    void apply_ammo_karma_waves(IMemory& mem);
    bool apply_standard_25(IMemory& mem, uint32_t guest_buf);
    bool apply_gauntlet_100(IMemory& mem, uint32_t gauntlet_guest_buf, const std::vector<GauntletRound>& rounds);
    void restore(IMemory& mem);
};

// Native UYA Challenges menu patcher: rewrites arena_challenge_menu_table[4..8] and
// text_table pointers into a mod guest_block so modded challenges appear as real UYA rows.
struct NativeMenuPatcher {
    static constexpr int kMaxRows   = NUM_NATIVE_MODIFIERS + 1; // START + 7 modifiers (rows 4..11)
    static constexpr int kTextSlots = 1 + kMaxRows * 2;     // header + 7 titles + 7 descriptions
    struct SavedText {
        uint32_t entry_addr = 0;
        uint32_t orig_str_ptr = 0;
        int32_t  key = 0;
    };

    bool snapshotted = false;
    bool patched = false;
    uint32_t guest_buf = 0;
    bool challenge_mode = false;
    std::array<ChallengeRecord, NUM_SLOTS> records{};
    std::array<uint8_t, addr::ARENA_MENU_COUNT * addr::ARENA_MENU_STRIDE> vanilla_table{};
    std::array<SavedText, kTextSlots> saved_texts{};
    SavedText result_extra_text{}; // text ID 0x12B3 (arena_result_draw extra line)
    int found_texts = 0;

    bool init_snapshot(const IMemory& mem, uint32_t guest_block_addr);
    MenuPage current_page = MenuPage::Challenges;
    static constexpr uint32_t title_offset(int s) { return s < 7 ? 0x040u + static_cast<uint32_t>(s) * 0x40u : 0xD00u; }
    static constexpr uint32_t desc_offset(int s) { return s < 7 ? 0x200u + static_cast<uint32_t>(s) * 0x100u : 0xE00u; }
    ChallengeSlot page_challenge = SLOT_AMMO_KARMA;
    int32_t page_bolts = 0;
    int gauntlet_resume_round = 0;
    int gauntlet_resumes_used = 0;
    bool apply_modded(IMemory& mem, uint16_t player_mods, MenuPage page = MenuPage::Challenges, ChallengeSlot selected_chal = SLOT_AMMO_KARMA, int wager_pct = 10, int32_t current_bolts = 0);
    void update_modded_prizes(IMemory& mem, uint16_t player_mods);
    void restore_retail(IMemory& mem);
    // Syncs terminal pvars open/done masks while menu is open (state 4).
    bool sync_open_menu_masks(IMemory& mem, uint32_t term_moby, bool modded, MenuPage page = MenuPage::Challenges);
    void trigger_native_refresh(IMemory& mem);
    void reset();
};

} // namespace uya_arena
