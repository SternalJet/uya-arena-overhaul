#include "uya_core.hpp"
#include <algorithm>
#include <cfenv>
#include <cmath>
#include <iomanip>
#include <limits>
#include <sstream>

namespace uya_arena {

const ModifierDef MODIFIER_DEFS[NUM_MODIFIERS] = {
    { MOD_ARMORED_FOES, "armored_foes", "Armored Foes [EXP]", "AF", true,  false, true,  1.35, badges::BADGE_ARMORED_FOES, DEBUFF_COLOR },
    { MOD_GLASS_CANNON, "glass_cannon", "Double Damage",      "GC", true,  false, false, 1.15, badges::BADGE_GLASS_CANNON, DEBUFF_COLOR },
    { MOD_LOW_AMMO,     "low_ammo",     "Low Ammo (2x Use)",  "LA", true,  false, false, 1.15, badges::BADGE_LOW_AMMO,     DEBUFF_COLOR },
    { MOD_TURBO,        "turbo",        "Turbo (1.4x Speed)", "TB", false, true,  false, 0.90, badges::BADGE_TURBO,        BUFF_COLOR },
    { MOD_IRON_RATCHET, "iron_ratchet", "Iron Ratchet (0.5x)","IR", false, true,  false, 0.90, badges::BADGE_IRON_RATCHET, BUFF_COLOR },
    { MOD_NANO_LEECH,   "nano_leech",   "Nano Leech (+1 HP)", "NL", false, true,  false, 0.90, badges::BADGE_NANO_LEECH,   BUFF_COLOR },
    { MOD_HEAVY_HITTER, "heavy_hitter", "Heavy Hitter [EXP]", "HH", false, true,  true,  0.85, badges::BADGE_HEAVY_HITTER, BUFF_COLOR },
    { MOD_BOTTOMLESS,   "bottomless",   "Bottomless Ammo",    "BL", false, true,  false, 0.85, badges::BADGE_BOTTOMLESS,   BUFF_COLOR },
    { MOD_ONE_HIT,      "one_hit",      "One-Hit Death",      "OH", true,  false, false, ONE_HIT_DEATH_MULT, badges::BADGE_GLASS_CANNON, DEBUFF_COLOR },
};

const ChallengeDef CHALLENGE_DEFS[NUM_SLOTS] = {
    { SLOT_AMMO_KARMA,       "AMMO KARMA",          "25 rounds; kills refill one OTHER gun; no pickups", true, true,  false, 0, 150000, 1.00 },
    { SLOT_MOD_ROULETTE,     "MOD ROULETTE",        "25 rounds; random modifier every round",             true, false, true,  0, 200000, 1.00 },
    { SLOT_PAY_TO_SPRAY,     "PAY TO SPRAY",        "25 rounds; shots drain pot; wrench kills refill it", true, false, false, 0, PAY_TO_SPRAY_POT, 1.00 },
    { SLOT_DOUBLE_NOTHING,   "DOUBLE OR NOTHING",   "25 rounds; wager bolts; win 2x or lose it all",      true, false, false, 0, 175000, 1.00 },
    { SLOT_STERNALJET_GAUNT, "STERNALJET GAUNTLET", "100 procedural rounds; Roulette turns on at R51",    true, false, false, 0, 1000000, 1.00 },
};

const int UYA_GUNS[NUM_UYA_GUNS] = {
    39, 119, 47, 127, 55, 135, 71, 87, 111, 63,
    103, 79, 95, 143, 151, 21, 17, 22, 19, 16
};

const char* weapon_name(int item_id) {
    switch (item_id) {
        case 9:   return "OmniWrench";
        case 16:  return "Plasma Coil";
        case 17:  return "Lava Gun";
        case 19:  return "Bouncer";
        case 21:  return "Miniturret Glove";
        case 22:  return "Shield Charger";
        case 39:  return "Shock Blaster";
        case 47:  return "N60 Storm";
        case 55:  return "Infector";
        case 63:  return "Annihilator";
        case 71:  return "Spitting Hydra";
        case 79:  return "Disc Blade Gun";
        case 87:  return "Agents of Doom";
        case 95:  return "Rift Inducer";
        case 103: return "Holo Shield Glove";
        case 111: return "Flux Rifle";
        case 119: return "Nitro Launcher";
        case 127: return "Plasma Whip";
        case 135: return "Suck Cannon";
        case 143: return "Qwack-O-Ray";
        case 151: return "RY3NO";
        default:  return "Weapon";
    }
}

// Exact V1..V8 max ammo per weapon row (from OpenRAC save_edit_rac3.rs)
int weapon_max_ammo_for_row(uint8_t row) {
    switch (row) {
        // Shock Blaster (39..46)
        case 39: return 30; case 40: return 35; case 41: case 42: return 40;
        case 43: case 44: return 50; case 45: return 55; case 46: return 60;
        // Nitro Launcher (119..126)
        case 119: case 120: return 8; case 121: case 122: return 10;
        case 123: case 124: return 12; case 125: return 14; case 126: return 16;
        // N60 Storm (47..54)
        case 47: return 150; case 48: return 175; case 49: return 200; case 50: return 225;
        case 51: case 52: return 300; case 53: return 350; case 54: return 400;
        // Plasma Whip (127..134)
        case 127: return 25; case 128: return 30; case 129: return 35; case 130: return 40;
        case 131: case 132: return 50; case 133: return 55; case 134: return 60;
        // Infector (55..62)
        case 55: case 56: return 15; case 57: case 58: return 18;
        case 59: case 60: return 20; case 61: return 25; case 62: return 30;
        // Spitting Hydra (71..78)
        case 71: case 72: case 73: case 74: case 75: case 76: return 15;
        case 77: return 18; case 78: return 20;
        // Agents of Doom (87..94)
        case 87: case 88: return 6; case 89: case 90: case 91: case 92: return 8;
        case 93: return 10; case 94: return 12;
        // Flux Rifle (111..118)
        case 111: return 10; case 112: case 113: case 114: return 12;
        case 115: case 116: return 15; case 117: return 18; case 118: return 20;
        // Annihilator (63..70)
        case 63: case 64: return 20; case 65: case 66: return 22;
        case 67: case 68: return 25; case 69: return 28; case 70: return 30;
        // Holo Shield Glove (103..110)
        case 103: case 104: return 8; case 105: case 106: return 10;
        case 107: case 108: case 109: return 12; case 110: return 14;
        // Disc Blade Gun (79..86)
        case 79: case 80: case 81: case 82: case 83: case 84: return 25;
        case 85: return 28; case 86: return 30;
        // Rift Inducer (95..102)
        case 95: case 96: return 8; case 97: case 98: return 10;
        case 99: case 100: return 12; case 101: return 14; case 102: return 16;
        // RY3NO (151..155)
        case 151: return 25; case 152: return 30; case 153: return 35;
        case 154: return 40; case 155: return 50;
        // Miniturret Glove (21, 162, 168..173)
        case 21: case 162: return 10; case 168: case 169: case 170: case 171: return 12;
        case 172: return 14; case 173: return 16;
        // Lava Gun (17, 161, 174..179)
        case 17: case 161: return 150; case 174: case 175: return 175;
        case 176: case 177: return 200; case 178: return 250; case 179: return 300;
        // Shield Charger (22, 167, 192..197)
        case 22: case 167: case 192: return 3; case 193: case 194: case 195: return 4;
        case 196: case 197: return 5;
        // Bouncer (19, 166, 180..185)
        case 19: case 166: return 10; case 180: case 181: case 182: case 183: return 12;
        case 184: return 14; case 185: return 16;
        // Plasma Coil (16, 160, 186..191)
        case 16: case 160: return 15; case 186: case 187: return 18;
        case 188: case 189: return 20; case 190: return 22; case 191: return 25;
        default: return 0; // Suck Cannon, Qwack-O-Ray, OmniWrench, gadgets
    }
}

int weapon_max_ammo(const IMemory& mem, int item_id) {
    if (item_id < 0 || item_id >= addr::ITEM_COUNT) return 0;
    uint8_t row = mem.read_u8(addr::ITEM_WEAPON_ROWS + static_cast<uint32_t>(item_id));
    int m = weapon_max_ammo_for_row(row);
    if (m > 0) return m;
    // Fallback to V1 row if row byte wasn't initialized
    return weapon_max_ammo_for_row(static_cast<uint8_t>(item_id));
}

uint32_t Rng::next() {
    uint32_t x = state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    state = x;
    return x;
}

int Rng::range(int lo, int hi) {
    if (hi <= lo) return lo;
    return lo + static_cast<int>(next() % static_cast<uint32_t>(hi - lo + 1));
}

bool has_any_debuff(uint16_t mask) {
    for (int i = 0; i < NUM_MODIFIERS; ++i) {
        if (MODIFIER_DEFS[i].is_debuff && (mask & MODIFIER_DEFS[i].bit) != 0) return true;
    }
    return false;
}

double compute_rigor_multiplier(uint16_t active_mask) {
    double m = 1.0;
    for (int i = 0; i < NUM_MODIFIERS; ++i) {
        if ((active_mask & MODIFIER_DEFS[i].bit) != 0) {
            m *= MODIFIER_DEFS[i].rigor;
        }
    }
    m = std::clamp(m, BOLT_MULT_MIN, BOLT_MULT_MAX);
    if (active_mask != 0 && std::fegetround() == FE_TOWARDZERO) {
        // Restore the decimal multiplier lost by the game's round-toward-zero mode.
        volatile double scaled = m * 10000000000.0;
        volatile double biased = scaled + 0.5;
        double nearest = std::floor(biased);
        volatile double up_num = nearest + 0.0001;
        m = up_num / 10000000000.0;
        m = std::clamp(m, BOLT_MULT_MIN, BOLT_MULT_MAX);
    }
    return m;
}

int32_t rounded_prize(double value) {
    if (!(value > 0.0)) return 0;
    if (value >= static_cast<double>(GAME_MAX_BOLTS)) return GAME_MAX_BOLTS;
    // The game thread rounds toward zero (PS2 behavior). Compensate for the tiny binary
    // error so exact halves, such as 375,000 x 1.15 = 431,250, round to 431,300 as in tests.
    volatile double units = value / 100.0;
    volatile double compensated = units + std::max(1e-9, units * 1e-12);
    double rounded = std::round(compensated) * 100.0;
    return static_cast<int32_t>(std::min(rounded, static_cast<double>(GAME_MAX_BOLTS)));
}

int32_t limited_award(int32_t current_bolts, int32_t payout) {
    int64_t current = std::max<int32_t>(0, current_bolts);
    int64_t room = std::max<int64_t>(0, static_cast<int64_t>(GAME_MAX_BOLTS) - current);
    return static_cast<int32_t>(std::clamp<int64_t>(payout, 0, room));
}

int compute_bolt_bonus(const ChallengeDef& ch, uint16_t active_mask) {
    if (!ch.implemented || ch.base_bonus_bolts <= 0) return 0;
    active_mask = allowed_modifiers(ch.slot, active_mask);
    return rounded_prize(static_cast<double>(ch.base_bonus_bolts) * ch.mode_mult * compute_rigor_multiplier(active_mask));
}

double repeat_tier(const ChallengeRecord& rec, double multiplier) {
    if (rec.clears == 0) return 1.0;
    if (multiplier > rec.best_multiplier + 1e-9) return 1.0;
    return rec.repeats == 0 ? 0.33 : 0.10;
}

int32_t compute_tiered_payout_from_base(double base, double mult, const ChallengeRecord& rec) {
    if (!(base > 0.0) || !(mult > 0.0)) return 0;
    if (rec.clears == 0) {
        return rounded_prize(base * mult);
    }
    // E1: A clear at a new best multiplier pays only the difference over the payout at the old best.
    if (mult > rec.best_multiplier + 1e-9) {
        int32_t at_new = rounded_prize(base * mult);
        int32_t at_old = rounded_prize(base * rec.best_multiplier);
        return std::max<int32_t>(0, at_new - at_old);
    }
    double decay = rec.repeats == 0 ? 0.33 : 0.10;
    return rounded_prize(base * mult * decay);
}

void record_modded_clear(ChallengeRecord& rec, double multiplier, bool is_gauntlet) {
    if (rec.clears < std::numeric_limits<uint32_t>::max()) ++rec.clears;
    if (rec.clears == 1 || multiplier > rec.best_multiplier + 1e-9) {
        rec.best_multiplier = multiplier;
        rec.repeats = 0;
    } else if (rec.repeats < std::numeric_limits<uint32_t>::max()) {
        ++rec.repeats;
    }
    if (is_gauntlet) {
        rec.best_round = static_cast<uint32_t>(GAUNTLET_TOTAL_ROUNDS);
        rec.partial_runs = 0;
    }
}

void record_gauntlet_partial(ChallengeRecord& rec, int rounds_cleared) {
    int cleared = std::clamp(rounds_cleared, 0, GAUNTLET_TOTAL_ROUNDS);
    if (cleared <= 0) return;
    if (static_cast<uint32_t>(cleared) > rec.best_round) {
        rec.best_round = static_cast<uint32_t>(cleared);
        rec.partial_runs = 0;
    } else if (rec.partial_runs < std::numeric_limits<uint32_t>::max()) {
        ++rec.partial_runs;
    }
}

ChallengeRecord ModdedWinStore::get(const std::string& profile, int slot) const {
    auto it = profiles.find(profile);
    if (it == profiles.end() || slot < 0 || slot >= NUM_SLOTS) return {};
    return it->second[static_cast<size_t>(slot)];
}

std::string ModdedWinStore::serialize() const {
    std::ostringstream out;
    out << "UYA_ARENA_WINS 2\n" << std::setprecision(17);
    for (const auto& p : profiles) {
        for (int s = 0; s < NUM_SLOTS; ++s) {
            const auto& r = p.second[static_cast<size_t>(s)];
            out << p.first << ' ' << s << ' ' << r.clears << ' ' << r.repeats << ' '
                << r.best_multiplier << ' ' << r.best_round << ' ' << r.partial_runs << '\n';
        }
    }
    return out.str();
}

bool ModdedWinStore::deserialize(const std::string& text) {
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line)) return false;
    if (!line.empty() && line.back() == '\r') line.pop_back();
    int version = 0;
    if (line == "UYA_ARENA_WINS 1") version = 1;
    else if (line == "UYA_ARENA_WINS 2") version = 2;
    else return false;
    ModdedWinStore parsed;
    while (std::getline(in, line)) {
        if (line.empty() || line == "\r") continue;
        std::istringstream ls(line);
        std::string profile, extra;
        int slot = -1;
        long long clears = -1, repeats = -1;
        double best = -1;
        long long best_round = 0, partial_runs = 0;
        if (version == 1) {
            if (!(ls >> profile >> slot >> clears >> repeats >> best) || (ls >> extra)) return false;
        } else {
            if (!(ls >> profile >> slot >> clears >> repeats >> best >> best_round >> partial_runs) || (ls >> extra)) return false;
        }
        bool valid = profile == "unsaved";
        if (profile.size() > 4 && profile.size() <= 12 && profile.compare(0, 4, "slot") == 0) {
            valid = true;
            for (size_t i = 4; i < profile.size(); ++i)
                if (profile[i] < '0' || profile[i] > '9') valid = false;
        }
        if (!valid || slot < 0 || slot >= NUM_SLOTS || clears < 0 || repeats < 0 ||
            clears > std::numeric_limits<uint32_t>::max() || repeats > clears ||
            !std::isfinite(best) || best < 0 || best > 4.0 ||
            best_round < 0 || best_round > GAUNTLET_TOTAL_ROUNDS ||
            partial_runs < 0 || partial_runs > std::numeric_limits<uint32_t>::max()) return false;
        auto& r = parsed.profiles[profile][static_cast<size_t>(slot)];
        r.clears = static_cast<uint32_t>(clears);
        r.repeats = static_cast<uint32_t>(repeats);
        r.best_multiplier = best;
        r.best_round = static_cast<uint32_t>(best_round);
        r.partial_runs = static_cast<uint32_t>(partial_runs);
    }
    profiles.swap(parsed.profiles);
    return true;
}

int compute_tiered_bonus(const ChallengeDef& ch, uint16_t active_mask, const ChallengeRecord& rec) {
    if (!ch.implemented || ch.base_bonus_bolts <= 0) return 0;
    active_mask = allowed_modifiers(ch.slot, active_mask);
    double m = compute_rigor_multiplier(active_mask);
    return compute_tiered_payout_from_base(static_cast<double>(ch.base_bonus_bolts) * ch.mode_mult, m, rec);
}

// The native menu reduces prizes after previous wins and multiplies them in Challenge Mode.
// Compensate the displayed value; the actual modded reward is paid once through bolts().
int native_display_prize(const IMemory& mem, int row, int desired, bool challenge_mode) {
    if (desired <= 0) return 0;
    int wins = mem.read_u8(addr::ARENA_WINS_BASE + static_cast<uint32_t>(row));
    double scale = wins >= 2 ? 0.1 : wins == 1 ? 0.33 : 1.0;
    if (challenge_mode) scale *= 10.0;
    desired = std::min(desired, GAME_MAX_BOLTS);
    return static_cast<int>(std::min<long long>(std::llround(static_cast<double>(desired) / scale), 2147483647LL));
}

void suppress_native_mod_prizes(IMemory& mem) {
    for (int s = 0; s < NUM_SLOTS; ++s) {
        uint32_t row = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(addr::MOD_ROW_BASE + s) * addr::ARENA_MENU_STRIDE;
        mem.write_i32(row + 0x08u, 0);
    }
}

ModBit roll_roulette_modifier(Rng& rng, uint16_t exclude_mask) {
    // Always roll a confirmed debuff so Mod Roulette never hands out a buff-only round.
    static constexpr ModBit kDebuffs[] = {
        MOD_GLASS_CANNON,
        MOD_LOW_AMMO,
        MOD_ONE_HIT,
    };
    ModBit candidates[3];
    int count = 0;
    for (ModBit b : kDebuffs) {
        if ((exclude_mask & b) == 0) candidates[count++] = b;
    }
    if (count == 0) return MOD_GLASS_CANNON;
    return candidates[rng.range(0, count - 1)];
}

int32_t adjust_health_after_damage(int32_t before_hp, int32_t after_hp, uint16_t active_mask) {
    int32_t delta = before_hp - after_hp;
    if (delta <= 0) return after_hp;

    if ((active_mask & MOD_ONE_HIT) != 0) {
        return 0;
    }
    if ((active_mask & MOD_GLASS_CANNON) != 0 && (active_mask & MOD_IRON_RATCHET) == 0) {
        return std::max<int32_t>(0, after_hp - delta);
    }
    if ((active_mask & MOD_IRON_RATCHET) != 0 && (active_mask & MOD_GLASS_CANNON) == 0) {
        if (delta > 1) {
            int32_t refund = delta / 2;
            return std::min<int32_t>(before_hp - 1, after_hp + refund);
        }
    }
    return after_hp;
}

bool compute_turbo_speed(float target, float mult, float& out_speed) {
    // Only scale when game's own target is sane (< 2.0) to prevent compounding explosions
    if (target <= 0.001f || target >= 2.0f) return false;
    out_speed = target * mult;
    return true;
}


bool turbo_state_allowed(int32_t state, int32_t type) {
    switch (state) {
    case 0x02: // walk / run, including lock-on strafing
    case 0x75: // wading
        return type == 1;
    case 0x07: // ordinary jump
    case 0x09: // running jump
        return type == 4;
    default:
        return false;
    }
}

void TurboState::restore(IMemory& mem) {
    if (applied) {
        const float t = mem.read_f32(addr::HERO_SPEED_TARGET);
        const float v = mem.read_f32(addr::HERO_SPEED);
        // Undo our boost, but keep speeds that the new state chose independently.
        if (t == written) mem.write_f32(addr::HERO_SPEED_TARGET, base_target);
        if (v == written) {
            mem.write_f32(addr::HERO_SPEED, base_target);
        } else if (std::isfinite(v) && v > base_target && v <= written * 1.25f) {
            mem.write_f32(addr::HERO_SPEED, std::max(base_target, v / TURBO_MULTIPLIER));
        }
        // A flip captures its starting speed on entry, before this callback runs.
        if (mem.read_i32(addr::HERO_STATE) == 0x0B) {
            const float flip = mem.read_f32(addr::HERO + 0x4A8u);
            if (std::isfinite(flip) && flip > base_target && flip <= written * 1.25f)
                mem.write_f32(addr::HERO + 0x4A8u, std::max(base_target, flip / TURBO_MULTIPLIER));
        }
    }
    applied = false;
}

bool TurboState::update(IMemory& mem, bool enabled) {
    const uint32_t h = addr::HERO;
    if (!enabled && !applied && !have_pos) return false;
    if (!mem.ok(h, 0x25F8u)) { *this = TurboState{}; return false; }

    const int32_t state = mem.read_i32(addr::HERO_STATE);
    const int32_t type = mem.read_i32(addr::HERO_STATE_TYPE);
    const uint32_t body = mem.read_u32(addr::HERO_BODY_PTR);
    float x = mem.read_f32(addr::HERO_POS), y = mem.read_f32(addr::HERO_POS + 4u);
    const bool body_ok = mem.ok(body, addr::MOBY_SIZE);
    const bool movement = turbo_state_allowed(state, type);

    const bool allowed = enabled && movement
        && mem.read_i32(addr::GAME_MODE_CURRENT) == 0
        && body_ok
        && mem.read_u8(h + 0x25E4u) == 0       // Ratchet
        && mem.read_u8(h + 0x25F4u) == 0       // normal gravity
        && mem.read_i32(addr::HERO_HEALTH) > 0
        && !(mem.read_f32(h + 0x9F0u) > 0.0f); // no external push

    const int32_t prev_type = (prev_state == 7 || prev_state == 9) ? 4 : 1;
    if (applied && allowed && have_pos && turbo_state_allowed(prev_state, prev_type)
        && std::isfinite(x) && std::isfinite(y)) {
        // Exclude platform carry. Preserve large discontinuities made by the game itself
        // (arena start, round changes, respawns).
        float cx = mem.read_f32(h + 0x150u), cy = mem.read_f32(h + 0x154u);
        if (!std::isfinite(cx)) cx = 0.0f;
        if (!std::isfinite(cy)) cy = 0.0f;
        const float dx = x - this->x - cx, dy = y - this->y - cy;
        const float d = std::hypot(dx, dy);
        if (std::isfinite(d) && d > TURBO_MAX_STEP && d < 3.0f) {
            const float k = TURBO_MAX_STEP / d;
            const float ox = dx * (k - 1.0f), oy = dy * (k - 1.0f);
            for (uint32_t off : {0x80u, 0xD0u, 0xE0u}) {
                mem.write_f32(h + off, mem.read_f32(h + off) + ox);
                mem.write_f32(h + off + 4u, mem.read_f32(h + off + 4u) + oy);
            }
            mem.write_f32(body + 0x10u, mem.read_f32(body + 0x10u) + ox);
            mem.write_f32(body + 0x14u, mem.read_f32(body + 0x14u) + oy);
            x += ox; y += oy;
        }
    }

    have_pos = enabled && std::isfinite(x) && std::isfinite(y);
    this->x = x; this->y = y;
    prev_state = state;

    if (!allowed || !have_pos) {
        restore(mem);
        return false;
    }

    const float target = mem.read_f32(addr::HERO_SPEED_TARGET);
    float base = target;
    if (applied && std::isfinite(target) && target == written) base = base_target;

    float scaled = 0.0f;
    // On entering a state, UYA sometimes leaves the normalized stick value (up to 1.0)
    // in speed_target. Only boost values in the normal per-frame world-speed range.
    if (!std::isfinite(base) || base > TURBO_MAX_BASE_SPEED ||
        !compute_turbo_speed(base, TURBO_MULTIPLIER, scaled)) {
        restore(mem);
        return false;
    }
    scaled = std::min(scaled, TURBO_MAX_SPEED);

    base_target = base;
    written = scaled;
    mem.write_f32(addr::HERO_SPEED_TARGET, scaled);
    mem.write_f32(addr::HERO_SPEED, scaled);
    applied = true;
    return true;
}

int karma_ammo_cap(int max_ammo) {
    if (max_ammo <= 0) return 0;
    return std::max(1, max_ammo * KARMA_MAX_AMMO_PERCENT / 100);
}
int karma_start_ammo(int max_ammo) {
    if (max_ammo <= 0) return 0;
    int n = static_cast<int>(std::lround(max_ammo * KARMA_START_AMMO_PERCENT / 100.0));
    return std::clamp(n, 1, karma_ammo_cap(max_ammo));
}
int karma_kill_refill(int max_ammo) {
    if (max_ammo <= 0) return 0;
    int n = static_cast<int>(std::lround(max_ammo * KARMA_KILL_REFILL_PERCENT / 100.0));
    return std::max(KARMA_MIN_KILL_REFILL, n);
}

void AmmoKarmaState::begin(IMemory& mem) {
    if (active) end();
    active = true;
    bound_mem = &mem;
    total_kills = 0;
    total_refills = 0;
    last_killer_weapon = 0xFF;
    saved_guns.fill(false);
    for (int i = 0; i < addr::ITEM_COUNT; ++i) {
        allowed_ammo[i] = mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(i) * 4u);
    }
    for (int id : UYA_GUNS) {
        if (!mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id))) continue;
        int max_a = weapon_max_ammo(mem, id);
        if (max_a <= 0) continue;
        uint32_t a = addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u;
        saved_ammo[id] = mem.read_i32(a);
        saved_guns[id] = true;
        allowed_ammo[id] = karma_start_ammo(max_a);
        mem.write_i32(a, allowed_ammo[id]);
    }
}

void AmmoKarmaState::end() {
    if (active && bound_mem) {
        // Give back the ammunition the player had before this challenge.
        for (int id : UYA_GUNS) {
            if (saved_guns[id])
                bound_mem->write_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u, saved_ammo[id]);
        }
    }
    saved_guns.fill(false);
    bound_mem = nullptr;
    active = false;
}

void AmmoKarmaState::note_ammo_spent(int item_id, int32_t new_ammo) {
    if (!active || item_id < 0 || item_id >= addr::ITEM_COUNT) return;
    if (new_ammo < allowed_ammo[item_id]) {
        allowed_ammo[item_id] = new_ammo;
    }
}

int AmmoKarmaState::enforce_ammo_ceiling(IMemory& mem) {
    if (!active) return 0;
    int clamped = 0;
    for (int id : UYA_GUNS) {
        if (id < 0 || id >= addr::ITEM_COUNT) continue;
        uint32_t a = addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u;
        int32_t cur = mem.read_i32(a);
        int cap = karma_ammo_cap(weapon_max_ammo(mem, id));
        if (!saved_guns[id] && mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id)) && cap > 0) {
            // A gun acquired during the challenge starts under the same rules.
            saved_guns[id] = true;
            saved_ammo[id] = cur;
            allowed_ammo[id] = karma_start_ammo(weapon_max_ammo(mem, id));
        }
        if (saved_guns[id]) allowed_ammo[id] = std::min(allowed_ammo[id], cap);
        if (cur > allowed_ammo[id]) {
            mem.write_i32(a, allowed_ammo[id]);
            ++clamped;
        } else if (cur < allowed_ammo[id]) {
            allowed_ammo[id] = cur;
        }
    }
    return clamped;
}

AmmoKarmaResult AmmoKarmaState::apply_kill_refill(IMemory& mem, uint8_t killer_weapon) {
    AmmoKarmaResult res{};
    if (!active || killer_weapon == 0xFFu) return res;

    res.valid_kill = true;
    res.killer_weapon = killer_weapon;
    last_killer_weapon = killer_weapon;
    ++total_kills;
    enforce_ammo_ceiling(mem);

    std::array<int, NUM_UYA_GUNS> candidates{};
    int count = 0;
    for (int gun_id : UYA_GUNS) {
        if (gun_id == static_cast<int>(killer_weapon)) continue; // NEVER refill the killer weapon
        if (mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(gun_id)) == 0) continue;
        int cap = karma_ammo_cap(weapon_max_ammo(mem, gun_id));
        if (cap <= 0) continue;
        if (mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(gun_id) * 4u) >= cap) continue;
        candidates[count++] = gun_id;
    }
    if (count > 0) {
        int gun = candidates[rng.range(0, count - 1)];
        uint32_t a = addr::ITEM_AMMO + static_cast<uint32_t>(gun) * 4u;
        int max_a = weapon_max_ammo(mem, gun);
        int before = std::max(0, mem.read_i32(a));
        int after = std::min(karma_ammo_cap(max_a), before + karma_kill_refill(max_a));
        mem.write_i32(a, after);
        allowed_ammo[gun] = after;
        res.guns_refilled = 1;
        res.refilled_gun = gun;
        res.refilled_amount = after - before;
        total_refills += 1;
    }
    return res;
}

AmmoKarmaResult AmmoKarmaState::on_record_death(IMemory& mem, uint32_t moby_addr) {
    AmmoKarmaResult res{};
    if (!active || !mem.ok(moby_addr, addr::MOBY_SIZE)) return res;

    uint16_t oclass = mem.read_u16(moby_addr + addr::MOBY_OCLASS);
    if (oclass >= addr::CLASS_CRATE_MIN && oclass <= addr::CLASS_CRATE_MAX) return res;

    uint16_t mode = mem.read_u16(moby_addr + addr::MOBY_MODE);
    if ((mode & 0x20u) == 0) return res;

    uint32_t pvar = mem.read_u32(moby_addr + addr::MOBY_PVARS);
    if (!mem.ok(pvar, 4)) return res;
    uint32_t dmgrec = mem.read_u32(pvar);
    if (!mem.ok(dmgrec, 0x20)) return res;

    uint8_t weapon = mem.read_u8(dmgrec + addr::DMGREC_WEAPON);
    if (weapon == 0xFFu) return res; // Chained death or non-player kill: ignore

    return apply_kill_refill(mem, weapon);
}

void WinCountGuard::snapshot(const IMemory& mem) {
    for (int i = 0; i < addr::ARENA_WINS_COUNT; ++i) {
        saved_wins[i] = mem.read_u8(addr::ARENA_WINS_BASE + static_cast<uint32_t>(i));
    }
    saved_all_done = mem.read_u8(addr::ARENA_ALL_DONE);
    active = true;
}

bool WinCountGuard::enforce(IMemory& mem) {
    if (!active) return false;
    bool restored = false;
    for (int i = 0; i < addr::ARENA_WINS_COUNT; ++i) {
        uint32_t a = addr::ARENA_WINS_BASE + static_cast<uint32_t>(i);
        if (mem.read_u8(a) != saved_wins[i]) {
            mem.write_u8(a, saved_wins[i]);
            restored = true;
        }
    }
    if (mem.read_u8(addr::ARENA_ALL_DONE) != saved_all_done) {
        mem.write_u8(addr::ARENA_ALL_DONE, saved_all_done);
        restored = true;
    }
    if (restored) ++restores;
    return restored;
}

void WinCountGuard::clear() {
    active = false;
}


// --- Slot 3: PAY TO SPRAY ---
int32_t PayToSprayState::per_shot_cost(int32_t max_ammo) {
    int32_t cap = std::max<int32_t>(1, max_ammo);
    int32_t cost = static_cast<int32_t>(std::llround(2000.0 / static_cast<double>(cap)));
    return std::clamp<int32_t>(cost, 5, 400) * PAY_TO_SPRAY_SCALE;
}

int32_t PayToSprayState::standard_shot_cost(uint8_t weapon_id, int32_t max_ammo) {
    if (weapon_id == WRENCH_ITEM_ID || weapon_id == 0u) return 0;
    // Fixed across upgrades: upgrading a weapon shouldn't make its shots cheaper.
    switch (weapon_id) {
        case 151: return 5000; // RY3NO
        case 95: return 3000; // Rift Inducer
        case 19: return 2500; // Bouncer
        case 119: return 2000; // Nitro Launcher
        case 87: return 2000; // Agents of Doom
        case 111: return 1500; // Flux Rifle
        case 21: return 1250; // Miniturret Glove
        case 16: return 1000; // Plasma Coil
        case 71: return 1250; // Spitting Hydra
        case 55: return 1000; // Infector
        case 22: return 750; // Shield Charger
        case 103: return 750; // Holo Shield Glove
        case 63: return 750; // Annihilator
        case 79: return 600; // Disc Blade Gun
        case 39: return 300; // Shock Blaster
        case 127: return 300; // Plasma Whip
        case 17: return 175; // Lava Gun
        case 47: return 150; // N60 Storm
        default: break;
    }
    // Unlisted ammo-consuming items scale with their ammunition capacity.
    int32_t cap = std::max<int32_t>(1, max_ammo);
    return std::clamp<int32_t>(static_cast<int32_t>(std::llround(15000.0 / cap)), 150, 3000);
}

void PayToSprayState::begin_standard(int32_t initial_pot) {
    begin(initial_pot);
    standard_25 = true;
}

void PayToSprayState::begin(int32_t initial_pot) {
    active = true;
    standard_25 = false;
    start_pot = std::max<int32_t>(0, initial_pot);
    pot = start_pot;
    shots_fired = 0;
    bolts_spent = 0;
    wrench_kills = 0;
    bolts_earned = 0;
}

void PayToSprayState::end() {
    active = false;
}

int32_t PayToSprayState::on_gun_shot(uint8_t weapon_id, int32_t max_ammo) {
    if (!active || weapon_id == WRENCH_ITEM_ID || weapon_id == 0u) return 0;
    int32_t cost = standard_25 ? standard_shot_cost(weapon_id, max_ammo) : per_shot_cost(max_ammo);
    auto sat = [](int64_t v) { return static_cast<int32_t>(std::clamp<int64_t>(v, -1000000000, 1000000000)); };
    pot = sat(static_cast<int64_t>(pot) - cost);
    if (standard_25) pot = std::max<int32_t>(0, pot);
    if (shots_fired < 1000000000) ++shots_fired;
    bolts_spent = sat(static_cast<int64_t>(bolts_spent) + cost);
    return cost;
}

int32_t PayToSprayState::on_kill(uint8_t weapon_id) {
    if (!active || weapon_id != WRENCH_ITEM_ID) return 0;
    if (standard_25) {
        int32_t bonus = std::clamp<int32_t>(PAY_TO_SPRAY_POT_CAP - pot, 0, PAY_TO_SPRAY_WRENCH_BONUS);
        pot += bonus;
        ++wrench_kills;
        bolts_earned += bonus;
        return bonus;
    }
    constexpr int32_t kWrenchBonus = 400 * PAY_TO_SPRAY_SCALE;
    auto sat = [](int64_t v) { return static_cast<int32_t>(std::clamp<int64_t>(v, -1000000000, 1000000000)); };
    pot = sat(static_cast<int64_t>(pot) + kWrenchBonus);
    if (wrench_kills < 1000000000) ++wrench_kills;
    bolts_earned = sat(static_cast<int64_t>(bolts_earned) + kWrenchBonus);
    return kWrenchBonus;
}

int32_t PayToSprayState::final_payout(double rigor_mult, double tier) const {
    int32_t floored = std::max<int32_t>(0, pot);
    return rounded_prize(static_cast<double>(floored) * rigor_mult * tier);
}

int32_t PayToSprayState::final_payout_tiered(double rigor_mult, const ChallengeRecord& rec) const {
    int32_t floored = std::max<int32_t>(0, pot);
    return compute_tiered_payout_from_base(static_cast<double>(floored), rigor_mult, rec);
}

// --- Slot 4: DOUBLE OR NOTHING ---
int32_t DoubleOrNothingState::preview_wager(int32_t current_bolts) const {
    if (current_bolts <= 0) return 0;
    return static_cast<int32_t>((static_cast<int64_t>(current_bolts) * wager_pct()) / 100);
}

int32_t DoubleOrNothingState::lock_wager(int32_t current_bolts) {
    run_active = true;
    wager_deducted = true;
    wager_settled = false;
    wager_amount = preview_wager(current_bolts);
    return wager_amount;
}

bool DoubleOrNothingState::is_wager_win_capped(int32_t wager, double rigor_mult) {
    if (wager <= 0 || !(rigor_mult > 0.0)) return false;
    return rounded_prize(2.0 * static_cast<double>(wager) * rigor_mult) > DON_BET_WINNINGS_CAP;
}

int32_t DoubleOrNothingState::settle_win(int32_t base_prize, double rigor_mult) {
    if (!wager_deducted || wager_settled) return 0;
    wager_settled = true;
    run_active = false;
    // E3: Cap Double or Nothing bet winnings (2x bet * mult); the challenge base prize is unaffected.
    int32_t raw_wager_win = rounded_prize(2.0 * static_cast<double>(wager_amount) * rigor_mult);
    int32_t wager_win = std::min<int32_t>(raw_wager_win, DON_BET_WINNINGS_CAP);
    int64_t total = static_cast<int64_t>(std::max<int32_t>(0, base_prize)) + wager_win;
    return static_cast<int32_t>(std::min<int64_t>(total, GAME_MAX_BOLTS));
}

int32_t DoubleOrNothingState::settle_loss() {
    if (!wager_deducted || wager_settled) return 0;
    wager_settled = true;
    run_active = false;
    return wager_amount;
}

void DoubleOrNothingState::reset_run() {
    run_active = false;
    wager_deducted = false;
    wager_settled = false;
    wager_amount = 0;
}

// --- Slot 5: STERNALJET GAUNTLET ---
const char* special_round_name(SpecialRound kind) {
    switch (kind) {
        case SpecialRound::Breather:        return "BREATHER ROUND";
        case SpecialRound::BossScorpio:     return "BOSS: SCORPIO";
        case SpecialRound::BossTwins:       return "BOSS: GARY & HELEN";
        case SpecialRound::BossTwinsPhase2: return "BOSS: GARY & HELEN (SCORPIO ENRAGE)";
        case SpecialRound::BossBoth:        return "FINAL BOSS: ALL CHAMPIONS";
        case SpecialRound::AmmoKarma:       return "SPECIAL: AMMO KARMA";
        case SpecialRound::PayToSpray:      return "SPECIAL: PAY TO SPRAY";
        case SpecialRound::WrenchOnly:      return "SPECIAL: WRENCH ONLY";
        case SpecialRound::Checkpoint:      return "CHECKPOINT R75: R1 BET POT / L1 CASH OUT";
        case SpecialRound::Dodge:           return "SPECIAL: DODGE ROUND (NO FIRING!)";
        case SpecialRound::Flood:           return "ARENA FLOOR FLOOD: ALL 6 CAGES!";
        default:                            return "";
    }
}

std::array<CageLoad, REGULAR_CAGES> distribute_all_six_cages(const std::array<uint8_t, 12>& enemies) {
    std::array<CageLoad, REGULAR_CAGES> cages{};
    // Clamp each enemy type to its real Annihilation Nation moby pool
    int trail = std::min<int>(enemies[2], POOL_TRAIL);
    int beam  = std::min<int>(enemies[3], POOL_BEAM);
    int ninja = std::min<int>(enemies[4], POOL_NINJA);
    int glad  = std::min<int>(static_cast<int>(enemies[5]) + enemies[6] + enemies[7], POOL_GLADIATOR);
    int hover = std::min<int>(enemies[8], POOL_HOVER);

    // Distribute ground types (0=Trail, 1=Beam, 2=Ninja, 3=Gladiator) round-robin across all 6 cages,
    // strictly honoring CAGE_MAX_GROUND (4) per cage so EnemySpawnerVars::group[4] never overflows.
    int ground_left[4] = { trail, beam, ninja, glad };
    int ground_used[REGULAR_CAGES] = {};
    int cage = 0;
    for (int t = 0; t < 4; ++t) {
        while (ground_left[t] > 0) {
            int placed = 0;
            for (int tries = 0; tries < REGULAR_CAGES; ++tries) {
                int c = (cage + tries) % REGULAR_CAGES;
                if (ground_used[c] < CAGE_MAX_GROUND) {
                    cages[c].counts[t] = static_cast<uint8_t>(cages[c].counts[t] + 1);
                    ++ground_used[c];
                    --ground_left[t];
                    cage = (c + 1) % REGULAR_CAGES;
                    placed = 1;
                    break;
                }
            }
            if (!placed) break; // all 6 cages at max 4 ground (24 total)
        }
    }

    // Distribute hover enemies (type 6) round-robin across all 6 cages,
    // strictly honoring CAGE_MAX_HOVER (4) per cage so EnemySpawnerVars::special[4] never overflows.
    int hcage = 0;
    while (hover > 0) {
        int placed = 0;
        for (int tries = 0; tries < REGULAR_CAGES; ++tries) {
            int c = (hcage + tries) % REGULAR_CAGES;
            if (cages[c].counts[6] < CAGE_MAX_HOVER) {
                cages[c].counts[6] = static_cast<uint8_t>(cages[c].counts[6] + 1);
                --hover;
                hcage = (c + 1) % REGULAR_CAGES;
                placed = 1;
                break;
            }
        }
        if (!placed) break; // all 6 cages at max 4 hover (24 total)
    }

    return cages;
}

struct CuratedRoundDef {
    const char* name;
    SpecialRound kind;
    uint8_t trail;     // enemies[2] (max 4)
    uint8_t beam;      // enemies[3] (max 10)
    uint8_t ninja;     // enemies[4] (max 9)
    uint8_t gladiator; // enemies[5] (max 8)
    uint8_t hover;     // enemies[8] (max 24)
    uint8_t scorpio;   // enemies[9]
    uint8_t gary;      // enemies[10]
    uint8_t helen;     // enemies[11]
    uint8_t obs_b1;    // obstacles[1]
    uint8_t obs_b3;    // obstacles[3]
};

static constexpr CuratedRoundDef kGauntlet100[GAUNTLET_TOTAL_ROUNDS] = {
    // Rounds 1-10
    {"Warm-Up Bout",             SpecialRound::Normal,          0, 0, 0, 6, 0,  0,0,0, 0,0}, // 1
    {"Beam Line",                SpecialRound::Normal,          0, 4, 0, 4, 0,  0,0,0, 0,0}, // 2
    {"Hover Drill",              SpecialRound::Normal,          0, 0, 0, 0, 8,  0,0,0, 0,0}, // 3
    {"Trail Cutters",            SpecialRound::Normal,          3, 0, 0, 4, 0,  0,0,0, 1,0}, // 4
    {"Mixed Bill",               SpecialRound::Normal,          0, 0, 3, 4, 4,  0,0,0, 0,0}, // 5
    {"Ninja Debut",              SpecialRound::Normal,          0, 0, 5, 3, 0,  0,0,0, 0,0}, // 6
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 4, 0,  0,0,0, 0,0}, // 7
    {"Shock Tiles",              SpecialRound::Normal,          0, 4, 0, 5, 0,  0,0,0, 1,1}, // 8
    {"Last Call",                SpecialRound::Normal,          0, 4, 4, 0, 6,  0,0,0, 0,1}, // 9
    {"Scorpio",                  SpecialRound::BossScorpio,     0, 0, 0, 0, 0,  1,0,0, 1,0}, // 10

    // Rounds 11-20
    {"Gladiator Wall",           SpecialRound::Normal,          0, 0, 0, 8, 0,  0,0,0, 0,0}, // 11
    {"Ninja Pair",               SpecialRound::Normal,          0, 0, 2, 6, 0,  0,0,0, 0,0}, // 12
    {"Sky Traffic",              SpecialRound::Normal,          0, 0, 0, 0,10,  0,0,0, 1,0}, // 13
    {"Beam Gallery",             SpecialRound::Normal,          0, 8, 0, 0, 0,  0,0,0, 0,1}, // 14
    {"Ammo Karma",               SpecialRound::AmmoKarma,       0, 0, 4, 4, 4,  0,0,0, 0,0}, // 15
    {"Crossfire",                SpecialRound::Normal,          3, 4, 0, 0, 5,  0,0,0, 1,0}, // 16
    {"Trail Dance",              SpecialRound::Normal,          4, 0, 0, 6, 0,  0,0,0, 0,0}, // 17
    {"Ninja Squad",              SpecialRound::Normal,          0, 0, 7, 0, 4,  0,0,0, 0,1}, // 18
    {"Pressure Cooker",          SpecialRound::Normal,          0, 5, 5, 0, 6,  0,0,0, 1,1}, // 19
    {"Gary and Helen",           SpecialRound::BossTwins,       0, 0, 0, 0, 0,  0,1,1, 1,0}, // 20

    // Rounds 21-30
    {"Opening Act",              SpecialRound::Normal,          0, 0, 0, 6, 4,  0,0,0, 0,0}, // 21
    {"Blade Circle",             SpecialRound::Normal,          0, 0, 6, 0, 0,  0,0,0, 0,0}, // 22
    {"Floor Show",               SpecialRound::Normal,          0, 5, 0, 5, 0,  0,0,0, 1,1}, // 23
    {"Drone Lane",               SpecialRound::Normal,          0, 0, 0, 0,12,  0,0,0, 0,1}, // 24
    {"Pay to Spray",             SpecialRound::PayToSpray,      0, 0, 5, 5, 4,  0,0,0, 0,0}, // 25
    {"Twin Blades",              SpecialRound::Normal,          2, 0, 8, 0, 0,  0,0,0, 1,0}, // 26
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 5, 0,  0,0,0, 0,0}, // 27
    {"Heavy Mix",                SpecialRound::Normal,          0, 6, 4, 0, 6,  0,0,0, 0,1}, // 28
    {"Gate Rush",                SpecialRound::Normal,          0, 4, 0, 6, 6,  0,0,0, 1,0}, // 29
    {"Scorpio",                  SpecialRound::BossScorpio,     0, 0, 0, 0, 0,  1,0,0, 1,0}, // 30

    // Rounds 31-40
    {"Crowd Control",            SpecialRound::Normal,          0, 0, 0, 8, 4,  0,0,0, 0,0}, // 31
    {"Ninja Ambush",             SpecialRound::Normal,          0, 4, 6, 0, 0,  0,0,0, 1,0}, // 32
    {"Beam Storm",               SpecialRound::Normal,          0, 9, 0, 0, 4,  0,0,0, 0,1}, // 33
    {"Hover Tide",               SpecialRound::Normal,          0, 0, 0, 0,14,  0,0,0, 0,0}, // 34
    {"Ammo Karma",               SpecialRound::AmmoKarma,       0, 0, 5, 5, 5,  0,0,0, 0,0}, // 35
    {"Trail and Blade",          SpecialRound::Normal,          4, 0, 6, 0, 0,  0,0,0, 1,0}, // 36
    {"Split Floor",              SpecialRound::Normal,          0, 6, 0, 6, 0,  0,0,0, 1,1}, // 37
    {"Wrench Only",              SpecialRound::WrenchOnly,      0, 0, 4, 6, 0,  0,0,0, 0,0}, // 38
    {"Closing Bell",             SpecialRound::Normal,          0, 5, 5, 0, 8,  0,0,0, 0,1}, // 39
    {"Gary and Helen",           SpecialRound::BossTwins,       0, 0, 0, 0, 0,  0,1,1, 1,0}, // 40

    // Rounds 41-50
    {"Second Wind",              SpecialRound::Normal,          0, 0, 0, 6, 6,  0,0,0, 0,0}, // 41
    {"Ninja Guard",              SpecialRound::Normal,          0, 0, 8, 4, 0,  0,0,0, 1,0}, // 42
    {"Sky and Beam",             SpecialRound::Normal,          0, 8, 0, 0, 8,  0,0,0, 0,1}, // 43
    {"Full Cast",                SpecialRound::Normal,          3, 4, 3, 4, 6,  0,0,0, 1,0}, // 44
    {"Pay to Spray",             SpecialRound::PayToSpray,      0, 0, 6, 4, 6,  0,0,0, 0,0}, // 45
    {"Nine Blades",              SpecialRound::Normal,          0, 0, 9, 0, 0,  0,0,0, 0,1}, // 46
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 6, 0,  0,0,0, 0,0}, // 47
    {"Pressure Drop",            SpecialRound::Normal,          0, 6, 6, 0, 8,  0,0,0, 1,1}, // 48
    {"Eve of Fifty",             SpecialRound::Normal,          0, 4, 4, 6, 6,  0,0,0, 0,1}, // 49
    {"Gary, Helen, then Scorpio",SpecialRound::BossTwinsPhase2, 0, 0, 0, 0, 0,  0,1,1, 1,0}, // 50

    // Rounds 51-60 (Mod Roulette begins at 51)
    {"Roulette Opens",           SpecialRound::Normal,          0, 0, 6, 6, 4,  0,0,0, 0,0}, // 51
    {"Ninja Roulette",           SpecialRound::Normal,          0, 5, 7, 0, 0,  0,0,0, 1,0}, // 52
    {"Hover Roulette",           SpecialRound::Normal,          0, 0, 0, 0,16,  0,0,0, 0,1}, // 53
    {"Beam Roulette",            SpecialRound::Normal,          4, 8, 0, 0, 0,  0,0,0, 1,0}, // 54
    {"Cage Rush",                SpecialRound::Flood,           4, 4, 4, 4, 8,  0,0,0, 0,0}, // 55 (24 enemies, all 6 cages)
    {"Six Cages",                SpecialRound::Flood,           4, 6, 6, 6,14,  0,0,0, 0,0}, // 56 (36-enemy 6-cage flood; tuned by live test)
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 6, 2,  0,0,0, 0,0}, // 57
    {"Ninja Screen",             SpecialRound::Normal,          0, 0, 8, 0, 6,  0,0,0, 1,0}, // 58
    {"Late Bill",                SpecialRound::Normal,          0, 5, 5, 5, 5,  0,0,0, 0,1}, // 59
    {"Scorpio and the Ninjas",   SpecialRound::BossScorpio,     0, 0, 4, 0, 0,  1,0,0, 1,0}, // 60

    // Rounds 61-70
    {"After the Boss",           SpecialRound::Normal,          0, 0, 0, 6, 6,  0,0,0, 0,0}, // 61
    {"Ninja Line",               SpecialRound::Normal,          4, 0, 8, 0, 0,  0,0,0, 1,0}, // 62
    {"Beam Ceiling",             SpecialRound::Normal,          0,10, 0, 0, 0,  0,0,0, 0,1}, // 63
    {"Drone Ceiling",            SpecialRound::Normal,          0, 0, 0, 0,18,  0,0,0, 0,0}, // 64
    {"Ammo Karma",               SpecialRound::AmmoKarma,       0, 0, 6, 6, 6,  0,0,0, 0,0}, // 65
    {"Cross Blades",             SpecialRound::Normal,          0, 4, 9, 0, 0,  0,0,0, 1,0}, // 66
    {"Hazard Mix",               SpecialRound::Normal,          0, 6, 0, 6, 6,  0,0,0, 1,1}, // 67
    {"Pay to Spray",             SpecialRound::PayToSpray,      0, 6, 6, 0, 6,  0,0,0, 0,0}, // 68
    {"Before the Twins",         SpecialRound::Normal,          0, 4, 5, 5, 8,  0,0,0, 0,1}, // 69
    {"Gary, Helen, and Ninjas",  SpecialRound::BossTwins,       0, 0, 4, 0, 0,  0,1,1, 1,0}, // 70

    // Rounds 71-80
    {"Recovery Lap",             SpecialRound::Normal,          0, 0, 0, 6, 6,  0,0,0, 0,0}, // 71
    {"Ninja Court",              SpecialRound::Normal,          0, 0, 9, 3, 0,  0,0,0, 1,0}, // 72
    {"Sky Pressure",             SpecialRound::Normal,          0, 4, 0, 0,16,  0,0,0, 0,1}, // 73
    {"Deep Mix",                 SpecialRound::Normal,          0, 4, 6, 4, 8,  0,0,0, 1,1}, // 74
    {"Double or Nothing",        SpecialRound::Checkpoint,      0, 0, 0, 4, 0,  0,0,0, 0,0}, // 75
    {"Dodge",                    SpecialRound::Dodge,           0, 0, 0, 4, 6,  0,0,0, 0,0}, // 76
    {"Back to Arms",             SpecialRound::Normal,          0, 6, 6, 0, 6,  0,0,0, 0,0}, // 77
    {"Wrench Only",              SpecialRound::WrenchOnly,      0, 0, 4, 6, 0,  0,0,0, 0,0}, // 78
    {"Cage Rush II",             SpecialRound::Flood,           4, 4, 4, 4, 8,  0,0,0, 0,0}, // 79 (24 enemies, all 6 cages)
    {"Gary and Helen",           SpecialRound::BossTwins,       0, 0, 3, 0, 0,  0,1,1, 1,0}, // 80

    // Rounds 81-90
    {"Late Warm",                SpecialRound::Normal,          0, 0, 0, 6, 8,  0,0,0, 0,0}, // 81
    {"Ninja Wall",               SpecialRound::Normal,          0, 4, 9, 0, 0,  0,0,0, 1,0}, // 82
    {"Beam and Trail",           SpecialRound::Normal,          4, 8, 0, 0, 6,  0,0,0, 0,1}, // 83
    {"Six Cages II",             SpecialRound::Flood,           4, 6, 6, 6,14,  0,0,0, 0,0}, // 84 (36-enemy 6-cage flood; tuned by live test)
    {"Ammo Karma",               SpecialRound::AmmoKarma,       0, 0, 6, 6, 8,  0,0,0, 0,0}, // 85
    {"Full House",               SpecialRound::Normal,          4, 4, 4, 4, 8,  0,0,0, 1,0}, // 86
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 6, 4,  0,0,0, 0,0}, // 87
    {"Pay to Spray",             SpecialRound::PayToSpray,      0, 6, 6, 0, 8,  0,0,0, 0,0}, // 88
    {"Final Climb",              SpecialRound::Normal,          0, 4, 6, 6, 8,  0,0,0, 1,1}, // 89
    {"Scorpio and the Ninjas",   SpecialRound::BossScorpio,     0, 0, 5, 0, 0,  1,0,0, 1,0}, // 90

    // Rounds 91-100
    {"Last Stretch",             SpecialRound::Normal,          0, 0, 6, 6, 8,  0,0,0, 0,0}, // 91
    {"Ninja Finale Run",         SpecialRound::Normal,          0, 0, 9, 0, 6,  0,0,0, 1,0}, // 92
    {"Sky Finale",               SpecialRound::Normal,          0, 0, 0, 0,20,  0,0,0, 0,1}, // 93
    {"Everything but the Boss",  SpecialRound::Normal,          3, 4, 5, 4, 8,  0,0,0, 1,1}, // 94
    {"Cage Rush III",            SpecialRound::Flood,           4, 4, 4, 4, 8,  0,0,0, 0,0}, // 95 (24 enemies, all 6 cages)
    {"Ninja Guard II",           SpecialRound::Normal,          0, 0, 8, 4, 6,  0,0,0, 1,0}, // 96
    {"Breather",                 SpecialRound::Breather,        0, 0, 0, 6, 0,  0,0,0, 0,0}, // 97
    {"Eve of the End",           SpecialRound::Normal,          0, 6, 6, 0, 8,  0,0,0, 0,1}, // 98
    {"Honor Guard",              SpecialRound::Normal,          0, 4, 9, 0, 6,  0,0,0, 1,1}, // 99
    {"Scorpio, Gary, and Helen", SpecialRound::BossBoth,        0, 4, 4, 4, 6,  1,1,1, 1,0}, // 100 (All 3 bosses + 18 regulars)
};

GauntletRound generate_gauntlet_round(int round_1based, Rng&) {
    GauntletRound gr{};
    gr.round_1based = std::clamp(round_1based, 1, GAUNTLET_TOTAL_ROUNDS);
    const auto& def = kGauntlet100[gr.round_1based - 1];
    gr.kind = def.kind;
    gr.theme_name = def.name;
    gr.banner = special_round_name(gr.kind);
    gr.enemies.fill(0);
    gr.obstacles = { 1, def.obs_b1, 0, def.obs_b3, 255, 255, 255, 255, 255, 255, 255, 255 };

    if (def.scorpio || def.gary || def.helen) {
        gr.enemies[0] = 1;
    }
    gr.enemies[2] = def.trail;
    gr.enemies[3] = def.beam;
    gr.enemies[4] = def.ninja;
    gr.enemies[5] = def.gladiator;
    gr.enemies[8] = def.hover;
    gr.enemies[9] = def.scorpio;
    gr.enemies[10] = def.gary;
    gr.enemies[11] = def.helen;
    return gr;
}

std::vector<GauntletRound> generate_gauntlet_100(uint32_t seed) {
    Rng rng{ seed ? seed : 0x57E21E71u };
    std::vector<GauntletRound> out;
    out.reserve(GAUNTLET_TOTAL_ROUNDS);
    for (int r = 1; r <= GAUNTLET_TOTAL_ROUNDS; ++r) {
        out.push_back(generate_gauntlet_round(r, rng));
    }
    return out;
}

uint16_t roll_gauntlet_roulette_mods(Rng& rng, uint16_t player_mods) {
    // Always roll at least one confirmed debuff, plus a 50% chance of a second confirmed modifier.
    std::vector<ModBit> debuffs;
    std::vector<ModBit> all_pool;
    for (int i = 0; i < NUM_NATIVE_MODIFIERS; ++i) {
        const auto& d = MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[i]];
        if ((player_mods & d.bit) == 0) {
            all_pool.push_back(d.bit);
            if (d.is_debuff) debuffs.push_back(d.bit);
        }
    }
    uint16_t rolled = 0;
    ModBit first = MOD_GLASS_CANNON;
    if (!debuffs.empty()) {
        first = debuffs[rng.next() % debuffs.size()];
    }
    rolled = static_cast<uint16_t>(rolled | first);

    std::vector<ModBit> second_pool;
    for (ModBit b : all_pool) {
        if (b != first) second_pool.push_back(b);
    }
    if (!second_pool.empty() && (rng.next() % 2u) == 1u) {
        ModBit second = second_pool[rng.next() % second_pool.size()];
        rolled = static_cast<uint16_t>(rolled | second);
    }
    return rolled;
}

int32_t compute_gauntlet_payout(int rounds_cleared, double rigor_mult) {
    int cleared = std::clamp(rounds_cleared, 0, GAUNTLET_TOTAL_ROUNDS);
    if (cleared <= 0) return 0;
    // 725,000 grows quadratically across the rounds; boss k adds k * 5,000
    // (275,000 across ten bosses). A full clear at x1 pays exactly 1,000,000.
    double progress = static_cast<double>(cleared) / GAUNTLET_TOTAL_ROUNDS;
    int bosses = cleared / 10;
    double boss_bonus = 5000.0 * bosses * (bosses + 1) / 2.0;
    double base = 725000.0 * progress * progress + boss_bonus;
    return rounded_prize(base * rigor_mult);
}

int32_t compute_gauntlet_tiered_payout(int rounds_cleared, double rigor_mult, const ChallengeRecord& rec, bool doubled) {
    int cleared = std::clamp(rounds_cleared, 0, GAUNTLET_TOTAL_ROUNDS);
    if (cleared <= 0) return 0;
    double progress = static_cast<double>(cleared) / GAUNTLET_TOTAL_ROUNDS;
    int bosses = cleared / 10;
    double base = 725000.0 * progress * progress + 5000.0 * bosses * (bosses + 1) / 2.0;
    int32_t tiered = 0;
    if (cleared >= GAUNTLET_TOTAL_ROUNDS) {
        // Full clear uses E1 (new-best delta / 100-33-10 decay).
        tiered = compute_tiered_payout_from_base(base, rigor_mult, rec);
    } else if (static_cast<uint32_t>(cleared) > rec.best_round) {
        // New best round pays only the difference over the partial at the old best round.
        int32_t at_new = rounded_prize(base * rigor_mult);
        int32_t at_old = 0;
        if (rec.best_round > 0) {
            double old_progress = static_cast<double>(rec.best_round) / GAUNTLET_TOTAL_ROUNDS;
            int old_bosses = static_cast<int>(rec.best_round) / 10;
            double old_base = 725000.0 * old_progress * old_progress + 5000.0 * old_bosses * (old_bosses + 1) / 2.0;
            at_old = rounded_prize(old_base * rigor_mult);
        }
        tiered = std::max<int32_t>(0, at_new - at_old);
    } else {
        // E2: Repeat partial at or below best_round applies 100/33/10 decay.
        double decay = rec.partial_runs == 0 ? 0.33 : 0.10;
        tiered = rounded_prize(base * rigor_mult * decay);
    }
    return doubled ? rounded_prize(static_cast<double>(tiered) * 2.0) : tiered;
}

std::string serialize_gauntlet_resume(const GauntletResumeData& d) {
    std::ostringstream out;
    out << "UYA_GAUNTLET_RESUME " << RESUME_FORMAT_VERSION << ' ' << MOD_VERSION_TAG << '\n'
        << d.round_1based << ' ' << d.max_round_reached << ' '
        << static_cast<unsigned>(d.roulette_mods) << ' ' << (d.r75_bet_all ? 1 : 0) << ' '
        << d.rng_state << ' ' << d.gauntlet_seed << ' '
        << std::clamp(d.resumes_used, 0, GAUNTLET_RESUME_LIMIT) << ' ' << (d.in_progress ? 1 : 0) << ' '
        << std::setprecision(17) << d.cleared_mult_sum << ' ' << d.cleared_mult_count << '\n';
    return out.str();
}

ResumeLoadStatus deserialize_gauntlet_resume(const std::string& text, GauntletResumeData& out) {
    out = GauntletResumeData{};
    std::istringstream in(text);
    std::string header;
    if (!std::getline(in, header)) return ResumeLoadStatus::Corrupt;
    if (!header.empty() && header.back() == '\r') header.pop_back();
    std::istringstream hs(header);
    std::string magic, modver, extra;
    int format = -1;
    if (!(hs >> magic >> format)) return ResumeLoadStatus::Corrupt;
    if (magic != "UYA_GAUNTLET_RESUME") return ResumeLoadStatus::Corrupt;
    if (format != RESUME_FORMAT_VERSION) return ResumeLoadStatus::BadFormat;
    if (!(hs >> modver)) modver.clear();
    int r1 = 0, max_r = 0, bet = 0, used = 0, prog = 0, count = 0;
    unsigned mods = 0;
    uint32_t rng_st = 0, seed = 0;
    double sum = 0.0;
    if (!(in >> r1 >> max_r >> mods >> bet >> rng_st >> seed >> used >> prog >> sum >> count)) return ResumeLoadStatus::Corrupt;
    if (r1 < 1 || r1 > GAUNTLET_TOTAL_ROUNDS || max_r < r1 || max_r > GAUNTLET_TOTAL_ROUNDS) return ResumeLoadStatus::Corrupt;
    if (used < 0 || used > GAUNTLET_RESUME_LIMIT || count < 0 || count > GAUNTLET_TOTAL_ROUNDS) return ResumeLoadStatus::Corrupt;
    if (!std::isfinite(sum) || sum < 0.0) return ResumeLoadStatus::Corrupt;
    out.valid = true;
    out.round_1based = r1;
    out.max_round_reached = max_r;
    out.roulette_mods = static_cast<uint16_t>(mods & 0x1FFu);
    out.r75_bet_all = (bet != 0);
    out.rng_state = rng_st ? rng_st : 0x57E21E71u;
    out.gauntlet_seed = seed ? seed : 0x57E21E71u;
    out.resumes_used = used;
    out.in_progress = prog != 0;
    out.cleared_mult_sum = sum;
    out.cleared_mult_count = count;
    out.format_version = format;
    out.mod_version = modver;
    return ResumeLoadStatus::Ok;
}

int gauntlet_resumes_left(int resumes_used) {
    return std::clamp(GAUNTLET_RESUME_LIMIT - resumes_used, 0, GAUNTLET_RESUME_LIMIT);
}

bool arena_challenge_won(uint8_t ctrl_state, uint8_t result) {
    return ctrl_state == 8u && result == 0u;
}

bool arena_controller_in_fight(uint8_t ctrl_state) {
    return ctrl_state >= 2u && ctrl_state <= 7u;
}

double gauntlet_average_multiplier(double cleared_mult_sum, int cleared_mult_count) {
    if (cleared_mult_count <= 0 || !(cleared_mult_sum > 0.0)) return 1.0;
    return cleared_mult_sum / static_cast<double>(cleared_mult_count);
}

std::string serialize_pending_bet(const PendingBetRecord& d) {
    std::ostringstream out;
    out << "UYA_DON_PENDING " << PENDING_BET_FORMAT_VERSION << ' ' << MOD_VERSION_TAG << '\n'
        << d.amount << ' ' << d.timestamp << ' ' << d.profile << '\n';
    return out.str();
}

ResumeLoadStatus deserialize_pending_bet(const std::string& text, PendingBetRecord& out) {
    out = PendingBetRecord{};
    std::istringstream in(text);
    std::string header;
    if (!std::getline(in, header)) return ResumeLoadStatus::Corrupt;
    if (!header.empty() && header.back() == '\r') header.pop_back();
    std::istringstream hs(header);
    std::string magic, modver;
    int format = -1;
    if (!(hs >> magic >> format)) return ResumeLoadStatus::Corrupt;
    if (magic != "UYA_DON_PENDING") return ResumeLoadStatus::Corrupt;
    if (format != PENDING_BET_FORMAT_VERSION) return ResumeLoadStatus::BadFormat;
    if (!(hs >> modver)) modver.clear();
    int32_t amount = 0;
    int64_t ts = 0;
    std::string profile;
    if (!(in >> amount >> ts >> profile)) return ResumeLoadStatus::Corrupt;
    if (amount <= 0 || profile.empty()) return ResumeLoadStatus::Corrupt;
    out.valid = true;
    out.amount = amount;
    out.timestamp = ts;
    out.profile = profile;
    out.format_version = format;
    out.mod_version = modver;
    return ResumeLoadStatus::Ok;
}

int32_t bolts_after_pending_bet_loss(int32_t current_bolts, int32_t bet_amount) {
    int64_t cur = std::max<int32_t>(0, current_bolts);
    int64_t bet = std::max<int32_t>(0, bet_amount);
    return static_cast<int32_t>(std::max<int64_t>(0, cur - bet));
}

void RoundPatchGuard::apply_ammo_karma_waves(IMemory& mem) {
    // Save vanilla 10-round table for Challenge 0 (0x002AFAD0, 10 * 12 bytes = 120 bytes)
    if (!mem.ok(addr::CHAL_0_ROWS, 120)) return;
    if (!patched) {
        for (uint32_t i = 0; i < 120; ++i) {
            vanilla_bytes[i] = mem.read_u8(addr::CHAL_0_ROWS + i);
        }
        patched = true;
    }
    // Escalate rounds 0..9 using vanilla arena enemy rows as base while keeping round 9 a Scorpio boss finale
    // (byte 9 = 1 spawns class 6680 Scorpio, confirmed in Phase 0).
    for (uint32_t r = 0; r < 10; ++r) {
        uint32_t rec = addr::CHAL_0_ROWS + r * 12u;
        // Restore vanilla enemy counts first, then tune finale
        for (uint32_t b = 0; b < 12; ++b) {
            mem.write_u8(rec + b, vanilla_bytes[r * 12u + b]);
        }
        if (r == 9) {
            // Finale: Scorpio boss flag (byte 9 = 1)
            mem.write_u8(rec + 9u, 1u);
            mem.write_u8(rec + 10u, 0u);
            mem.write_u8(rec + 11u, 0u);
        }
    }
}

bool RoundPatchGuard::apply_gauntlet_100(IMemory& mem, uint32_t gauntlet_guest_buf, const std::vector<GauntletRound>& rounds) {
    if (!gauntlet_guest_buf || rounds.size() != static_cast<size_t>(GAUNTLET_TOTAL_ROUNDS)) return false;
    if (!mem.ok(addr::CHAL_TABLE, 16) || !mem.ok(gauntlet_guest_buf, 0xA00u)) return false;
    if (!chal0_hdr_patched) {
        for (uint32_t i = 0; i < 16u; ++i) {
            vanilla_chal0_hdr[i] = mem.read_u8(addr::CHAL_TABLE + i);
        }
        chal0_hdr_patched = true;
    }
    const uint32_t rows_addr = gauntlet_guest_buf;
    const uint32_t obs_addr  = gauntlet_guest_buf + 0x500u;
    for (int r = 0; r < GAUNTLET_TOTAL_ROUNDS; ++r) {
        for (int b = 0; b < 12; ++b) {
            mem.write_u8(rows_addr + static_cast<uint32_t>(r * 12 + b), rounds[r].enemies[b]);
            mem.write_u8(obs_addr  + static_cast<uint32_t>(r * 12 + b), rounds[r].obstacles[b]);
        }
    }
    // Single shared ArenaObjective: damage_allowed=1, f1=0, health_drain=0, weapon_roulette=0, time_limit=-1, weapon=-1.
    // (Setting CHAL_TABLE+0x0C to 1 makes arena_objective_get(c,-1) return NULL, forcing weapon roulette which hangs on low-weapon saves.)
    static constexpr uint8_t kDefaultObjective[12] = { 1, 0, 0, 0, 255, 255, 255, 255, 255, 255, 255, 255 };
    for (uint32_t b = 0; b < 12u; ++b) {
        mem.write_u8(obs_addr + b, kDefaultObjective[b]);
    }
    mem.write_u32(addr::CHAL_TABLE + 0x00u, static_cast<uint32_t>(GAUNTLET_TOTAL_ROUNDS));
    mem.write_u32(addr::CHAL_TABLE + 0x04u, rows_addr);
    mem.write_u32(addr::CHAL_TABLE + 0x08u, obs_addr);
    mem.write_u32(addr::CHAL_TABLE + 0x0Cu, 0u); // single shared ArenaObjective
    return true;
}

std::vector<GauntletRound> generate_standard_25() {
    // Shared by Ammo Karma, Mod Roulette, Pay to Spray and Double or Nothing.
    // Columns: Trail, Beam, Ninja, Gladiator, Hover.
    static constexpr uint8_t kWaves[STANDARD_TOTAL_ROUNDS][5] = {
    {0, 0, 0, 4, 0},
    {0, 2, 0, 3, 0},
    {0, 0, 0, 3, 3},
    {2, 0, 0, 3, 2},
    {0, 0, 3, 3, 2},
    {0, 3, 0, 3, 3},
    {2, 0, 4, 2, 2},
    {0, 3, 3, 2, 3},
    {0, 0, 4, 4, 4},
    {2, 3, 3, 4, 4},
    {0, 0, 0, 6, 2},
    {0, 4, 3, 3, 3},
    {2, 0, 5, 3, 4},
    {0, 4, 0, 5, 5},
    {2, 3, 4, 4, 3},
    {0, 5, 3, 3, 5},
    {2, 0, 6, 4, 5},
    {0, 4, 5, 4, 5},
    {2, 4, 3, 5, 5},
    {3, 5, 4, 4, 6},
    {0, 0, 3, 5, 2},
    {2, 4, 4, 4, 6},
    {0, 6, 5, 4, 5},
    {2, 4, 5, 5, 5},
    {4, 6, 5, 5, 8}
    };
    std::vector<GauntletRound> out;
    out.reserve(STANDARD_TOTAL_ROUNDS);
    for (int i = 0; i < STANDARD_TOTAL_ROUNDS; ++i) {
        GauntletRound gr{};
        gr.round_1based = i + 1;
        bool flood = gr.round_1based == 10 || gr.round_1based == 20 || gr.round_1based == 25;
        gr.kind = flood ? SpecialRound::Flood : SpecialRound::Normal;
        gr.theme_name = flood ? "Arena Flood" : "Combat";
        gr.banner = flood ? special_round_name(SpecialRound::Flood) : "";
        gr.enemies.fill(0);
        gr.enemies[2] = kWaves[i][0];
        gr.enemies[3] = kWaves[i][1];
        gr.enemies[4] = kWaves[i][2];
        gr.enemies[5] = kWaves[i][3];
        gr.enemies[8] = kWaves[i][4];
        bool hazard = gr.round_1based == 9 || gr.round_1based == 14 || gr.round_1based == 19 ||
                      gr.round_1based == 23 || gr.round_1based == 24;
        gr.obstacles = {1, static_cast<uint8_t>(hazard ? 1 : 0), 0,
                        static_cast<uint8_t>(gr.round_1based == 19 || gr.round_1based == 24 ? 1 : 0),
                        255,255,255,255,255,255,255,255};
        out.push_back(gr);
    }
    return out;
}

bool RoundPatchGuard::apply_standard_25(IMemory& mem, uint32_t guest_buf) {
    if (!guest_buf || !mem.ok(addr::CHAL_TABLE, 16) || !mem.ok(guest_buf, 0xA00u)) return false;
    static const std::vector<GauntletRound> rounds = generate_standard_25();
    if (!chal0_hdr_patched) {
        for (uint32_t i = 0; i < 16u; ++i) vanilla_chal0_hdr[i] = mem.read_u8(addr::CHAL_TABLE + i);
        chal0_hdr_patched = true;
    }
    for (int r = 0; r < STANDARD_TOTAL_ROUNDS; ++r) {
        for (int b = 0; b < 12; ++b) {
            mem.write_u8(guest_buf + static_cast<uint32_t>(r * 12 + b), rounds[r].enemies[b]);
            mem.write_u8(guest_buf + 0x500u + static_cast<uint32_t>(r * 12 + b), rounds[r].obstacles[b]);
        }
    }
    // index 0 of the shared objective must be the default rules (damage allowed).
    static constexpr uint8_t kDefaultObjective[12] = {1, 0, 0, 0, 255,255,255,255,255,255,255,255};
    for (uint32_t b = 0; b < 12u; ++b) mem.write_u8(guest_buf + 0x500u + b, kDefaultObjective[b]);
    mem.write_u32(addr::CHAL_TABLE + 0x00u, STANDARD_TOTAL_ROUNDS);
    mem.write_u32(addr::CHAL_TABLE + 0x04u, guest_buf);
    mem.write_u32(addr::CHAL_TABLE + 0x08u, guest_buf + 0x500u);
    mem.write_u32(addr::CHAL_TABLE + 0x0Cu, 0u);
    return true;
}

void RoundPatchGuard::restore(IMemory& mem) {
    if (patched && mem.ok(addr::CHAL_0_ROWS, 120)) {
        for (uint32_t i = 0; i < 120; ++i) {
            mem.write_u8(addr::CHAL_0_ROWS + i, vanilla_bytes[i]);
        }
        patched = false;
    }
    if (chal0_hdr_patched && mem.ok(addr::CHAL_TABLE, 16)) {
        for (uint32_t i = 0; i < 16u; ++i) {
            mem.write_u8(addr::CHAL_TABLE + i, vanilla_chal0_hdr[i]);
        }
        chal0_hdr_patched = false;
    }
}


namespace {
void write_guest_cstr(IMemory& mem, uint32_t dst, const char* s, uint32_t max_len) {
    if (!dst || !s || max_len == 0) return;
    uint32_t i = 0;
    for (; i + 1 < max_len && s[i] != '\0'; ++i) {
        mem.write_u8(dst + i, static_cast<uint8_t>(s[i]));
    }
    mem.write_u8(dst + i, 0);
}

constexpr uint32_t GB_HEADER_OFF = 0x000u;
constexpr uint32_t GB_TITLE_OFF  = 0x040u; // 7 * 0x40 (0x040..0x1FF)
constexpr uint32_t GB_DESC_OFF   = 0x200u; // 7 * 0x100 (0x200..0x8FF)

const char* kModRowTitles[NUM_SLOTS] = {
    "AMMO KARMA",
    "MOD ROULETTE",
    "PAY TO SPRAY",
    "DOUBLE OR NOTHING",
    "STERNALJET GAUNTLET",
};

const char* kModRowShortDescs[NUM_SLOTS] = {
    "25 rounds, 3 floods.\x01" "Ammo 25%, max 50%.\x01" "Kill: other gun +10%.\x01" "No ammo pickups.",
    "25 rounds. Floods at 10, 20, 25.\x01" "Random modifier each round.",
    "25 rounds. Floods at 10, 20, 25.\x01" "Shots drain the prize pot.\x01" "Wrench kills refill it.",
    "25 rounds. Floods at 10, 20, 25.\x01" "Double your bet or lose it.",
    "100 rounds with a boss\x01" "every 10 rounds.",
};

const char* kNativeModTitles[NUM_NATIVE_MODIFIERS] = {
    "[-] DOUBLE DAMAGE",
    "[-] LOW AMMO",
    "[-] ONE-HIT DEATH",
    "[+] TURBO",
    "[+] IRON RATCHET",
    "[+] NANO LEECH",
    "[+] BOTTOMLESS AMMO",
};

const char* kNativeModBlurb[NUM_NATIVE_MODIFIERS] = {
    "Take 2x damage from all enemy hits.",
    "Every weapon shot consumes 2x ammo.",
    "Any enemy hit kills Ratchet instantly.",
    "Move 1.4x faster for easier dodging.",
    "Take 0.5x damage from enemy hits.",
    "Heal +1 nanotech on every enemy kill.",
    "Weapons consume zero ammo when fired.",
};

double round2(double v) {
    return (std::round(v * 100.0) + 0.000001) / 100.0;
}

std::string commas(int32_t value) {
    std::string out = std::to_string(value);
    for (int i = static_cast<int>(out.size()) - 3; i > 0; i -= 3) out.insert(static_cast<size_t>(i), ",");
    return out;
}

std::string mult_text(double v) {
    char b[48];
    std::snprintf(b, sizeof(b), "%.2f", v);
    return b;
}

std::string modifier_counts(uint16_t mask) {
    int debuffs = 0, buffs = 0;
    for (int i = 0; i < NUM_MODIFIERS; ++i) {
        if ((mask & MODIFIER_DEFS[i].bit) == 0) continue;
        if (MODIFIER_DEFS[i].is_debuff) ++debuffs;
        else if (MODIFIER_DEFS[i].is_buff) ++buffs;
    }
    std::string out;
    if (debuffs) out += std::to_string(debuffs) + (debuffs == 1 ? " DEBUFF" : " DEBUFFS");
    if (buffs) {
        if (!out.empty()) out += "  ";
        out += std::to_string(buffs) + (buffs == 1 ? " BUFF" : " BUFFS");
    }
    return out.empty() ? "NO MODIFIERS" : out;
}

int32_t don_win(DoubleOrNothingState d, int tier, int32_t bolts, int32_t base, double mult) {
    d.tier_idx = tier;
    d.lock_wager(bolts);
    return d.settle_win(base, mult);
}

} // namespace

bool NativeMenuPatcher::init_snapshot(const IMemory& mem, uint32_t guest_block_addr) {
    if (snapshotted) return true;
    if (!guest_block_addr || !mem.ok(addr::ARENA_MENU_TABLE, addr::ARENA_MENU_COUNT * addr::ARENA_MENU_STRIDE)) {
        return false;
    }
    for (uint32_t i = 0; i < vanilla_table.size(); ++i) {
        vanilla_table[i] = mem.read_u8(addr::ARENA_MENU_TABLE + i);
    }

    // Collect the 15 text IDs we will redirect: header (0xC44) + rows 4..10 titles & descriptions
    std::array<int32_t, kTextSlots> want_keys{};
    want_keys[0] = addr::HEADER_TEXT_ID;
    for (int s = 0; s < kMaxRows; ++s) {
        uint32_t row_addr = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(addr::MOD_ROW_BASE + s) * addr::ARENA_MENU_STRIDE;
        want_keys[1 + s]            = mem.read_i32(row_addr + 0x14u); // name text ID
        want_keys[1 + kMaxRows + s] = mem.read_i32(row_addr + 0x18u); // desc text ID
    }

    found_texts = 0;
    for (int k = 0; k < kTextSlots; ++k) {
        saved_texts[k] = SavedText{ 0, 0, want_keys[k] };
    }
    result_extra_text = SavedText{ 0, 0, 0x12B3 };

    auto scan_table = [&](uint32_t tbl_start, uint32_t max_entries) {
        if (!mem.ok(tbl_start, 16)) return;
        for (uint32_t i = 0; i < max_entries && (found_texts < kTextSlots || result_extra_text.entry_addr == 0); ++i) {
            uint32_t ea = tbl_start + i * 16u;
            if (!mem.ok(ea, 16)) break;
            uint32_t sp = mem.read_u32(ea);
            int32_t key = mem.read_i32(ea + 4u);
            if (sp == 0) continue;
            if (result_extra_text.entry_addr == 0 && key == 0x12B3) {
                result_extra_text.entry_addr = ea;
                result_extra_text.orig_str_ptr = sp;
            }
            for (int k = 0; k < kTextSlots; ++k) {
                if (saved_texts[k].entry_addr == 0 && saved_texts[k].key == key) {
                    saved_texts[k].entry_addr = ea;
                    saved_texts[k].orig_str_ptr = sp;
                    ++found_texts;
                    break;
                }
            }
        }
    };

    // 1. Try known pointer first (used by unit test / frontbin)
    uint32_t tbl = mem.read_u32(addr::TEXT_TABLE_PTR);
    if (mem.ok(tbl, 16) && tbl >= 0x00100000u && tbl < 0x02000000u) {
        scan_table(tbl, 12000u);
    }

    // 2. Auto-locate gameplay TextEntry table in PS2 RAM by finding key == 0x0C44 -> "CHALLENGES"
    if (found_texts == 0) {
        auto matches_challenges = [&](uint32_t sp) -> bool {
            if (!mem.ok(sp, 11) || sp < 0x00100000u || sp >= 0x02000000u) return false;
            static const char kWant[] = "challenges";
            for (uint32_t j = 0; j < 10; ++j) {
                uint8_t ch = mem.read_u8(sp + j);
                if (ch >= 'A' && ch <= 'Z') ch = static_cast<uint8_t>(ch + 32);
                if (ch != static_cast<uint8_t>(kWant[j])) return false;
            }
            return mem.read_u8(sp + 10) == 0;
        };
        uint32_t anchor = 0;
        for (uint32_t a = 0x00100000u; a + 16u <= 0x02000000u; a += 4u) {
            if (mem.read_i32(a + 4u) == addr::HEADER_TEXT_ID) {
                uint32_t sp = mem.read_u32(a);
                if (matches_challenges(sp)) {
                    anchor = a;
                    break;
                }
            }
        }
        if (anchor != 0) {
            uint32_t start = anchor;
            while (start >= 0x00100010u) {
                uint32_t prev_sp = mem.read_u32(start - 16u);
                int32_t prev_key = mem.read_i32(start - 12u);
                if (prev_sp < 0x00100000u || prev_sp >= 0x02000000u || prev_key <= 0 || prev_key > 0x20000) break;
                start -= 16u;
            }
            scan_table(start, 8000u);
        }
    }

    guest_buf = guest_block_addr;
    snapshotted = (found_texts >= 1 + kMaxRows);
    return snapshotted;
}

int32_t wager_for_tier(int tier, int32_t current_bolts) {
    if (tier < 0 || tier >= 3 || current_bolts <= 0) return 0;
    return static_cast<int32_t>((static_cast<int64_t>(current_bolts) * WAGER_PCT_TIERS[tier]) / 100);
}

int menu_page_rows(MenuPage page, ChallengeSlot selected, int32_t current_bolts, int gauntlet_resume_round) {
    if (page == MenuPage::Modifiers) {
        if (selected == SLOT_STERNALJET_GAUNT) return gauntlet_resume_round >= 1 ? 2 : 1;
        if (selected == SLOT_MOD_ROULETTE) return 1;
        return 1 + NUM_NATIVE_MODIFIERS;
    }
    if (page == MenuPage::Bet) return wager_for_tier(2, current_bolts) > 0 ? 4 : 2;
    return NUM_SLOTS;
}

std::string PayToSprayHud::pot_text(int32_t pot) {
    return "POT " + commas(std::max<int32_t>(0, pot));
}
std::string PayToSprayHud::spent_text() const {
    return spent_frames > 0 && spent > 0 ? "-" + commas(spent) : std::string();
}
std::string PayToSprayHud::second_text(int32_t pot, int32_t start) const {
    if (gained_frames > 0) {
        if (gained > 0) return "+" + commas(gained);
        if (max_reached) return "POT MAX";
    }
    if (pot <= 0) return "POT EMPTY";
    if (low(pot, start)) return "LOW POT - USE WRENCH";
    return std::string();
}
uint32_t PayToSprayHud::second_color(int32_t pot, int32_t start) const {
    if (gained_frames > 0 && (gained > 0 || max_reached)) return GREEN;
    return pot <= 0 ? RED : ORANGE;
}

std::string format_native_hud_readout(uint16_t active_mods, double mult, bool is_pay_to_spray,
                                      int32_t pot, bool roulette_splash, uint16_t roulette_mods) {
    const std::string nl(1, '\x01');
    auto names_of = [](uint16_t m) -> std::string {
        std::string s;
        for (int i = 0; i < NUM_MODIFIERS; ++i) {
            if ((m & MODIFIER_DEFS[i].bit) != 0) {
                if (!s.empty()) s += ", ";
                s += MODIFIER_DEFS[i].name;
            }
        }
        return s.empty() ? "NO MODS" : s;
    };
    std::string out;
    if (roulette_splash && roulette_mods != MOD_NONE) {
        out = "ROULETTE: " + names_of(roulette_mods) + nl + "MULT x" + mult_text(round2(mult));
        if (is_pay_to_spray) out += "  POT " + commas(std::max<int32_t>(0, pot));
        return out;
    }
    if (is_pay_to_spray) {
        out = "POT: " + commas(std::max<int32_t>(0, pot)) + "  x" + mult_text(round2(mult));
        if (active_mods != MOD_NONE) out += nl + names_of(active_mods);
        return out;
    }
    out = "MULT: x" + mult_text(round2(mult)) + nl + names_of(active_mods);
    return out;
}

std::string format_payout_reason(ChallengeSlot slot, int32_t base_prize, double mult,
                                 const ChallengeRecord& previous, int rounds_cleared,
                                 ResultBet bet, bool wallet_capped) {
    const bool gauntlet = slot == SLOT_STERNALJET_GAUNT;
    const bool partial = gauntlet && rounds_cleared < GAUNTLET_TOTAL_ROUNDS;
    std::string reason;
    if (bet == ResultBet::Lost) return "BET LOST: NO PAYOUT";
    double base = static_cast<double>(std::max<int32_t>(0, base_prize));
    if (gauntlet && rounds_cleared <= 0) base = 0.0;
    if (gauntlet && base > 0.0) {
        int cleared = std::clamp(rounds_cleared, 0, GAUNTLET_TOTAL_ROUNDS);
        double progress = static_cast<double>(cleared) / GAUNTLET_TOTAL_ROUNDS;
        int bosses = cleared / 10;
        base = 725000.0 * progress * progress + 5000.0 * bosses * (bosses + 1) / 2.0;
    }
    int32_t full = base > 0.0 && mult > 0.0 ? rounded_prize(base * mult) : 0;
    int32_t tiered = gauntlet ? compute_gauntlet_tiered_payout(rounds_cleared, mult, previous, false)
                              : compute_tiered_payout_from_base(base, mult, previous);
    enum class Kind { None, NewBest } kind = Kind::None;
    int32_t before = 0;
    if (tiered < full) {
        if (partial) {
            if (static_cast<uint32_t>(rounds_cleared) > previous.best_round)
                reason = "NEW BEST ROUND BONUS";
            else
                reason = previous.partial_runs == 0 ? "REPEAT 33%" : "REPEAT 10%";
        } else if (previous.clears > 0) {
            if (mult > previous.best_multiplier + 1e-9) {
                kind = Kind::NewBest;
                before = rounded_prize(base * previous.best_multiplier);
                reason = "NEW BEST BONUS (PAID BEFORE: " + commas(before) + ")";
            } else {
                reason = previous.repeats == 0 ? "REPEAT CLEAR 33%" : "REPEAT CLEAR 10%";
            }
        }
    }
    if (bet == ResultBet::Doubled) {
        if (reason.empty()) reason = "BET WON: PAYOUT x2";
        else if (kind == Kind::NewBest) reason = "NEW BEST (BEFORE " + commas(before) + ") + BET x2";
        else reason += ", BET x2";
    } else if (bet == ResultBet::WagerWon && !reason.empty()) {
        if (kind == Kind::NewBest) reason = "NEW BEST (BEFORE " + commas(before) + ") + BET";
        else reason += " + BET WIN";
    }
    if (wallet_capped) {
        if (reason.empty() || bet == ResultBet::Doubled && tiered >= full) reason = "BOLT LIMIT REACHED";
        else if (kind == Kind::NewBest) reason = "NEW BEST BONUS, BOLT LIMIT";
        else if (bet == ResultBet::Doubled) reason = "REDUCED PAYOUT, BET x2, BOLT LIMIT";
        else if (bet == ResultBet::WagerWon) reason += " + BET, BOLT LIMIT";
        else reason += ", BOLT LIMIT";
    }
    return reason;
}

std::string format_clear_results(int32_t base_prize, double mult, int32_t final_payout,
                                 bool average_mult, int resumes_used, const std::string& reason) {
    const std::string nl(1, '\x01');
    std::string mult_label = average_mult ? "AVG MULT x" : "MULT: x";
    std::string out = "BASE: " + commas(std::max<int32_t>(0, base_prize)) +
           "  " + mult_label + mult_text(round2(mult)) + nl +
           (reason.empty() ? std::string() : reason + nl) +
           (reason.empty() ? "FINAL PAYOUT: " : "PAYOUT: ") + commas(std::max<int32_t>(0, final_payout)) + " BOLTS";
    if (resumes_used >= 0) {
        out += nl + "RESUMES " + std::to_string(std::clamp(resumes_used, 0, GAUNTLET_RESUME_LIMIT)) +
               "/" + std::to_string(GAUNTLET_RESUME_LIMIT);
    }
    return out;
}

std::string format_don_risk_line(int32_t risk, int32_t max_win) {
    return "RISK " + commas(std::max<int32_t>(0, risk)) + " TO WIN UP TO " + commas(std::max<int32_t>(0, max_win));
}

void NativeMenuPatcher::update_modded_prizes(IMemory& mem, uint16_t player_mods) {
    if (!snapshotted || !patched) return;
    int rows = menu_page_rows(current_page, page_challenge, page_bolts, gauntlet_resume_round);
    for (int s = 0; s < rows; ++s) {
        uint32_t row_addr = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(addr::MOD_ROW_BASE + s) * addr::ARENA_MENU_STRIDE;
        int slot = current_page == MenuPage::Challenges ? s : static_cast<int>(page_challenge);
        if (slot < 0 || slot >= NUM_SLOTS) slot = 0;
        uint16_t prize_mods = slot == SLOT_STERNALJET_GAUNT ? MOD_NONE : player_mods;
        int32_t prize = compute_tiered_bonus(CHALLENGE_DEFS[slot], prize_mods, records[slot]);
        if (current_page == MenuPage::Bet && wager_for_tier(2, page_bolts) > 0 && s < 3)
            prize = don_win(DoubleOrNothingState{}, s, page_bolts, prize, compute_rigor_multiplier(player_mods));
        mem.write_i32(row_addr + 0x08u, native_display_prize(mem, addr::MOD_ROW_BASE + s, prize, challenge_mode));
    }
}

bool NativeMenuPatcher::apply_modded(IMemory& mem, uint16_t player_mods, MenuPage page, ChallengeSlot selected_chal, int, int32_t current_bolts) {
    if (!snapshotted || !guest_buf) return false;
    current_page = page;
    int prize_slot = (selected_chal < NUM_SLOTS && CHALLENGE_DEFS[selected_chal].implemented) ? static_cast<int>(selected_chal) : SLOT_AMMO_KARMA;
    page_challenge = static_cast<ChallengeSlot>(prize_slot);
    page_bolts = current_bolts;
    player_mods = allowed_modifiers(static_cast<ChallengeSlot>(prize_slot), player_mods);
    const double raw_mult = compute_rigor_multiplier(player_mods);
    const double mult = round2(raw_mult);
    // UYA natively ends a line with byte 0x01.
    const std::string nl(1, '\x01');
    const std::string multiplier = "BOLT MULTIPLIER x" + mult_text(mult);
    int visible_rows = menu_page_rows(page, page_challenge, current_bolts, gauntlet_resume_round);

    const char* header = page == MenuPage::Modifiers ? "MODIFIERS" : page == MenuPage::Bet ? "PLACE YOUR BET" : "MODDED CHALLENGES";
    write_guest_cstr(mem, guest_buf + GB_HEADER_OFF, header, 64);

    auto set_row = [&](int s, const std::string& title, const std::string& desc) {
        write_guest_cstr(mem, guest_buf + title_offset(s), title.c_str(), 64);
        write_guest_cstr(mem, guest_buf + desc_offset(s), desc.c_str(), 256);
    };

    for (int s = 0; s < kMaxRows; ++s) {
        if (s >= visible_rows) {
            set_row(s, "", "");
            continue;
        }
        uint16_t prize_mods = prize_slot == SLOT_STERNALJET_GAUNT ? MOD_NONE : player_mods;
        int32_t base = compute_tiered_bonus(CHALLENGE_DEFS[prize_slot], prize_mods, records[prize_slot]);
        if (page == MenuPage::Challenges) {
            std::string desc = kModRowShortDescs[s];
            if (s == SLOT_DOUBLE_NOTHING) desc += nl + "Select to place your bet";
            if (s == SLOT_STERNALJET_GAUNT)
                desc += nl + "BOLT MULTIPLIER x1.00" + nl + "Random from round 51";
            else if (s == SLOT_AMMO_KARMA) {
                desc += nl + "BOLT MULTIPLIER x" + mult_text(round2(compute_rigor_multiplier(allowed_modifiers(SLOT_AMMO_KARMA, player_mods)))) +
                        nl + modifier_counts(allowed_modifiers(SLOT_AMMO_KARMA, player_mods));
            }
            else
                desc += nl + multiplier + nl + modifier_counts(player_mods);
            set_row(s, kModRowTitles[s], desc);
        } else if (page == MenuPage::Modifiers) {
            std::string title, info;
            if (prize_slot == SLOT_STERNALJET_GAUNT && gauntlet_resume_round >= 1) {
                if (s == 0) {
                    title = "RESUME (ROUND " + std::to_string(gauntlet_resume_round) + ") " +
                             std::to_string(gauntlet_resumes_left(gauntlet_resumes_used)) + "/2 LEFT";
                    info = "Continue after crash from round " + std::to_string(gauntlet_resume_round) + "." + nl +
                           "Restarts this round.";
                } else {
                    title = "START CHALLENGE";
                    info = "Start fresh from round 1." + nl + "No modifiers in rounds 1-50.";
                }
            } else if (s == 0) {
                title = "START CHALLENGE";
                if (prize_slot == SLOT_MOD_ROULETTE)
                    info = "Random modifiers every round." + nl + "Modifiers cannot be changed.";
                else if (prize_slot == SLOT_STERNALJET_GAUNT)
                    info = "No modifiers in rounds 1-50." + nl + "Random modifiers from round 51.";
                else if (prize_slot == SLOT_DOUBLE_NOTHING)
                    info = "Start by choosing your bet.";
                else
                    info = std::string(kModRowShortDescs[prize_slot]);
            } else {
                int r = s - 1;
                const auto& d = MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[r]];
                bool on = (player_mods & d.bit) != 0;
                title = std::string(kNativeModTitles[r]) + (on ? "  ON" : "  OFF");
                info = std::string(d.is_buff ? "Buff" : "Debuff") + " (Bolts x" + mult_text(round2(d.rigor)) + "): " + kNativeModBlurb[r];
                if (!modifier_allowed(static_cast<ChallengeSlot>(prize_slot), d.bit)) {
                    title = std::string(kNativeModTitles[r]) + "  LOCKED";
                    info = "Locked: not available in Ammo Karma.";
                }
            }
            std::string shown_mult = prize_slot == SLOT_STERNALJET_GAUNT ? "BOLT MULTIPLIER x1.00" : multiplier;
            set_row(s, title, info + nl + shown_mult + nl + "PRIZE: " + commas(base) + " BOLTS");
        } else {
            const std::string warning = "Bets your REAL bolts." + nl + "Lost if you die, quit or leave.";
            if (wager_for_tier(2, current_bolts) <= 0) {
                if (s == 0) set_row(s, "NOT ENOUGH BOLTS", "You need bolts to place a bet.");
                else set_row(s, "CANCEL", "Return to the challenge list.");
            } else if (s < 3) {
                int32_t w = wager_for_tier(s, current_bolts);
                int32_t win = don_win(DoubleOrNothingState{}, s, current_bolts, base, raw_mult);
                bool capped = DoubleOrNothingState::is_wager_win_capped(w, raw_mult);
                std::string cap_note = " (" + std::to_string(DON_BET_WINNINGS_CAP / 1000) + (capped ? "K CAP HIT)" : "K BET CAP)");
                set_row(s, "BET " + std::to_string(WAGER_PCT_TIERS[s]) + "% - " + commas(w) + " BOLTS",
                        warning + nl + "WIN: " + commas(win) + " BOLTS" + cap_note + nl +
                        format_don_risk_line(w, win));
            } else {
                set_row(s, "CANCEL", "Return to the challenge list." + nl + "No bolts will be taken.");
            }
        }
    }

    if (saved_texts[0].entry_addr) {
        mem.write_u32(saved_texts[0].entry_addr, guest_buf + GB_HEADER_OFF);
    }
    for (int s = 0; s < kMaxRows; ++s) {
        if (saved_texts[1 + s].entry_addr)
            mem.write_u32(saved_texts[1 + s].entry_addr, guest_buf + title_offset(s));
        if (saved_texts[1 + kMaxRows + s].entry_addr)
            mem.write_u32(saved_texts[1 + kMaxRows + s].entry_addr, guest_buf + desc_offset(s));
    }

    for (int j = 0; j < addr::ARENA_MENU_COUNT; ++j) {
        uint32_t row_addr = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(j) * addr::ARENA_MENU_STRIDE;
        if (j >= addr::MOD_ROW_BASE && j < addr::MOD_ROW_BASE + visible_rows) {
            int s = j - addr::MOD_ROW_BASE;
            mem.write_u8 (row_addr + 0x00u, 0);
            mem.write_u16(row_addr + 0x02u, 0);
            mem.write_u16(row_addr + 0x04u, 0xFFFFu);
            int slot = page == MenuPage::Challenges ? s : prize_slot;
            uint16_t prize_mods = slot == SLOT_STERNALJET_GAUNT ? MOD_NONE : player_mods;
            int32_t total = compute_tiered_bonus(CHALLENGE_DEFS[slot], prize_mods, records[slot]);
            if (page == MenuPage::Bet && wager_for_tier(2, current_bolts) > 0 && s < 3)
                total = don_win(DoubleOrNothingState{}, s, current_bolts, total, raw_mult);
            mem.write_i32(row_addr + 0x08u, native_display_prize(mem, j, total, challenge_mode));
            mem.write_u8 (row_addr + 0x0Cu, 0);
            mem.write_i32(row_addr + 0x10u, -1);
            mem.write_i32(row_addr + 0x1Cu, -1);
            mem.write_i32(row_addr + 0x20u, 0);
        } else {
            mem.write_i32(row_addr + 0x20u, 0x7FFFFFFF);
        }
    }

    patched = true;
    return true;
}

void NativeMenuPatcher::restore_retail(IMemory& mem) {
    if (!snapshotted) return;

    if (mem.ok(addr::ARENA_MENU_TABLE, static_cast<uint32_t>(vanilla_table.size()))) {
        for (uint32_t i = 0; i < vanilla_table.size(); ++i) {
            mem.write_u8(addr::ARENA_MENU_TABLE + i, vanilla_table[i]);
        }
    }

    for (int k = 0; k < kTextSlots; ++k) {
        if (saved_texts[k].entry_addr && mem.ok(saved_texts[k].entry_addr, 4)) {
            mem.write_u32(saved_texts[k].entry_addr, saved_texts[k].orig_str_ptr);
        }
    }

    if (guest_buf && mem.ok(guest_buf, 0x200u)) {
        write_guest_cstr(mem, guest_buf + GB_HEADER_OFF, "CHALLENGES", 64);
        for (int s = 0; s < kMaxRows; ++s) {
            mem.write_u8(guest_buf + title_offset(s), 0);
        }
    }

    current_page = MenuPage::Challenges;
    patched = false;
}

void NativeMenuPatcher::trigger_native_refresh(IMemory&) {
    // Handled directly by calling the game's arena_menu_refresh(term_moby) via api->function().
}

bool NativeMenuPatcher::sync_open_menu_masks(IMemory& mem, uint32_t term_moby, bool modded, MenuPage page) {
    if (!snapshotted || !mem.ok(term_moby, addr::MOBY_SIZE)) return false;
    uint32_t vars = mem.read_u32(term_moby + addr::MOBY_PVARS);
    if (!mem.ok(vars, 0x40u)) return false;

    if (modded) {
        int row_count = menu_page_rows(page, page_challenge, page_bolts, gauntlet_resume_round);
        uint32_t want_open = ((1u << row_count) - 1u) << addr::MOD_ROW_BASE;
        uint32_t cur_done = mem.read_u32(vars + 0x20u);
        uint32_t cur_open = mem.read_u32(vars + 0x24u);
        if (cur_done != 0u || cur_open != want_open) {
            mem.write_u32(vars + 0x20u, 0u);
            mem.write_u32(vars + 0x24u, want_open);
            mem.write_u8 (vars + 0x39u, 0u);
            mem.write_u8 (vars + 0x3Au, static_cast<uint8_t>(row_count));
            mem.write_u8 (vars + 0x38u, static_cast<uint8_t>(addr::MOD_ROW_BASE));
            mem.write_u8 (addr::ARENA_MENU_CURSOR, 0);
            mem.write_u8 (addr::ARENA_MENU_SCROLL, 0);
            return true;
        }
        return false;
    } else {
        uint32_t done_mask = 0;
        uint8_t done_count = 0;
        for (int i = 0; i < addr::ARENA_MENU_COUNT; ++i) {
            if (mem.read_u8(addr::ARENA_WINS_BASE + static_cast<uint32_t>(i)) != 0) {
                done_mask |= (1u << i);
                ++done_count;
            }
        }
        uint32_t open_mask = 0;
        uint8_t open_count = 0;
        for (int j = 0; j < addr::ARENA_MENU_COUNT; ++j) {
            uint32_t row_addr = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(j) * addr::ARENA_MENU_STRIDE;
            int32_t req = mem.read_i32(row_addr + 0x1Cu);
            uint32_t prereq = mem.read_u32(row_addr + 0x20u);
            if (req == 0) continue;
            if ((prereq & done_mask) != prereq) continue;
            open_mask |= (1u << j);
            ++open_count;
        }
        open_mask &= ~done_mask;
        if (open_count >= done_count) open_count = static_cast<uint8_t>(open_count - done_count);
        else open_count = 0;

        uint32_t cur_done = mem.read_u32(vars + 0x20u);
        uint32_t cur_open = mem.read_u32(vars + 0x24u);
        if (cur_done != done_mask || cur_open != open_mask) {
            mem.write_u32(vars + 0x20u, done_mask);
            mem.write_u32(vars + 0x24u, open_mask);
            mem.write_u8 (vars + 0x39u, done_count);
            mem.write_u8 (vars + 0x3Au, open_count);
            mem.write_u8 (addr::ARENA_MENU_CURSOR, 0);
            mem.write_u8 (addr::ARENA_MENU_SCROLL, 0);
            return true;
        }
        return false;
    }
}

void NativeMenuPatcher::reset() {
    snapshotted = false;
    patched = false;
    found_texts = 0;
    current_page = MenuPage::Challenges;
}

} // namespace uya_arena
