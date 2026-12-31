#include "uya_core.hpp"
#include "uya_badges.hpp"
#include <openrac/mod.hpp>
#include <openrac/keys.h>
#include <openrac/games/rac3.hpp>
#include <algorithm>
#include <chrono>
#include <ctime>
#include <cmath>
#include <cstdarg>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <filesystem>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif
#include <sstream>
#include <string>
#include <vector>

#ifndef UYA_ARENA_DEV_HARNESS
#define UYA_ARENA_DEV_HARNESS 0
#endif

namespace {

using namespace uya_arena;

struct OpenRacMemory final : IMemory {
    uint8_t* base = nullptr;
    OpenRacMemory() = default;
    explicit OpenRacMemory(uint8_t* p) : base(p) {}

    bool ok(uint32_t a, uint32_t size = 4) const override {
        return base != nullptr && a >= addr::RAM_LOW && (a + size) <= addr::RAM_HIGH;
    }
    uint8_t read_u8(uint32_t a) const override { return ok(a, 1) ? base[a] : 0; }
    uint16_t read_u16(uint32_t a) const override {
        if (!ok(a, 2)) return 0;
        uint16_t v = 0; std::memcpy(&v, base + a, 2); return v;
    }
    uint32_t read_u32(uint32_t a) const override {
        if (!ok(a, 4)) return 0;
        uint32_t v = 0; std::memcpy(&v, base + a, 4); return v;
    }
    int32_t read_i32(uint32_t a) const override {
        if (!ok(a, 4)) return 0;
        int32_t v = 0; std::memcpy(&v, base + a, 4); return v;
    }
    float read_f32(uint32_t a) const override {
        if (!ok(a, 4)) return 0.0f;
        float v = 0.0f; std::memcpy(&v, base + a, 4); return v;
    }
    void write_u8(uint32_t a, uint8_t v) override { if (ok(a, 1)) base[a] = v; }
    void write_u16(uint32_t a, uint16_t v) override { if (ok(a, 2)) std::memcpy(base + a, &v, 2); }
    void write_u32(uint32_t a, uint32_t v) override { if (ok(a, 4)) std::memcpy(base + a, &v, 4); }
    void write_i32(uint32_t a, int32_t v) override { if (ok(a, 4)) std::memcpy(base + a, &v, 4); }
    void write_f32(uint32_t a, float v) override { if (ok(a, 4)) std::memcpy(base + a, &v, 4); }
};

enum DevAction : uint32_t {
    ACT_MODE       = 1001,
    ACT_CHALLENGE  = 1002,
    ACT_HUD_BADGES = 1003,
    ACT_MOD_BASE   = 1100, // + 0..8
};

struct TestCmd {
    uint32_t frame = 0;
    std::string op;
    std::vector<int> args;
};

struct RunState {
    bool active = false;
    bool is_modded = false;
    bool bonus_paid = false;
    ChallengeSlot slot = SLOT_AMMO_KARMA;
    int last_round = -1;
    int max_round_reached = 0; // 1-based highest round entered
    uint16_t roulette_mods = MOD_NONE;
    SpecialRound cur_special = SpecialRound::Normal;
    bool flood_dispatched = false;
    bool boss_phase2_triggered = false;
    bool twins_seen_active = false;
    bool r75_bet_all = false;
    bool r75_cashed_out = false;
    int dodge_frames = 0;
    PayToSprayState pay_spray;
    PayToSprayHud pot_hud;
    int last_bonus = 0;
    std::string profile;
    int roulette_splash_frames = 0;
    std::string last_hud_text;
    uint8_t last_hud_ctrl_state = 0;
    int resumes_used = 0;
    double cleared_mult_sum = 0.0;
    int cleared_mult_count = 0;
    double current_round_mult = 1.0;
    int last_saved_round = 0;
    int resume_target = 0;
};

struct GlobalState {
    const openrac_api* api = nullptr;
    openrac_mod* handle = nullptr;
    openrac::Mod* mod = nullptr;
    OpenRacMemory mem;

    bool hud_badges = true;
    bool trace = false;

    ArenaMode mode = ArenaMode::Modded;
    MenuPage menu_page = MenuPage::Challenges;
    ChallengeSlot selected = SLOT_AMMO_KARMA;
    uint16_t player_mods = MOD_NONE;

    int badge_ids[badges::BADGE_COUNT];
    int uya_badge_ids[NUM_MODIFIERS];

    uint32_t frame = 0;
    bool in_level7 = false;
    uint32_t moby_base = 0;
    uint32_t ctrl = 0;
    uint32_t ctrl_pv = 0;
    uint32_t term = 0;
    uint8_t ctrl_state = 0;
    uint8_t ctrl_round = 0;
    uint8_t ctrl_result = 0;
    uint8_t term_state = 0;
    uint8_t prev_term_state = 0;
    int inject_pad_up_frames = 0;
    bool test_hud = false;
    bool test_god = false;

    uint16_t prev_buttons = 0xFFFFu;
    bool want_toggle_mode = false;
    bool want_page_back = false;
    bool want_confirm = false;
    MenuPage confirm_page = MenuPage::Challenges;
    int confirm_row = -1;
    bool launch_locked = false;
    bool bet_prepaid = false;
    bool hold_cross = false;
    bool hold_triangle = false;
    bool want_r75_bet = false;
    bool want_r75_cashout = false;
    int mask_tri_frames = 0;
    int32_t last_menu_bolts = -1;

    RunState run;
    AmmoKarmaState karma;
    TurboState turbo;
    bool test_turbo_log = false;
    FILE* turbo_log = nullptr;
    float test_turbo_home[3] = {};
    bool test_turbo_home_set = false;
    DoubleOrNothingState don;
    std::vector<GauntletRound> gauntlet_rounds;
    uint32_t gauntlet_seed = 0x57E21E71u;
    GauntletResumeData pending_gauntlet_resume;
    bool last_result_pending = false;
    int32_t last_result_base = 0;
    double last_result_mult = 1.0;
    int32_t last_result_final = 0;
    bool last_result_avg = false;
    int last_result_resumes = -1;
    std::string last_result_reason;
    bool pending_bet_checked = false;
    bool resume_cap_checked = false;
    WinCountGuard win_guard;
    RoundPatchGuard round_patch;
    NativeMenuPatcher native_menu;
    uint32_t guest_str_buf = 0;
    uint32_t gauntlet_buf = 0;
    Rng rng;
    int win_guard_cooldown = 0;

    // Optional automated test script (only loaded if uya_overhaul_test.txt exists)
    std::vector<TestCmd> test_cmds;
    size_t test_next = 0;
    FILE* test_log = nullptr;
    int debug_flood_ground = 0;
    int debug_flood_hover = 0;
    std::chrono::steady_clock::time_point last_frame_tp{};
    bool has_frame_tp = false;
    double frame_ms_sum = 0.0;
    double frame_ms_max = 0.0;
    int frame_ms_count = 0;

    GlobalState() {
        for (int i = 0; i < badges::BADGE_COUNT; ++i) badge_ids[i] = -1;
        for (int i = 0; i < NUM_MODIFIERS; ++i) uya_badge_ids[i] = -1;
    }
} G;

void log_info(const char* fmt, ...) {
    char buf[384];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (G.api && G.api->log) if (G.handle) G.api->log(G.handle, OPENRAC_LOG_INFO, buf);
    if (G.test_log) {
        std::fprintf(G.test_log, "f%u %s\n", G.frame, buf);
        std::fflush(G.test_log);
    }
}

void log_trace(const char* fmt, ...) {
    if (!G.trace && !G.test_log) return;
    char buf[384];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (G.trace && G.api && G.api->log) if (G.handle) G.api->log(G.handle, OPENRAC_LOG_INFO, buf);
    if (G.test_log) {
        std::fprintf(G.test_log, "f%u %s\n", G.frame, buf);
        std::fflush(G.test_log);
    }
}

uint16_t active_modifier_mask() {
    if (G.mode == ArenaMode::Retail) return MOD_NONE;
    // Gauntlet ignores player picks: rounds 1-50 are x1.00, rounds 51-100 use only the roulette roll.
    if (G.mode == ArenaMode::Modded && G.run.active && G.run.is_modded && G.run.slot == SLOT_STERNALJET_GAUNT)
        return G.run.roulette_mods;
    uint16_t m = G.player_mods;
    if (G.run.active && G.run.is_modded && G.run.slot == SLOT_MOD_ROULETTE) {
        m = static_cast<uint16_t>(m | G.run.roulette_mods);
    }
    ChallengeSlot slot = (G.run.active && G.run.is_modded) ? G.run.slot : G.selected;
    return allowed_modifiers(slot, m);
}

void enforce_modifier_lock() {
    ChallengeSlot slot = (G.run.active && G.run.is_modded) ? G.run.slot : G.selected;
    uint16_t allowed = allowed_modifiers(slot, G.player_mods);
    if (allowed != G.player_mods) {
        G.player_mods = allowed;
        log_info("Bottomless Ammo cleared: locked for Ammo Karma (mask=0x%x)", G.player_mods);
    }
    if (slot == SLOT_AMMO_KARMA)
        G.run.roulette_mods = allowed_modifiers(slot, G.run.roulette_mods);
}

bool is_guns_locked() {
    return G.in_level7 && G.mode == ArenaMode::Modded && G.run.active && G.run.is_modded &&
           G.run.slot == SLOT_STERNALJET_GAUNT &&
           (G.run.cur_special == SpecialRound::WrenchOnly || G.run.cur_special == SpecialRound::Dodge);
}

bool is_ammo_karma_active() {
    return G.mode == ArenaMode::Modded && G.karma.active;
}

void log_karma_ammo(const char* tag) {
    if (!G.test_log) return;
    std::string line;
    int n = 0;
    for (int id : UYA_GUNS) {
        if (!G.mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id))) continue;
        int mx = weapon_max_ammo(G.mem, id);
        if (mx <= 0) continue;
        char b[48];
        std::snprintf(b, sizeof(b), " %d:%d/%d(cap %d)", id,
                      G.mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u), mx, karma_ammo_cap(mx));
        line += b;
        if (++n % 5 == 0) {
            log_info("KARMA AMMO %s active=%d:%s", tag, G.karma.active ? 1 : 0, line.c_str());
            line.clear();
        }
    }
    if (!line.empty()) log_info("KARMA AMMO %s active=%d:%s", tag, G.karma.active ? 1 : 0, line.c_str());
}

void charge_pay_to_spray(int32_t item, int32_t amount, int32_t result) {
    if (!G.run.active || !G.run.is_modded || !G.run.pay_spray.active || amount <= 0 || result == 0) return;
    int32_t id = item < 0 ? G.mem.read_i32(addr::HELD_ITEM) : item;
    if (id <= 0 || id >= addr::ITEM_COUNT || id == WRENCH_ITEM_ID) return;
    if (!G.run.pay_spray.standard_25) return; // Gauntlet special rounds retain their existing behavior.
    int mx = weapon_max_ammo(G.mem, id);
    if (mx <= 0) return;
    int32_t before = G.run.pay_spray.pot;
    int32_t cost = G.run.pay_spray.on_gun_shot(static_cast<uint8_t>(id), mx);
    G.run.pot_hud.spend(std::max<int32_t>(0, before - G.run.pay_spray.pot));
    log_trace("[PAY TO SPRAY] shot item=%d cost=%d pot=%d", id, cost, G.run.pay_spray.pot);
}

void find_level7_mobys() {
    // Known level 7 moby array base is 0x01984780, or locate via arena controller class 6616
    if (G.moby_base == 0) {
        uint32_t candidate = 0x01984780u;
        if (G.mem.ok(candidate + 65u * addr::MOBY_SIZE, addr::MOBY_SIZE) &&
            G.mem.read_u16(candidate + 65u * addr::MOBY_SIZE + addr::MOBY_OCLASS) == addr::CLASS_ARENA_CTRL) {
            G.moby_base = candidate;
        }
    }
    if (G.moby_base == 0) return;

    if (G.ctrl == 0 || G.mem.read_u16(G.ctrl + addr::MOBY_OCLASS) != addr::CLASS_ARENA_CTRL) {
        G.ctrl = 0;
        G.ctrl_pv = 0;
        for (uint32_t i = 0; i < 930u; ++i) {
            uint32_t m = G.moby_base + i * addr::MOBY_SIZE;
            if (!G.mem.ok(m, addr::MOBY_SIZE)) break;
            if (G.mem.read_u16(m + addr::MOBY_OCLASS) == addr::CLASS_ARENA_CTRL) {
                G.ctrl = m;
                G.ctrl_pv = G.mem.read_u32(m + addr::MOBY_PVARS);
                break;
            }
        }
    }
    if (G.term == 0 || G.mem.read_u16(G.term + addr::MOBY_OCLASS) != addr::CLASS_TERMINAL) {
        G.term = 0;
        for (uint32_t i = 0; i < 930u; ++i) {
            uint32_t m = G.moby_base + i * addr::MOBY_SIZE;
            if (!G.mem.ok(m, addr::MOBY_SIZE)) break;
            if (G.mem.read_u16(m + addr::MOBY_OCLASS) == addr::CLASS_TERMINAL) {
                G.term = m;
                break;
            }
        }
    }
}

uint32_t level7_moby_base() {
    uint32_t b = G.mem.read_u32(addr::MOBY_BASE_PTR);
    if (b >= addr::RAM_LOW && b < addr::RAM_HIGH) return b;
    return G.moby_base ? (G.moby_base + 0x100u) : 0x01984880u;
}

bool dispatch_gauntlet_flood(const std::array<uint8_t, 12>& base_enemies) {
    if (!G.ctrl || !G.ctrl_pv || !G.api || !G.api->function) return false;
    using SetStateFn = void(*)(uint32_t, int32_t);
    auto set_state = reinterpret_cast<SetStateFn>(G.api->function("func_L07_003AF568"));
    if (!set_state) set_state = reinterpret_cast<SetStateFn>(G.api->function("enemy_spawner_set_state"));
    if (!set_state) {
        log_info("WARN: enemy_spawner_set_state (func_L07_003AF568) not found");
        return false;
    }

    std::array<uint8_t, 12> eff = base_enemies;
#if UYA_ARENA_DEV_HARNESS
    if (G.debug_flood_ground > 0 || G.debug_flood_hover > 0) {
        int g = std::clamp(G.debug_flood_ground, 0, REGULAR_CAGES * CAGE_MAX_GROUND);
        int h = std::clamp(G.debug_flood_hover, 0, POOL_HOVER);
        int tr = std::min(POOL_TRAIL, g / 6 + (g >= 4 ? 2 : 0));
        int rem = g - tr;
        int bm = std::min(POOL_BEAM, rem / 3 + (rem % 3 > 0 ? 1 : 0));
        rem -= bm;
        int nj = std::min(POOL_NINJA, rem / 2 + (rem % 2));
        rem -= nj;
        int gl = std::min(POOL_GLADIATOR, rem);
        rem -= gl;
        // Top up from remaining pools if any ground budget left
        if (rem > 0) { int add = std::min(POOL_BEAM - bm, rem); bm += add; rem -= add; }
        if (rem > 0) { int add = std::min(POOL_NINJA - nj, rem); nj += add; rem -= add; }
        if (rem > 0) { int add = std::min(POOL_GLADIATOR - gl, rem); gl += add; rem -= add; }
        if (rem > 0) { int add = std::min(POOL_TRAIL - tr, rem); tr += add; rem -= add; }
        eff[2] = static_cast<uint8_t>(tr);
        eff[3] = static_cast<uint8_t>(bm);
        eff[4] = static_cast<uint8_t>(nj);
        eff[5] = static_cast<uint8_t>(gl);
        eff[6] = 0; eff[7] = 0;
        eff[8] = static_cast<uint8_t>(h);
    }
#endif

    auto loads = distribute_all_six_cages(eff);
    uint32_t mbase = level7_moby_base();
    int opened = 0, total_queued = 0;
    for (int c = 0; c < REGULAR_CAGES; ++c) {
        int32_t sp_idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_SPAWNERS + static_cast<uint32_t>(c) * 4u);
        uint32_t sp_moby = mbase + (static_cast<uint32_t>(sp_idx) << 8);
        if (!G.mem.ok(sp_moby, addr::MOBY_SIZE)) continue;
        uint32_t sp_pv = G.mem.read_u32(sp_moby + addr::MOBY_PVARS);
        if (!G.mem.ok(sp_pv, 0x40u)) continue;
        int cage_sum = 0;
        for (int t = 0; t < 7; ++t) {
            G.mem.write_u8(sp_pv + 0x0Cu + static_cast<uint32_t>(t), loads[c].counts[t]);
            cage_sum += loads[c].counts[t];
        }
        total_queued += cage_sum;
        uint8_t st = G.mem.read_u8(sp_moby + addr::MOBY_STATE);
        if (cage_sum > 0) {
            if (st == 1u) set_state(sp_moby, 3);
            ++opened;
        }
    }
    log_info("%s FLOOD R%d: opened=%d/6 cages total=%d (tr=%u bm=%u nj=%u gl=%u hv=%u)",
             G.run.active ? CHALLENGE_DEFS[G.run.slot].name : "GAUNTLET",
             static_cast<int>(G.ctrl_round) + 1, opened, total_queued,
             eff[2], eff[3], eff[4], eff[5], eff[8]);
    return true;
}

bool trigger_boss_hatch(bool scorpio, bool twins) {
    if (!G.ctrl || !G.ctrl_pv || !G.api || !G.api->function) return false;
    uint32_t mbase = level7_moby_base();
    int32_t hatch_idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_SPAWNERS + 6u * 4u);
    uint32_t hatch_moby = mbase + (static_cast<uint32_t>(hatch_idx) << 8);
    if (!G.mem.ok(hatch_moby, addr::MOBY_SIZE)) return false;
    if (G.mem.read_u8(hatch_moby + addr::MOBY_STATE) != 1u) return false;
    uint32_t hatch_pv = G.mem.read_u32(hatch_moby + addr::MOBY_PVARS);
    if (!G.mem.ok(hatch_pv, 0x40u)) return false;

    using HatchTriggerFn = void(*)(uint32_t);
    auto trigger = reinterpret_cast<HatchTriggerFn>(G.api->function("func_L07_003D7600"));
    if (!trigger) trigger = reinterpret_cast<HatchTriggerFn>(G.api->function("enemy_hatch_trigger"));
    if (!trigger) {
        log_info("WARN: enemy_hatch_trigger (func_L07_003D7600) not found");
        return false;
    }

    // Reset tracked-moby cursor to 0 so arena_track_moby never writes past its 2-slot buffer.
    G.mem.write_u8(G.ctrl_pv + addr::CTRL_PV_TRACKED_N, 0u);
    G.mem.write_u8(hatch_pv + 0x13u, scorpio ? 1u : 0u);
    G.mem.write_u8(hatch_pv + 0x14u, twins ? 1u : 0u);
    G.mem.write_u8(hatch_pv + 0x15u, 0u);
    trigger(hatch_moby);
    log_info("GAUNTLET BOSS HATCH R%d: triggered scorpio=%d twins=%d hatch=%08x",
             static_cast<int>(G.ctrl_round) + 1, scorpio ? 1 : 0, twins ? 1 : 0, hatch_moby);
    return true;
}

#if UYA_ARENA_DEV_HARNESS
void log_arena_stats() {
    if (!G.ctrl || !G.ctrl_pv) { log_info("TEST arena_stats: no ctrl"); return; }
    uint32_t mbase = level7_moby_base();
    int sp_st[7] = {};
    for (int i = 0; i < 7; ++i) {
        int32_t idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_SPAWNERS + static_cast<uint32_t>(i) * 4u);
        uint32_t m = mbase + (static_cast<uint32_t>(idx) << 8);
        sp_st[i] = G.mem.ok(m, addr::MOBY_SIZE) ? static_cast<int>(G.mem.read_u8(m + addr::MOBY_STATE)) : -1;
    }
    int boss_st[3] = {};
    for (int i = 0; i < 3; ++i) {
        int32_t idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_LONE_BOSS + static_cast<uint32_t>(i) * 4u);
        uint32_t m = mbase + (static_cast<uint32_t>(idx) << 8);
        boss_st[i] = G.mem.ok(m, addr::MOBY_SIZE) ? static_cast<int>(G.mem.read_u8(m + addr::MOBY_STATE)) : -1;
    }
    // Count active enemies in the 5 unique arena groups (2=Trail, 3=Beam, 1=Ninja, 17=Gladiator, 7=Hover)
    const int grp_ids[5] = { 2, 3, 1, 17, 7 };
    int grp_alive[5] = {};
    int32_t last_g = G.mem.read_i32(addr::LAST_GROUP_ID_ADDR);
    for (int g = 0; g < 5; ++g) {
        int gid = grp_ids[g];
        if (gid < 0 || gid > last_g) continue;
        uint32_t list_ptr = G.mem.read_u32(addr::GROUP_MEMBERS_TBL + static_cast<uint32_t>(gid) * 4u);
        if (!G.mem.ok(list_ptr, 2)) continue;
        for (uint32_t k = 0; k < 64; ++k) {
            uint16_t v = G.mem.read_u16(list_ptr + k * 2u);
            uint32_t idx = v & 0x7FFFu;
            uint32_t m = mbase + (idx << 8);
            if (G.mem.ok(m, addr::MOBY_SIZE) && G.mem.read_u8(m + addr::MOBY_STATE) != 1u) {
                ++grp_alive[g];
            }
            if (v & 0x8000u) break;
        }
    }
    int total_alive = grp_alive[0] + grp_alive[1] + grp_alive[2] + grp_alive[3] + grp_alive[4] +
                      (boss_st[0] != 1 ? 1 : 0) + (boss_st[1] != 1 ? 1 : 0) + (boss_st[2] != 1 ? 1 : 0);
    double avg_ms = G.frame_ms_count > 0 ? (G.frame_ms_sum / G.frame_ms_count) : 0.0;
    double fps = avg_ms > 0.0 ? (1000.0 / avg_ms) : 0.0;
    log_info("TEST arena_stats r=%u ctrl_st=%u cages=[%d,%d,%d,%d,%d,%d] hatch=%d alive=%d(tr=%d,bm=%d,nj=%d,gl=%d,hv=%d) bosses=[%d,%d,%d] fps=%.1f avg=%.2fms max=%.2fms",
             static_cast<unsigned>(G.ctrl_round) + 1u, static_cast<unsigned>(G.ctrl_state),
             sp_st[0], sp_st[1], sp_st[2], sp_st[3], sp_st[4], sp_st[5], sp_st[6],
             total_alive, grp_alive[0], grp_alive[1], grp_alive[2], grp_alive[3], grp_alive[4],
             boss_st[0], boss_st[1], boss_st[2], fps, avg_ms, G.frame_ms_max);
    G.frame_ms_sum = 0.0;
    G.frame_ms_max = 0.0;
    G.frame_ms_count = 0;
}
#endif

void sync_round_patch() {
    if (!G.in_level7) return;
    ChallengeSlot slot = (G.run.active && G.run.is_modded) ? G.run.slot : G.selected;
    if (G.mode == ArenaMode::Modded && G.mod &&
        (slot == SLOT_STERNALJET_GAUNT || is_standard_challenge(slot))) {
        if (G.gauntlet_buf == 0) {
            G.gauntlet_buf = G.mod->guest_block("uya_gauntlet_data", 4096, 16);
            log_info("Allocated guest_block uya_gauntlet_data at %08x", G.gauntlet_buf);
        }
        if (slot == SLOT_STERNALJET_GAUNT) {
            if (G.gauntlet_rounds.empty()) {
                G.gauntlet_rounds = generate_gauntlet_100(G.frame ^ 0x57E21E71u);
            }
            G.round_patch.apply_gauntlet_100(G.mem, G.gauntlet_buf, G.gauntlet_rounds);
        } else {
            G.round_patch.apply_standard_25(G.mem, G.gauntlet_buf);
        }
    } else {
        G.round_patch.restore(G.mem);
    }
}


int32_t award_mod_bolts(int32_t payout) {
    int32_t current = G.mem.read_i32(addr::PLAYER_BOLTS);
    int32_t award = limited_award(current, payout);
    if (award > 0) G.mod->bolts(award);
    if (G.mem.read_i32(addr::PLAYER_BOLTS) > GAME_MAX_BOLTS)
        G.mem.write_i32(addr::PLAYER_BOLTS, GAME_MAX_BOLTS);
    return award;
}


// Native arena footer. The game owns all five text widgets and destroys them with the menu.
struct FooterState {
    static constexpr uint32_t POOL_LO = 0x0021E000u;
    static constexpr uint32_t POOL_HI = 0x00232000u;
    uint32_t vtable = 0;
    static constexpr uint32_t STR = 0x900u;
    struct Item {
        uint32_t elem = 0;
        uint32_t original = 0;
        std::array<uint32_t, 5> saved{}; // x, width, height, scale_x, scale_y
    };
    std::array<Item, 3> base{};
    std::array<uint32_t, 2> extra{};
    std::array<uint32_t, 3> texts{};
    uint32_t text_anchor = 0;
    uint32_t last_scan = 0;
    bool scanned = false;
    bool full_scanned = false;
    bool create_failed = false;
    int last_layout = -1;
};
FooterState footer;

constexpr uint32_t FOOTER_FIELDS[5] = {0x10u, 0x18u, 0x1Cu, 0x5Cu, 0x60u};
uint32_t footer_str(int i) { return G.guest_str_buf + FooterState::STR + static_cast<uint32_t>(i) * 0x80u; }

void footer_write(int i, const std::string& s) {
    uint32_t p = footer_str(i);
    if (!G.mem.ok(p, 0x80u)) return;
    size_t n = std::min<size_t>(s.size(), 0x7Fu);
    for (size_t j = 0; j < n; ++j) G.mem.write_u8(p + static_cast<uint32_t>(j), static_cast<uint8_t>(s[j]));
    G.mem.write_u8(p + static_cast<uint32_t>(n), 0);
}

std::string footer_read(uint32_t p) {
    std::string s;
    for (uint32_t i = 0; p && i < 0x7F; ++i) {
        uint8_t c = G.mem.read_u8(p + i);
        if (!c) break;
        s.push_back(static_cast<char>(c));
    }
    return s;
}

bool footer_valid(uint32_t e) {
    return footer.vtable != 0 && e >= 0x00100000u && e < 0x02000000u &&
           G.mem.ok(e, 0x64u) && G.mem.read_u32(e + 8u) == footer.vtable;
}

bool footer_base_valid(int i) {
    const auto& it = footer.base[i];
    if (!footer_valid(it.elem)) return false;
    uint32_t t = G.mem.read_u32(it.elem + 0x3Cu);
    float y = G.mem.read_f32(it.elem + 0x14u);
    return (t == it.original || t == footer_str(i)) && y > 0.90f && y < 0.96f;
}

bool footer_extra_valid(int i) {
    uint32_t e = footer.extra[i];
    return footer_valid(e) && (G.mem.read_u32(e + 0x3Cu) == footer_str(3 + i) ||
                               G.mem.read_u32(e + 0x3Cu) == footer_str(5));
}

template<class T>
T footer_fn(const char* name, const char* alias, uint32_t level7_address) {
    if (!G.api) return nullptr;
    void* p = nullptr;
    if (G.api->function) {
        p = G.api->function(name);
        if (!p && alias) p = G.api->function(alias);
    }
    if (!p && G.api->function_at) p = G.api->function_at(level7_address);
    return reinterpret_cast<T>(p);
}

bool footer_find_texts() {
    uint32_t anchor = G.native_menu.saved_texts[0].entry_addr;
    if (!anchor || !G.mem.ok(anchor, 16)) return false;
    if (footer.text_anchor == anchor && footer.texts[0] && footer.texts[1] && footer.texts[2]) return true;
    auto plausible = [](uint32_t a) {
        if (!G.mem.ok(a, 16)) return false;
        uint32_t p = G.mem.read_u32(a);
        int32_t k = G.mem.read_i32(a + 4u);
        return G.mem.ok(p, 1) && k > 0 && k <= 0x20000;
    };
    uint32_t start = anchor;
    for (int n = 0; n < 12000 && start >= addr::RAM_LOW + 16u && plausible(start - 16u); ++n) start -= 16u;
    footer.texts = {};
    const int32_t keys[3] = {0x124, 0xC96, 0x177};
    for (uint32_t n = 0; n < 12000u; ++n) {
        uint32_t a = start + n * 16u;
        if (!plausible(a)) break;
        int32_t k = G.mem.read_i32(a + 4u);
        for (int i = 0; i < 3; ++i)
            if (k == keys[i] && !footer.texts[i]) footer.texts[i] = G.mem.read_u32(a);
    }
    footer.text_anchor = anchor;
    return footer.texts[0] && footer.texts[1] && footer.texts[2];
}

void footer_scan(uint32_t lo, uint32_t hi) {
    for (uint32_t a = lo; a + 0x64u <= hi; a += 4u) {
        uint32_t t = G.mem.read_u32(a + 0x3Cu);
        if (!t) continue;
        bool wanted = t == footer.texts[0] || t == footer.texts[1] || t == footer.texts[2] ||
                      t == footer_str(3) || t == footer_str(4);
        if (!wanted) continue;
        // The method table differs between OpenRAC builds; identify text widgets by their layout.
        uint32_t vt = G.mem.read_u32(a + 8u);
        if (vt < 0x00100000u || vt >= 0x02000000u || (vt & 3u) != 0) continue;
        if ((G.mem.read_u32(a + 0x0Cu) & 0x40u) == 0) continue;
        float y = G.mem.read_f32(a + 0x14u);
        if (!(y > 0.90f && y < 0.96f)) continue;
        float x = G.mem.read_f32(a + 0x10u);
        if (!(x >= 0.0f && x <= 1.0f)) continue;
        if (t == footer.texts[0] || t == footer.texts[1] || t == footer.texts[2]) {
            if (!footer.vtable) footer.vtable = vt;
        }
        if (vt != footer.vtable) continue;
        for (int i = 0; i < 3; ++i) {
            if (!footer_base_valid(i) && t == footer.texts[i]) {
                auto& it = footer.base[i];
                it.elem = a;
                it.original = t;
                for (int f = 0; f < 5; ++f) it.saved[f] = G.mem.read_u32(a + FOOTER_FIELDS[f]);
                footer.create_failed = false;
            }
        }
        for (int i = 0; i < 2; ++i) {
            if (!footer_extra_valid(i) && t == footer_str(3 + i)) footer.extra[i] = a;
        }
    }
}

void footer_set(uint32_t e, uint32_t text, float x, float sx, float sy) {
    G.mem.write_u32(e + 0x3Cu, text);
    G.mem.write_f32(e + 0x10u, x);
    G.mem.write_f32(e + 0x18u, sx);
    G.mem.write_f32(e + 0x1Cu, sy);
    G.mem.write_f32(e + 0x5Cu, sx);
    G.mem.write_f32(e + 0x60u, sy);
}

void restore_footer(int i) {
    if (!footer_base_valid(i)) return;
    const auto& it = footer.base[i];
    G.mem.write_u32(it.elem + 0x3Cu, it.original);
    for (int f = 0; f < 5; ++f) G.mem.write_u32(it.elem + FOOTER_FIELDS[f], it.saved[f]);
}

void restore_all_footer() {
    if (G.guest_str_buf) {
        for (int i = 0; i < 3; ++i) restore_footer(i);
        footer_write(5, "");
        for (int i = 0; i < 2; ++i)
            if (footer_extra_valid(i)) G.mem.write_u32(footer.extra[i] + 0x3Cu, footer_str(5));
    }
    footer.last_layout = -1;
}


std::string trim_text(std::string v) {
    size_t a = v.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = v.find_last_not_of(" \t\r\n");
    return v.substr(a, b - a + 1);
}

std::string upper_text(std::string v) {
    for (char& c : v) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return v;
}

std::string key_display(std::string key) {
    key = trim_text(key);
    if (key.size() == 4 && key.compare(0, 3, "Key") == 0) return key.substr(3);
    if (key.size() == 6 && key.compare(0, 3, "Digit") == 0) return key.substr(5);
    if (key == "MouseLeft") return "LMB";
    if (key == "MouseRight") return "RMB";
    if (key == "MouseMiddle") return "MMB";
    if (key == "MouseBack") return "M4";
    if (key == "MouseForward") return "M5";
    if (key == "ControlLeft" || key == "ControlRight") return "CTRL";
    if (key == "ShiftLeft" || key == "ShiftRight") return "SHIFT";
    if (key == "AltLeft" || key == "AltRight") return "ALT";
    if (key.compare(0, 5, "Arrow") == 0) return upper_text(key.substr(5));
    if (key.compare(0, 7, "Numpad") == 0) return "NUM" + key.substr(7);
    return upper_text(key);
}

std::vector<int> l3_key_binds;
std::string l3_keyboard_key();
std::string cached_l3_key() {
    static bool loaded = false;
    static uint32_t last = 0;
    static std::string key;
    if (!loaded || G.frame - last >= 30u) {
        key = l3_keyboard_key();
        loaded = true;
        last = G.frame;
    }
    return key;
}

std::string l3_keyboard_key() try {
    // OpenRAC's keyboard binding for pressing L3 (read only).
    std::string binding = "KeyC";
    l3_key_binds = {openrac_bind_from_name("KeyC")};
    std::string dir = G.mod ? G.mod->data_dir() : "";
    if (!dir.empty()) {
        auto base = std::filesystem::u8path(dir).parent_path().parent_path() / "controls";
        std::vector<std::pair<std::filesystem::path, std::string>> layers = {
            {base / "global.ini", "bind_l3"}, {base / "global.ini", "p1.bind_l3"},
            {base / "rac3.ini", "bind_l3"}, {base / "rac3.ini", "p1.bind_l3"}
        };
        for (const auto& layer : layers) {
            std::ifstream in(layer.first);
            std::string line;
            while (std::getline(in, line)) {
                size_t comment = line.find('#');
                if (comment != std::string::npos) line.resize(comment);
                size_t eq = line.find('=');
                if (eq == std::string::npos || trim_text(line.substr(0, eq)) != layer.second) continue;
                std::stringstream ss(line.substr(eq + 1));
                std::string part;
                std::vector<int> parsed;
                std::string first;
                bool none = false;
                while (std::getline(ss, part, ',')) {
                    part = trim_text(part);
                    if (part == "none") none = true;
                    int code = openrac_bind_from_name(part.c_str());
                    if (code > 0) {
                        parsed.push_back(code);
                        if (first.empty()) first = part;
                    }
                }
                if (!parsed.empty()) {
                    l3_key_binds = parsed;
                    binding = first;
                } else if (none) {
                    l3_key_binds.clear();
                    binding = "";
                }
            }
        }
    }
    return binding.empty() ? "UNBOUND" : key_display(binding);
} catch (...) {
    l3_key_binds = {openrac_bind_from_name("KeyC")};
    return "C";
}

std::string mode_prompt(bool retail) {
    static uint32_t last_frame = 0;
    static bool loaded = false;
    static std::string key;
    static std::string last_logged;
    int kind = 0;
    if (G.mod) G.mod->button_label(OPENRAC_PAD_CROSS, &kind);
    std::string prompt;
    if (kind == OPENRAC_BUTTONS_KEYS) {
        (void)last_frame;
        (void)loaded;
        key = cached_l3_key();
        prompt = key;
    } else {
        // UYA has only the left-stick glyph 0x18; no separate stick-click glyph.
        prompt = "\x18";
    }
    prompt += retail ? " MODDED" : " RETAIL";
    if (prompt != last_logged) {
        log_info("Mode prompt: device=%d keyboard_key=%s mode=%s", kind, kind == OPENRAC_BUTTONS_KEYS ? key.c_str() : "-", retail ? "Retail" : "Modded");
        last_logged = prompt;
    }
    return prompt;
}

void sync_native_footer() {
    if (!G.in_level7 || !G.guest_str_buf || !G.native_menu.snapshotted) return;
    if (G.term_state != 4 || G.run.active) {
        if (footer.last_layout != -1) restore_all_footer();
        return;
    }
    if (!footer_find_texts()) return;

    bool complete = footer_base_valid(0) && footer_base_valid(1) && footer_base_valid(2);
    if (!complete) {
        if (footer.scanned && G.frame - footer.last_scan < 10u) return;
        if (!footer_base_valid(0) && !footer_base_valid(1) && !footer_base_valid(2)) {
            footer.vtable = 0;
            footer.extra = {};
        }
        footer.scanned = true;
        footer.last_scan = G.frame;
        footer_scan(FooterState::POOL_LO, FooterState::POOL_HI);
        complete = footer_base_valid(0) && footer_base_valid(1) && footer_base_valid(2);
        if (!complete && !footer.full_scanned) {
            footer.full_scanned = true;
            footer_scan(0x00100000u, 0x02000000u);
            complete = footer_base_valid(0) && footer_base_valid(1) && footer_base_valid(2);
        }
        if (!complete) return;
        log_info("Native footer found: %08x %08x %08x", footer.base[0].elem, footer.base[1].elem, footer.base[2].elem);
    }

    bool retail = G.mode == ArenaMode::Retail;
    bool modifiers = !retail && G.menu_page == MenuPage::Modifiers;
    bool betting = !retail && G.menu_page == MenuPage::Bet;
    int layout = retail ? 0 : modifiers ? 2 : betting ? 3 : 1;
    footer_write(5, "");
    std::string toggle = mode_prompt(retail);
    footer_write(3, toggle);
    footer_write(4, "");

    // Extra entries are created through the game's GUI and attached to the same frame.
    if (!footer.create_failed) {
        using CreateFn = int32_t(*)(int32_t, int32_t, int32_t, float, float, float, float);
        using AddFn = int32_t(*)(int32_t, int32_t);
        for (int i = 0; i < 2; ++i) {
            if (footer_extra_valid(i)) continue;
            footer.extra[i] = 0;
            auto create = footer_fn<CreateFn>("func_L07_00513670", "func_L01_005148E8", 0x00513670u);
            auto add = footer_fn<AddFn>("func_L07_00512738", "func_L01_005139B0", 0x00512738u);
            if (!create || !add) {
                footer.create_failed = true;
                log_info("Native footer: create functions unavailable; combining existing entries");
                break;
            }
            uint32_t mid = footer.base[1].elem;
            int32_t id = 0x4700F0 + i;
            int32_t made = create(id, static_cast<int32_t>(footer_str(3 + i)),
                                  static_cast<int32_t>(G.mem.read_u32(mid + 0x50u)),
                                  0.5f, G.mem.read_f32(mid + 0x14u), 0.8f, 0.8f);
            int32_t added = made ? add(0x470001, id) : 0;
            uint32_t lo = std::min(FooterState::POOL_LO, mid);
            uint32_t hi = std::max(FooterState::POOL_HI, mid + 0x64u);
            for (uint32_t a = lo; a + 0x64u <= hi; a += 4u) {
                if (G.mem.read_u32(a + 8u) == footer.vtable &&
                    G.mem.read_u32(a + 0x3Cu) == footer_str(3 + i)) {
                    footer.extra[i] = a;
                    break;
                }
            }
            if (footer.extra[i]) {
                uint32_t e = footer.extra[i];
                G.mem.write_u32(e + 0x0Cu, G.mem.read_u32(mid + 0x0Cu));
                for (uint32_t off : {0x20u, 0x24u, 0x28u, 0x48u, 0x4Cu, 0x54u})
                    G.mem.write_u32(e + off, G.mem.read_u32(mid + off));
            }
            log_info("Native footer extra %d: created=%d added=%d elem=%08x", i, made, added, footer.extra[i]);
            if (!made || !added || !footer.extra[i]) {
                footer.create_failed = true;
                break;
            }
        }
    }

    const std::string select = footer_read(footer.base[0].original);
    const std::string vendor = footer_read(footer.base[1].original);
    const std::string cancel = footer_read(footer.base[2].original);
    bool separate = footer_extra_valid(0) && footer_extra_valid(1) && !footer.create_failed;

    auto put = [&](int i, const std::string& s, float x, float sx, float sy) {
        footer_write(i, s);
        footer_set(footer.base[i].elem, footer_str(i), x, sx, sy);
    };
    auto put_extra = [&](int i, bool show, float x, float sx, float sy) {
        if (footer_extra_valid(i))
            footer_set(footer.extra[i], show ? footer_str(3 + i) : footer_str(5), x, sx, sy);
    };

    // Longer rebound key names are scaled horizontally to stay inside the footer section.
    auto fit = [&](size_t capacity) -> float {
        float n = static_cast<float>(toggle.size());
        return n > static_cast<float>(capacity) ? static_cast<float>(capacity) / n : 1.0f;
    };
    if (modifiers || betting) {
        restore_all_footer();
        put(0, betting ? "\x10 PLACE BET" : "\x10 SELECT/TOGGLE", 0.1675f, betting ? 0.78f : 0.65f, 0.90f);
        put(1, "", 0.5f, 1.0f, 1.0f);
        put(2, "\x12 BACK", 0.8325f, 0.90f, 0.90f);
    } else {
        // SELECT | VENDOR, mode toggle | CANCEL in both Retail and Modded.
        restore_footer(0);
        restore_footer(2);
        put_extra(1, false, 0.5f, 0.8f, 0.8f);
        if (separate) {
            put(1, vendor, 0.400f, 0.78f, 0.90f);
            put_extra(0, true, 0.590f, 0.78f * fit(15), 0.90f);
        } else {
            put(1, vendor + "   " + toggle, 0.5f, 0.78f * fit(12), 0.88f);
        }
    }
    footer.last_layout = layout;
}

int tier_test_result = -1;
bool tier_refresh_pending = false;

// Separate mod-owned persistence; never stored on or written to a memory card.
struct TierState {
    bool loaded = false;
    bool writable = true;
    std::filesystem::path file;
    ModdedWinStore store;
    std::string profile;
    uint32_t completed_elem = 0;
    uint32_t completed_original = 0;
    uint32_t completed_vtable = 0;
    uint32_t last_scan = 0;
    bool scanned = false;
};
TierState tiers;

std::string tier_current_profile() {
    int slot = (G.mod && G.mod->has_api_11()) ? G.mod->save_slot_current() : -1;
    return slot >= 0 ? "slot" + std::to_string(slot) : "unsaved";
}

bool tier_save() {
    if (!tiers.loaded || !tiers.writable || tiers.file.empty()) return false;
    namespace fs = std::filesystem;
    fs::path tmp = tiers.file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) { log_info("WARN: could not write modded win counts"); return false; }
        out << tiers.store.serialize();
        out.close();
        if (!out) { log_info("WARN: could not write modded win counts"); return false; }
    }
#ifdef _WIN32
    bool ok = MoveFileExW(tmp.c_str(), tiers.file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code ec;
    fs::rename(tmp, tiers.file, ec);
    bool ok = !ec;
#endif
    if (!ok) log_info("WARN: could not replace modded win count file");
    return ok;
}

void tier_load() {
    if (tiers.loaded || !G.mod) return;
    tiers.loaded = true;
    std::string dir = G.mod->data_dir();
    if (dir.empty()) {
        tiers.writable = false;
        log_info("WARN: no mod data directory; modded win counts remain in memory");
        return;
    }
    tiers.file = std::filesystem::u8path(dir) / "modded_wins.txt";
    std::error_code ec;
    if (std::filesystem::exists(tiers.file, ec)) {
        std::ifstream in(tiers.file, std::ios::binary);
        std::ostringstream ss;
        if (in) ss << in.rdbuf();
        if (!in || !tiers.store.deserialize(ss.str())) {
            tiers.writable = false;
            log_info("WARN: modded win count file is unreadable; preserving it without changes");
        }
    } else if (ec) {
        tiers.writable = false;
        log_info("WARN: could not inspect modded win count file");
    }
    log_info("Modded win counts file: %s", dir.c_str());
}

void sync_tier_profile() {
    tier_load();
    std::string profile = tier_current_profile();
    bool changed = profile != tiers.profile;
    tiers.profile = profile;
    for (int i = 0; i < NUM_SLOTS; ++i)
        G.native_menu.records[i] = tiers.store.get(profile, i);
    if (changed) {
        log_info("Modded win counts profile -> %s", profile.c_str());
        tier_refresh_pending = true;
    }
}

ChallengeRecord tier_record(int slot, const std::string& profile = "") {
    tier_load();
    return tiers.store.get(profile.empty() ? tier_current_profile() : profile, slot);
}

void tier_record_clear(ChallengeSlot slot, const std::string& profile, double mult) {
    tier_load();
    std::string key = profile.empty() ? tier_current_profile() : profile;
    auto& r = tiers.store.profiles[key][static_cast<size_t>(slot)];
    record_modded_clear(r, mult, slot == SLOT_STERNALJET_GAUNT);
    bool saved = tier_save();
    log_info("Modded clear recorded: profile=%s slot=%d clears=%u repeats=%u best=%.4f best_r=%u saved=%d",
             key.c_str(), static_cast<int>(slot), r.clears, r.repeats, r.best_multiplier, r.best_round, saved ? 1 : 0);
    sync_tier_profile();
}

void tier_record_gauntlet_partial(const std::string& profile, int rounds_cleared) {
    if (rounds_cleared <= 0) return;
    tier_load();
    std::string key = profile.empty() ? tier_current_profile() : profile;
    auto& r = tiers.store.profiles[key][static_cast<size_t>(SLOT_STERNALJET_GAUNT)];
    record_gauntlet_partial(r, rounds_cleared);
    bool saved = tier_save();
    log_info("Gauntlet partial recorded: profile=%s cleared=%d best_r=%u partials=%u saved=%d",
             key.c_str(), rounds_cleared, r.best_round, r.partial_runs, saved ? 1 : 0);
    sync_tier_profile();
}

// --- A) Gauntlet crash-only resume persistence ---
std::filesystem::path gauntlet_resume_path(const std::string& profile = "") {
    if (!G.mod) return {};
    std::string dir = G.mod->data_dir();
    if (dir.empty()) return {};
    std::string key = profile.empty() ? tier_current_profile() : profile;
    return std::filesystem::u8path(dir) / ("gauntlet_resume_" + key + ".txt");
}

GauntletResumeData load_gauntlet_resume(const std::string& profile = "") {
    GauntletResumeData out{};
    auto p = gauntlet_resume_path(profile);
    if (p.empty()) return out;
    std::error_code ec;
    if (!std::filesystem::exists(p, ec)) return out;
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    if (!in) return out;
    ss << in.rdbuf();
    ResumeLoadStatus st = deserialize_gauntlet_resume(ss.str(), out);
    if (st != ResumeLoadStatus::Ok) {
        log_info("Gauntlet resume discarded: %s (format must be %d, mod %s)",
                 st == ResumeLoadStatus::BadFormat ? "different save-format version" : "unreadable",
                 RESUME_FORMAT_VERSION, MOD_VERSION_TAG);
        in.close();
        std::filesystem::remove(p, ec);
        return GauntletResumeData{};
    }
    if (!gauntlet_resume_version_compatible(out)) {
        log_info("Gauntlet resume discarded: mod version %s differs from %s",
                 out.mod_version.c_str(), MOD_VERSION_TAG);
        in.close();
        std::filesystem::remove(p, ec);
        return GauntletResumeData{};
    }
    return out;
}

void save_gauntlet_resume(const GauntletResumeData& d, const std::string& profile = "") {
    auto p = gauntlet_resume_path(profile);
    if (p.empty() || !d.valid || d.round_1based < 1) return;
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    auto tmp = p;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out << serialize_gauntlet_resume(d);
    }
    std::filesystem::rename(tmp, p, ec);
    if (ec) {
        std::filesystem::remove(p, ec);
        std::filesystem::rename(tmp, p, ec);
    }
    log_info("Gauntlet crash-resume saved: R%d (max=%d mods=0x%x r75bet=%d resumes=%d in_progress=%d)",
             d.round_1based, d.max_round_reached, static_cast<unsigned>(d.roulette_mods), d.r75_bet_all ? 1 : 0,
             d.resumes_used, d.in_progress ? 1 : 0);
}

void delete_gauntlet_resume(const std::string& profile = "");

GauntletResumeData make_resume_snapshot(int round_1based) {
    GauntletResumeData rd{};
    rd.valid = true;
    rd.round_1based = std::clamp(round_1based, 1, GAUNTLET_TOTAL_ROUNDS);
    rd.max_round_reached = std::max(G.run.max_round_reached, rd.round_1based);
    rd.roulette_mods = G.run.roulette_mods;
    rd.r75_bet_all = G.run.r75_bet_all;
    rd.rng_state = G.rng.state;
    rd.gauntlet_seed = G.gauntlet_seed;
    rd.resumes_used = std::clamp(G.run.resumes_used, 0, GAUNTLET_RESUME_LIMIT);
    rd.in_progress = true;
    rd.cleared_mult_sum = G.run.cleared_mult_sum;
    rd.cleared_mult_count = G.run.cleared_mult_count;
    return rd;
}

std::filesystem::path pending_bet_path() {
    if (!G.mod) return {};
    std::string dir = G.mod->data_dir();
    if (dir.empty()) return {};
    return std::filesystem::u8path(dir) / "don_pending_bet.txt";
}

void write_pending_bet(int32_t amount, const std::string& profile) {
    auto p = pending_bet_path();
    if (p.empty() || amount <= 0) return;
    PendingBetRecord rec{};
    rec.valid = true;
    rec.amount = amount;
    rec.timestamp = static_cast<int64_t>(std::time(nullptr));
    rec.profile = profile.empty() ? "unsaved" : profile;
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::ofstream out(p, std::ios::binary | std::ios::trunc);
    if (!out) return;
    out << serialize_pending_bet(rec);
    log_info("[DOUBLE OR NOTHING] Pending bet recorded: amount=%d profile=%s ts=%lld",
             amount, rec.profile.c_str(), static_cast<long long>(rec.timestamp));
}

void clear_pending_bet(const char* reason) {
    auto p = pending_bet_path();
    if (p.empty()) return;
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) {
        std::filesystem::remove(p, ec);
        log_info("[DOUBLE OR NOTHING] Pending bet cleared (%s)", reason ? reason : "resolved");
    }
}

void settle_pending_bet_if_unresolved() {
    if (G.don.run_active || G.bet_prepaid) return;
    auto p = pending_bet_path();
    if (p.empty()) return;
    std::error_code ec;
    if (!std::filesystem::exists(p, ec)) return;
    std::ifstream in(p, std::ios::binary);
    std::ostringstream ss;
    if (!in) return;
    ss << in.rdbuf();
    in.close();
    PendingBetRecord rec{};
    ResumeLoadStatus st = deserialize_pending_bet(ss.str(), rec);
    if (st != ResumeLoadStatus::Ok) {
        log_info("[DOUBLE OR NOTHING] Pending bet discarded: %s (format must be %d)",
                 st == ResumeLoadStatus::BadFormat ? "different save-format version" : "unreadable",
                 PENDING_BET_FORMAT_VERSION);
        std::filesystem::remove(p, ec);
        return;
    }
    std::string profile = tier_current_profile();
    if (rec.profile != profile) {
        log_info("[DOUBLE OR NOTHING] Pending bet profile %s does not match %s; left in place",
                 rec.profile.c_str(), profile.c_str());
        return;
    }
    int32_t before = G.mem.read_i32(addr::PLAYER_BOLTS);
    int32_t after = bolts_after_pending_bet_loss(before, rec.amount);
    int32_t deduct = before - after;
    if (deduct > 0 && G.mod) G.mod->bolts(-deduct);
    if (G.mem.read_i32(addr::PLAYER_BOLTS) < 0) G.mem.write_i32(addr::PLAYER_BOLTS, 0);
    log_info("[DOUBLE OR NOTHING] Unresolved pending bet settled as loss: amount=%d deducted=%d bolts_before=%d bolts_after=%d profile=%s ts=%lld",
             rec.amount, deduct, before, G.mem.read_i32(addr::PLAYER_BOLTS), rec.profile.c_str(),
             static_cast<long long>(rec.timestamp));
    std::filesystem::remove(p, ec);
}

void settle_resume_cap_if_exhausted() {
    GauntletResumeData rd = load_gauntlet_resume();
    if (!rd.valid || !rd.in_progress) return;
    if (rd.resumes_used < GAUNTLET_RESUME_LIMIT) return;
    int cleared = std::max(0, rd.round_1based - 1);
    double avg = gauntlet_average_multiplier(rd.cleared_mult_sum, rd.cleared_mult_count);
    ChallengeRecord rec = tier_record(SLOT_STERNALJET_GAUNT);
    int32_t payout = 0;
    if (rd.r75_bet_all) {
        payout = 0;
        log_info("[STERNALJET GAUNTLET] Resume cap reached with R75 bet active; partial payout=0");
    } else {
        payout = compute_gauntlet_tiered_payout(cleared, avg, rec, false);
    }
    if (payout > 0) payout = award_mod_bolts(payout);
    if (cleared > 0 && !(rd.r75_bet_all)) tier_record_gauntlet_partial(tier_current_profile(), cleared);
    delete_gauntlet_resume();
    G.last_result_base = compute_gauntlet_payout(cleared, 1.0);
    G.last_result_mult = avg;
    G.last_result_final = payout;
    G.last_result_reason = format_payout_reason(SLOT_STERNALJET_GAUNT, G.last_result_base, avg, rec, cleared,
        rd.r75_bet_all ? ResultBet::Lost : ResultBet::None,
        !rd.r75_bet_all && payout < compute_gauntlet_tiered_payout(cleared, avg, rec, false));
    G.last_result_avg = true;
    G.last_result_resumes = rd.resumes_used;
    G.last_result_pending = true;
    log_info("[STERNALJET GAUNTLET] Resume cap exhausted (used=%d) at R%d cleared=%d avg=%.4f payout=%d",
             rd.resumes_used, rd.round_1based, cleared, avg, payout);
}

void delete_gauntlet_resume(const std::string& profile) {
    auto p = gauntlet_resume_path(profile);
    if (p.empty()) return;
    std::error_code ec;
    if (std::filesystem::exists(p, ec)) {
        std::filesystem::remove(p, ec);
        log_info("Gauntlet crash-resume deleted");
    }
    G.native_menu.gauntlet_resume_round = 0;
}

// --- B) Native UYA HUD readout & D) Native UYA clear results ---
constexpr uint32_t HUD_INFO_OFF = 0x1000u;
constexpr uint32_t RESULT_OFF   = 0x1100u;

void write_guest_buf_str(uint32_t off, const std::string& s, size_t max_len = 240) {
    if (!G.guest_str_buf) return;
    uint32_t dst = G.guest_str_buf + off;
    if (!G.mem.ok(dst, static_cast<uint32_t>(max_len + 1))) return;
    size_t n = std::min(s.size(), max_len);
    for (size_t i = 0; i < n; ++i)
        G.mem.write_u8(dst + static_cast<uint32_t>(i), static_cast<uint8_t>(s[i]));
    G.mem.write_u8(dst + static_cast<uint32_t>(n), 0);
}

void update_native_combat_hud() {
    if (!G.in_level7 || !G.run.active || !G.run.is_modded || !G.guest_str_buf) return;
    if (G.ctrl_state != 4u && G.ctrl_state != 5u) return;

    uint16_t mask = active_modifier_mask();
    double mult = compute_rigor_multiplier(mask);
    bool is_pts = (G.run.slot == SLOT_PAY_TO_SPRAY) ||
                  (G.run.slot == SLOT_STERNALJET_GAUNT && G.run.cur_special == SpecialRound::PayToSpray);
    bool splash = (G.run.roulette_splash_frames > 0) && (G.run.roulette_mods != MOD_NONE);
    if (G.run.roulette_splash_frames > 0 && G.ctrl_state == 5u) {
        --G.run.roulette_splash_frames;
    }
    std::string text = format_native_hud_readout(mask, mult, is_pts, G.run.pay_spray.pot, splash, G.run.roulette_mods);
    if (is_standard_challenge(G.run.slot) && G.ctrl_round < STANDARD_TOTAL_ROUNDS) {
        std::string round = "ROUND " + std::to_string(static_cast<int>(G.ctrl_round) + 1) + "/" +
                            std::to_string(STANDARD_TOTAL_ROUNDS);
        if (G.run.cur_special == SpecialRound::Flood) round += " - ARENA FLOOD";
        text = round + std::string(1, '\x01') + text;
    }
    if (text != G.run.last_hud_text || G.ctrl_state != G.run.last_hud_ctrl_state) {
        G.run.last_hud_text = text;
        G.run.last_hud_ctrl_state = G.ctrl_state;
        write_guest_buf_str(HUD_INFO_OFF, text);
        using GuiSetTextFn = void(*)(int32_t, uint32_t);
        static auto set_text = reinterpret_cast<GuiSetTextFn>(
            G.api && G.api->function ? (G.api->function("func_L01_00516FD8") ? G.api->function("func_L01_00516FD8") : G.api->function("gui_element_set_text")) : nullptr);
        if (set_text) {
            set_text(0x150007, G.guest_str_buf + HUD_INFO_OFF);
        }
    }
}

// Dedicated native Pay to Spray HUD, styled like the game's bolt counter.
// It only reads the challenge pot and never changes the player's bolts or the game's bolt HUD.
struct PotWidgets {
    static constexpr int32_t ROOT = 0x7A1000;
    static constexpr uint32_t STR = 0x1C00u;
    int32_t slot = -1;
    uint32_t vtable = 0;
    std::array<uint32_t, 3> text{};
    std::array<std::string, 3> last{};
    std::array<uint32_t, 3> colors{};
    bool active = false;
    bool failed = false;
    int retry = 0;
};
PotWidgets pot_ui;

uint32_t pot_str(int i) { return G.guest_str_buf + PotWidgets::STR + static_cast<uint32_t>(i) * 0x80u; }

template<class T>
T pot_fn(const char* name, const char* alias, uint32_t level7) {
    return footer_fn<T>(name, alias, level7);
}

bool pot_ui_valid() {
    if (!pot_ui.active || !G.guest_str_buf) return false;
    for (int i = 0; i < 3; ++i) {
        uint32_t e = pot_ui.text[i];
        if (!G.mem.ok(e, 0x64u) || G.mem.read_u32(e + 0x3Cu) != pot_str(i) ||
            G.mem.read_u32(e + 8u) != pot_ui.vtable) return false;
    }
    return true;
}

void pot_find_widgets(uint32_t lo, uint32_t hi) {
    for (uint32_t a = lo; a + 0x64u <= hi; a += 4u) {
        uint32_t t = G.mem.read_u32(a + 0x3Cu);
        if (t < pot_str(0) || t > pot_str(2)) continue;
        uint32_t vt = G.mem.read_u32(a + 8u);
        if (vt < 0x00100000u || vt >= 0x02000000u || (vt & 3u)) continue;
        if ((G.mem.read_u32(a + 0x0Cu) & 0x41u) != 0x41u) continue;
        for (int i = 0; i < 3; ++i) {
            if (t == pot_str(i)) {
                pot_ui.text[i] = a;
                pot_ui.vtable = vt;
            }
        }
    }
}

bool pot_create() {
    using ContainerFn = void(*)(int32_t);
    using TextFn = int32_t(*)(int32_t, int32_t, int32_t, float, float, float, float, float, float);
    using AddFn = int32_t(*)(int32_t, int32_t);
    using SlotFn = int32_t(*)(int32_t, int32_t);
    using SpriteFn = int32_t(*)(int32_t, int32_t, int32_t, float, float, float, float);
    using AlignFn = int32_t(*)(int32_t, int32_t, int32_t);
    auto container = pot_fn<ContainerFn>("gui_l01_container_create", "func_L01_00518D40", 0x00513AD8u);
    auto text = pot_fn<TextFn>("gui_text_create_shadowed", "func_L07_00513740", 0x00513740u);
    auto add = pot_fn<AddFn>("func_L07_00512738", "func_L01_005139B0", 0x00512738u);
    auto slot = pot_fn<SlotFn>("gui_slot_assign", "func_L07_00512460", 0x00512460u);
    auto sprite = pot_fn<SpriteFn>("gui_sprite_create", "func_L07_005137C0", 0x005137C0u);
    auto align = pot_fn<AlignFn>("gui_element_set_flags_level", "func_L01_00516B90", 0x00511928u);
    if (!container || !text || !add || !slot) {
        log_info("Pot HUD: native functions unavailable container=%d text=%d add=%d slot=%d",
                 container != nullptr, text != nullptr, add != nullptr, slot != nullptr);
        return false;
    }
    const std::string empty;
    for (int i = 0; i < 3; ++i) write_guest_buf_str(PotWidgets::STR + static_cast<uint32_t>(i) * 0x80u, empty, 0x7F);
    write_guest_buf_str(PotWidgets::STR, PayToSprayHud::pot_text(G.run.pay_spray.pot), 0x7F);
    container(PotWidgets::ROOT);
    // Prefer a high, unused root slot. The game only assigns a slot when it is empty.
    int32_t chosen = -1;
    for (int32_t s = 34; s >= 28; --s) {
        if (slot(s, PotWidgets::ROOT)) { chosen = s; break; }
    }
    if (chosen < 0) {
        log_info("Pot HUD: no free native root slot");
        return false;
    }
    pot_ui = PotWidgets{};
    pot_ui.slot = chosen;
    bool ok = true;
    const float ys[3] = {0.205f, 0.250f, 0.285f};
    for (int i = 0; i < 3; ++i) {
        float x = 0.885f;
        float scale = i == 0 ? 1.0f : 0.80f;
        int32_t color = static_cast<int32_t>(i == 1 ? PayToSprayHud::RED : PayToSprayHud::GOLD);
        int32_t made = text(PotWidgets::ROOT + 1 + i, static_cast<int32_t>(pot_str(i)), color,
                            x, ys[i], scale, scale, 0.005f, 0.005f);
        if (align) align(PotWidgets::ROOT + 1 + i, 2, 1);
        int32_t added = made ? add(PotWidgets::ROOT, PotWidgets::ROOT + 1 + i) : 0;
        ok = ok && made && added;
        pot_ui.colors[i] = static_cast<uint32_t>(color);
    }
    if (sprite) {
        if (sprite(PotWidgets::ROOT + 4, 0x806EC8FF, 0xED26, 0.9340f, 0.2315f, 0.050f, 0.0615f))
            add(PotWidgets::ROOT, PotWidgets::ROOT + 4);
    }
    pot_find_widgets(FooterState::POOL_LO, FooterState::POOL_HI);
    if (!pot_ui.text[0] || !pot_ui.text[1] || !pot_ui.text[2])
        pot_find_widgets(0x000A0000u, 0x02000000u);
    pot_ui.active = true;
    pot_ui.last[0] = PayToSprayHud::pot_text(G.run.pay_spray.pot);
    log_info("Pot HUD: created=%d slot=%d text=%08x,%08x,%08x align=%d",
             ok && pot_ui_valid(), chosen, pot_ui.text[0], pot_ui.text[1], pot_ui.text[2], align != nullptr);
    if (!ok || !pot_ui_valid()) {
        using ReleaseFn = int32_t(*)(int32_t);
        auto release = pot_fn<ReleaseFn>("gui_slot_release", "func_L01_00517918", 0x005126B0u);
        if (release && chosen >= 0) release(chosen);
        pot_ui = PotWidgets{};
        return false;
    }
    return true;
}

void pot_remove() {
    if (pot_ui.active && pot_ui.slot >= 0 && pot_ui_valid()) {
        using ReleaseFn = int32_t(*)(int32_t);
        using FlagsFn = int32_t(*)(int32_t, int32_t, int32_t);
        auto flags = pot_fn<FlagsFn>("gui_element_set_flags", "func_L01_00516AA0", 0x00511838u);
        auto release = pot_fn<ReleaseFn>("gui_slot_release", "func_L01_00517918", 0x005126B0u);
        if (release) release(pot_ui.slot);
        else if (flags) flags(PotWidgets::ROOT, 1, 0);
    }
    pot_ui = PotWidgets{};
}

void sync_pot_hud() {
    bool show = G.in_level7 && G.guest_str_buf && G.run.active && G.run.is_modded &&
                G.mode == ArenaMode::Modded && G.run.slot == SLOT_PAY_TO_SPRAY &&
                G.run.pay_spray.active && G.run.pay_spray.standard_25;
    if (!show) {
        if (pot_ui.active || pot_ui.failed) pot_remove();
        return;
    }
    if (pot_ui.active && !pot_ui_valid()) {
        log_info("Pot HUD: native widgets disappeared; recreating");
        pot_ui = PotWidgets{};
    }
    if (!pot_ui.active) {
        if (G.ctrl_state < 4u) { G.run.pot_hud.tick(); return; }
        if (pot_ui.failed) {
            G.run.pot_hud.tick();
            if (--pot_ui.retry > 0) return;
        }
        if (!pot_create()) {
            pot_ui.failed = true;
            pot_ui.retry = 120;
            return;
        }
    }
    using TextFn = void(*)(int32_t, uint32_t);
    using ColorFn = int32_t(*)(int32_t, int32_t);
    auto set_text = pot_fn<TextFn>("func_L01_00516FD8", "gui_element_set_text", 0x00511D70u);
    auto set_color = pot_fn<ColorFn>("func_L01_005130C8", "gui_element_set_colour", 0x00511E50u);
    const auto& ps = G.run.pay_spray;
    auto& h = G.run.pot_hud;
    std::string lines[3] = {PayToSprayHud::pot_text(ps.pot), h.spent_text(), h.second_text(ps.pot, ps.start_pot)};
    uint32_t cols[3] = {PayToSprayHud::low(ps.pot, ps.start_pot) ? PayToSprayHud::ORANGE : PayToSprayHud::GOLD,
                        PayToSprayHud::RED, h.second_color(ps.pot, ps.start_pot)};
    if (ps.pot <= 0) cols[0] = PayToSprayHud::RED;
    for (int i = 0; i < 3; ++i) {
        if (lines[i] != pot_ui.last[i]) {
            write_guest_buf_str(PotWidgets::STR + static_cast<uint32_t>(i) * 0x80u, lines[i], 0x7F);
            if (set_text) set_text(PotWidgets::ROOT + 1 + i, pot_str(i));
            pot_ui.last[i] = lines[i];
        }
        if (cols[i] != pot_ui.colors[i]) {
            if (set_color) set_color(PotWidgets::ROOT + 1 + i, static_cast<int32_t>(cols[i]));
            pot_ui.colors[i] = cols[i];
        }
    }
    h.tick();
}

void sync_native_clear_results() {
    if (!G.in_level7 || !G.guest_str_buf) return;
    if (G.term_state == 7u && G.last_result_pending && G.term) {
        uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
        if (G.mem.ok(tv, 0x40u)) {
            int32_t shown = G.mem.read_i32(tv + 0x30u);
            if (shown >= 0 || G.last_result_avg) {
                if (shown >= 0) G.mem.write_i32(tv + 0x30u, G.last_result_final);
                if (G.native_menu.result_extra_text.entry_addr != 0) {
                    std::string line = format_clear_results(G.last_result_base, G.last_result_mult, G.last_result_final,
                                                            G.last_result_avg, G.last_result_resumes,
                                                            G.last_result_reason);
                    write_guest_buf_str(RESULT_OFF, line);
                    G.mem.write_u32(G.native_menu.result_extra_text.entry_addr, G.guest_str_buf + RESULT_OFF);
                    G.mem.write_u8(tv + 0x3Bu, 1u);
                }
            }
        }
    } else if (G.term_state != 7u && G.last_result_pending) {
        if (G.native_menu.result_extra_text.entry_addr != 0) {
            G.mem.write_u32(G.native_menu.result_extra_text.entry_addr, G.native_menu.result_extra_text.orig_str_ptr);
        }
        G.last_result_pending = false;
    }
}

void sync_locked_modifier_row() {
    if (!G.in_level7 || G.mode != ArenaMode::Modded || !G.native_menu.patched ||
        G.term_state != 4 || !G.term || G.run.active || !G.api || !G.api->function) return;
    using SetColourFn = int32_t(*)(int32_t, int32_t);
    static auto set_colour = reinterpret_cast<SetColourFn>(
        G.api->function("func_L01_005130C8") ? G.api->function("func_L01_005130C8") :
        G.api->function("gui_element_set_colour"));
    if (!set_colour) return;
    if (G.menu_page != MenuPage::Modifiers || G.selected != SLOT_AMMO_KARMA) return;
    int scroll = G.mem.read_u8(addr::ARENA_MENU_SCROLL);
    for (int r = 0; r < NUM_NATIVE_MODIFIERS; ++r) {
        if (modifier_allowed(SLOT_AMMO_KARMA, MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[r]].bit)) continue;
        int visible = r + 1 - scroll;
        // Same grey the native arena list uses for its dimmed rows.
        if (visible >= 0 && visible < 5)
            set_colour(0x470024 + visible, static_cast<int32_t>(0x80808080u));
    }
}

constexpr uint32_t COMPLETED_OFF = 0xC00u;

bool completed_valid() {
    uint32_t e = tiers.completed_elem;
    if (!e || !G.guest_str_buf || !G.mem.ok(e, 0x64u)) return false;
    uint32_t t = G.mem.read_u32(e + 0x3Cu);
    return G.mem.read_u32(e + 8u) == tiers.completed_vtable &&
           (t == tiers.completed_original || t == G.guest_str_buf + COMPLETED_OFF);
}

void restore_completed() {
    if (completed_valid() && G.mem.read_u32(tiers.completed_elem + 0x3Cu) == G.guest_str_buf + COMPLETED_OFF)
        G.mem.write_u32(tiers.completed_elem + 0x3Cu, tiers.completed_original);
}

void sync_completed() {
    if (!G.in_level7 || !G.guest_str_buf) return;
    if (G.mode != ArenaMode::Modded || !G.native_menu.patched || G.term_state != 4 || G.run.active) {
        restore_completed();
        return;
    }
    if (!completed_valid()) {
        tiers.completed_elem = 0;
        if (tiers.scanned && G.frame - tiers.last_scan < 10u) return;
        tiers.scanned = true;
        tiers.last_scan = G.frame;
        // Native Completed number is directly below the "Completed" label.
        uint32_t label = 0;
        for (uint32_t a = FooterState::POOL_LO; a + 0x64u <= FooterState::POOL_HI; a += 4u) {
            if (G.mem.read_u32(a + 0x3Cu) != 0x001E1708u) continue;
            uint32_t vt = G.mem.read_u32(a + 8u);
            if (vt < 0x00100000u || vt >= 0x02000000u || (vt & 3u)) continue;
            float x = G.mem.read_f32(a + 0x10u), y = G.mem.read_f32(a + 0x14u);
            if (std::fabs(x - 0.3958f) < 0.02f && std::fabs(y - 0.5856f) < 0.02f) {
                label = a;
                break;
            }
        }
        if (!label) return;
        tiers.completed_elem = label;
        tiers.completed_original = 0x001E1708u;
        tiers.completed_vtable = G.mem.read_u32(label + 8u);
        log_info("Native Completed widget found: %08x", label);
    }

    int slot = static_cast<int>(G.selected);
    if (G.menu_page == MenuPage::Challenges && G.term) {
        uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
        if (G.mem.ok(tv + 0x38u, 1)) {
            int row = G.mem.read_u8(tv + 0x38u);
            if (row >= addr::MOD_ROW_BASE && row < addr::MOD_ROW_BASE + NUM_SLOTS)
                slot = row - addr::MOD_ROW_BASE;
        }
    }
    if (slot < 0 || slot >= NUM_SLOTS) slot = 0;
    std::string text = std::to_string(G.native_menu.records[slot].clears);
    uint32_t dst = G.guest_str_buf + COMPLETED_OFF;
    for (size_t i = 0; i < text.size(); ++i)
        G.mem.write_u8(dst + static_cast<uint32_t>(i), static_cast<uint8_t>(text[i]));
    G.mem.write_u8(dst + static_cast<uint32_t>(text.size()), 0);
    G.mem.write_u32(tiers.completed_elem + 0x3Cu, dst);
}

void sync_native_menu(bool force_refresh = false, bool preserve_cursor = false) {
    enforce_modifier_lock();
    if (!G.in_level7 || !G.mod) return;
    if (G.guest_str_buf == 0) {
        G.guest_str_buf = G.mod->guest_block("uya_menu_strings", 8192, 16);
        log_info("Allocated guest_block uya_menu_strings at %08x", G.guest_str_buf);
    }
    if (!G.native_menu.snapshotted && G.guest_str_buf != 0) {
        bool ok = G.native_menu.init_snapshot(G.mem, G.guest_str_buf);
        log_info("NativeMenuPatcher snapshot ok=%d found_texts=%d/%d tbl=%08x r4_name=%d r4_desc=%d",
                 ok ? 1 : 0, G.native_menu.found_texts, NativeMenuPatcher::kTextSlots,
                 G.mem.read_u32(addr::TEXT_TABLE_PTR),
                 G.mem.read_i32(addr::ARENA_MENU_TABLE + 4u * addr::ARENA_MENU_STRIDE + 0x14u),
                 G.mem.read_i32(addr::ARENA_MENU_TABLE + 4u * addr::ARENA_MENU_STRIDE + 0x18u));
    }
    if (!G.native_menu.snapshotted) return;

    sync_tier_profile();
    if (tier_refresh_pending) {
        tier_refresh_pending = false;
        force_refresh = true;
    }
    if (G.mode == ArenaMode::Modded) {
        if (G.api && G.api->function) {
            using ChallengeModeFn = int32_t(*)();
            static auto challenge = reinterpret_cast<ChallengeModeFn>(G.api->function("func_L01_00417EA0"));
            G.native_menu.challenge_mode = challenge ? challenge() != 0 : false;
        }
        int32_t cur_bolts = G.mem.read_i32(addr::PLAYER_BOLTS);
        GauntletResumeData res = load_gauntlet_resume();
        bool offer = res.valid && res.in_progress && res.resumes_used < GAUNTLET_RESUME_LIMIT;
        G.native_menu.gauntlet_resume_round = offer ? res.round_1based : 0;
        G.native_menu.gauntlet_resumes_used = offer ? res.resumes_used : 0;
        G.native_menu.apply_modded(G.mem, G.player_mods, G.menu_page, G.selected, G.don.wager_pct(), cur_bolts);
    } else {
        G.menu_page = MenuPage::Challenges;
        G.native_menu.restore_retail(G.mem);
    }
    if (G.term != 0 && G.term_state == 4) {
        uint8_t saved_cur = G.mem.read_u8(addr::ARENA_MENU_CURSOR);
        uint8_t saved_scr = G.mem.read_u8(addr::ARENA_MENU_SCROLL);
        uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
        uint8_t saved_sel = G.mem.ok(tv + 0x39u, 1) ? G.mem.read_u8(tv + 0x38u) : static_cast<uint8_t>(addr::MOD_ROW_BASE);

        bool changed = G.native_menu.sync_open_menu_masks(G.mem, G.term, G.mode == ArenaMode::Modded, G.menu_page);
        if (preserve_cursor && !changed) {
            G.mem.write_u8(addr::ARENA_MENU_CURSOR, saved_cur);
            G.mem.write_u8(addr::ARENA_MENU_SCROLL, saved_scr);
            if (G.mem.ok(tv + 0x39u, 1)) G.mem.write_u8(tv + 0x38u, saved_sel);
        }
        if (G.mode == ArenaMode::Modded) {
            int32_t balance = G.mem.read_i32(addr::PLAYER_BOLTS);
            if (balance != G.last_menu_bolts) {
                if (G.last_menu_bolts != -1 && ((G.menu_page == MenuPage::Challenges && G.selected == SLOT_DOUBLE_NOTHING) || G.menu_page == MenuPage::Bet)) changed = true;
                G.last_menu_bolts = balance;
            }
        }
        if ((changed || force_refresh) && G.api && G.api->function) {
            using RefreshFn = void(*)(uint32_t);
            auto fn = reinterpret_cast<RefreshFn>(G.api->function("func_L07_003BFE70"));
            if (!fn) fn = reinterpret_cast<RefreshFn>(G.api->function("arena_menu_refresh"));
            if (fn) {
                fn(G.term);
                log_trace("Called native arena_menu_refresh(%08x)", G.term);
            } else {
                log_info("WARN: arena_menu_refresh symbol not found via api->function");
            }
        }
    }
}

void enforce_single_mod_payout() {
    if (!G.in_level7 || G.mode != ArenaMode::Modded || !G.native_menu.patched || !G.term) return;
    uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
    if (!G.mem.ok(tv, 0x40)) return;
    uint8_t row = G.mem.read_u8(tv + 0x38u);
    bool running = (G.run.active && G.run.is_modded);
    bool leaving_menu = G.term_state >= 5 && G.term_state <= 9
                        && row >= addr::MOD_ROW_BASE && row < addr::MOD_ROW_BASE + NUM_SLOTS;
    if (running || leaving_menu) {
        suppress_native_mod_prizes(G.mem);
    }
}

void sync_dev_menu_from_state() {
    enforce_modifier_lock();
    if (!G.api || !G.handle || G.api->api_minor < 28) return;
#if UYA_ARENA_DEV_HARNESS
    if (G.api->developer_menu_choice) {
        static const char* kModes[] = { "Retail (Vanilla)", "Modded" };
        G.api->developer_menu_choice(G.handle, ACT_MODE, kModes, 2, G.mode == ArenaMode::Modded ? 1 : 0);

        static const char* kSlots[NUM_SLOTS] = {
            CHALLENGE_DEFS[0].name,
            CHALLENGE_DEFS[1].name,
            CHALLENGE_DEFS[2].name,
            CHALLENGE_DEFS[3].name,
            CHALLENGE_DEFS[4].name,
        };
        G.api->developer_menu_choice(G.handle, ACT_CHALLENGE, kSlots, NUM_SLOTS, static_cast<int>(G.selected));
    }
    if (G.api->developer_menu_switch) {
        G.api->developer_menu_switch(G.handle, ACT_HUD_BADGES, G.hud_badges ? 1 : 0);
        for (int i = 0; i < NUM_MODIFIERS; ++i) {
            int on = (G.player_mods & MODIFIER_DEFS[i].bit) ? 1 : 0;
            G.api->developer_menu_switch(G.handle, ACT_MOD_BASE + static_cast<uint32_t>(i), on);
        }
    }
#endif
}

void poll_dev_menu() {
#if UYA_ARENA_DEV_HARNESS
    if (!G.api || !G.handle || !G.api->take_developer_menu_action) return;
    while (uint32_t act = G.api->take_developer_menu_action(G.handle)) {
        if (!G.api->developer_menu_value) continue;
        if (act == ACT_MODE) {
            int v = G.api->developer_menu_value(G.handle, ACT_MODE);
            G.mode = (v == 1) ? ArenaMode::Modded : ArenaMode::Retail;
            if (G.mode == ArenaMode::Retail) {
                G.karma.end();
                G.run.active = false;
            }
            sync_round_patch();
            sync_native_menu(true);
            log_info("Arena mode -> %s", G.mode == ArenaMode::Modded ? "Modded" : "Retail");
        } else if (act == ACT_CHALLENGE) {
            int v = G.api->developer_menu_value(G.handle, ACT_CHALLENGE);
            if (v >= 0 && v < NUM_SLOTS) {
                G.selected = static_cast<ChallengeSlot>(v);
                G.mode = ArenaMode::Modded;
                sync_round_patch();
                log_info("Selected challenge slot %d: %s", v, CHALLENGE_DEFS[v].name);
            }
        } else if (act == ACT_HUD_BADGES) {
            G.hud_badges = G.api->developer_menu_value(G.handle, ACT_HUD_BADGES) != 0;
        } else if (act >= ACT_MOD_BASE && act < ACT_MOD_BASE + static_cast<uint32_t>(NUM_MODIFIERS)) {
            int idx = static_cast<int>(act - ACT_MOD_BASE);
            int on = G.api->developer_menu_value(G.handle, act);
            if (on) G.player_mods = static_cast<uint16_t>(G.player_mods | MODIFIER_DEFS[idx].bit);
            else    G.player_mods = static_cast<uint16_t>(G.player_mods & ~MODIFIER_DEFS[idx].bit);
            sync_native_menu(true);
            sync_dev_menu_from_state();
            log_trace("Modifier %s -> %s", MODIFIER_DEFS[idx].name, on ? "ON" : "OFF");
        }
    }
#endif
}

// Draws a UYA-styled beveled gold-and-umber frame (matches Annihilation Nation UI chrome)
void draw_uya_box(const openrac_overlay* ov, float x, float y, float w, float h, uint32_t border_col) {
    ov->rect(ov->context, x - 1.0f, y - 1.0f, w + 2.0f, h + 2.0f, 0x261204E8u); // dark outer trim
    ov->rect(ov->context, x, y, w, h, border_col);                              // metallic gold bevel
    ov->rect(ov->context, x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f, 0x2D1805ECu); // warm espresso fill
    ov->rect(ov->context, x + 2.5f, y + 2.5f, w - 5.0f, 1.0f, 0xF5BE4855u);     // subtle top sheen
}

float ui_icon_width(const openrac_overlay* ov, float size) {
    float aspect = 16.0f / 9.0f;
    if (ov->size >= offsetof(openrac_overlay, aspect) + sizeof(ov->aspect) && ov->aspect > 0.1f)
        aspect = ov->aspect;
    return size / (aspect * 448.0f / 512.0f);
}

std::vector<int> modifier_list(uint16_t mask) {
    std::vector<int> list;
    for (int r = 0; r < NUM_NATIVE_MODIFIERS; ++r) {
        int i = NATIVE_MODIFIER_INDICES[r];
        if (mask & MODIFIER_DEFS[i].bit) list.push_back(i);
    }
    return list;
}

void on_overlay_draw(void*, const openrac_overlay* ov) {
    if (!ov || !G.hud_badges || !G.in_level7) return;
    if (G.mode != ArenaMode::Modded) return;

    const bool has_img = (ov->size >= offsetof(openrac_overlay, image) + sizeof(ov->image)) && ov->image != nullptr;

    // 1. Live combat HUD: compact medals-only strip (zero debug-font text!)
    if ((G.run.active && G.run.is_modded) || G.test_hud) {
        auto list = modifier_list(active_modifier_mask());
        if (list.empty()) return;
        const float icon = 28.0f;
        const float iw = ui_icon_width(ov, icon);
        const float gap = 4.0f;
        const int count = static_cast<int>(list.size());
        const float pad_x = 6.0f, pad_y = 4.0f;
        const float bw = pad_x * 2.0f + count * iw + (count - 1) * gap;
        const float bh = icon + pad_y * 2.0f;
        const float bx = 14.0f, by = 14.0f;
        draw_uya_box(ov, bx, by, bw, bh, 0xD89A2EFFu);
        for (int n = 0; n < count; ++n) {
            int i = list[n];
            float cx = bx + pad_x + n * (iw + gap) + iw * 0.5f;
            float cy = by + bh * 0.5f;
            if (has_img && G.uya_badge_ids[i] >= 0) {
                ov->image(ov->context, G.uya_badge_ids[i], cx, cy, icon, icon, 0.0f, 0xFFFFFFFFu);
            } else {
                ov->rect(ov->context, cx - iw * 0.5f, cy - icon * 0.5f, iw, icon, MODIFIER_DEFS[i].color_rgba);
            }
        }
        return;
    }

    // 2. Challenges / Modifiers menu: native UYA gold-beveled medals inside the empty rule-icons box (zero overlay text!)
    if (G.term_state == 4 && !G.run.active) {
        auto list = modifier_list(allowed_modifiers(G.selected, G.player_mods));
        if (list.empty()) return;
        int pages = (static_cast<int>(list.size()) + 2) / 3;
        int page = (pages > 1) ? static_cast<int>((G.frame / 180u) % static_cast<uint32_t>(pages)) : 0;
        int first = page * 3;
        int shown = std::min(3, static_cast<int>(list.size()) - first);
        for (int n = 0; n < shown; ++n) {
            int i = list[first + n];
            float icon = 35.0f;
            float cx = 98.0f + 75.0f * (n + 0.5f) / static_cast<float>(shown);
            float cy = 249.5f;
            if (has_img && G.uya_badge_ids[i] >= 0) {
                ov->image(ov->context, G.uya_badge_ids[i], cx, cy, icon, icon, 0.0f, 0xFFFFFFFFu);
            } else {
                float iw = ui_icon_width(ov, icon);
                ov->rect(ov->context, cx - iw * 0.5f, cy - icon * 0.5f, iw, icon, MODIFIER_DEFS[i].color_rgba);
            }
        }
    }
}

const char* page_name(MenuPage p) {
    return p == MenuPage::Modifiers ? "Modifiers" : p == MenuPage::Bet ? "Bet" : "Challenges";
}

int native_cursor_row() {
    if (!G.term) return -1;
    uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
    if (!G.mem.ok(tv, 0x40u)) return -1;
    int row = static_cast<int>(G.mem.read_u8(tv + 0x38u)) - addr::MOD_ROW_BASE;
    int count = menu_page_rows(G.menu_page, G.native_menu.page_challenge, G.native_menu.page_bolts);
    return row >= 0 && row < count ? row : -1;
}

void queue_confirm() {
    if (G.launch_locked || G.want_confirm || G.want_page_back) return;
    G.want_confirm = true;
    G.confirm_page = G.menu_page;
    G.confirm_row = native_cursor_row();
}

void change_menu_page(MenuPage page) {
    G.menu_page = page;
    sync_native_menu(true, false);
    if (G.term) {
        uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
        if (G.mem.ok(tv, 0x40u)) {
            int row = (page == MenuPage::Challenges && G.mode == ArenaMode::Modded) ? static_cast<int>(G.selected) : 0;
            G.mem.write_u8(addr::ARENA_MENU_CURSOR, static_cast<uint8_t>(row));
            G.mem.write_u8(addr::ARENA_MENU_SCROLL, static_cast<uint8_t>(std::max(0, row - 4)));
            G.mem.write_u8(tv + 0x38u, static_cast<uint8_t>(addr::MOD_ROW_BASE + row));
            sync_native_menu(true, true);
        }
    }
    log_info("Menu page -> %s challenge=%s", page_name(page), CHALLENGE_DEFS[G.selected].name);
}

bool launch_menu_challenge(int bet_tier = -1) {
    if (G.launch_locked || G.run.active || !G.term || !G.api || !G.api->function) return false;
    if (G.mem.read_u8(G.term + addr::MOBY_STATE) != 4) return false;
    using StartFn = void(*)(uint32_t);
    auto start = reinterpret_cast<StartFn>(G.api->function("func_L07_003BF5F0"));
    if (!start) {
        log_info("WARN: native arena start function unavailable");
        return false;
    }
    uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
    if (!G.mem.ok(tv, 0x40u)) return false;
    enforce_modifier_lock();
    int32_t bolts = G.mem.read_i32(addr::PLAYER_BOLTS);
    int32_t wager = 0;
    if (G.selected == SLOT_DOUBLE_NOTHING) {
        wager = wager_for_tier(bet_tier, bolts);
        if (wager <= 0 || wager != wager_for_tier(bet_tier, G.native_menu.page_bolts)) {
            log_info("[DOUBLE OR NOTHING] Bet rejected: tier=%d bolts=%d", bet_tier, bolts);
            sync_native_menu(true, true);
            return false;
        }
    }

    G.launch_locked = true;
    G.want_confirm = false;
    // Restore the challenge list first so the native starter reads the chosen challenge.
    change_menu_page(MenuPage::Challenges);
    G.mem.write_u8(tv + 0x38u, static_cast<uint8_t>(addr::MOD_ROW_BASE + static_cast<int>(G.selected)));
    sync_round_patch();
    if (bet_tier >= 0 && G.selected == SLOT_DOUBLE_NOTHING) {
        G.don.reset_run();
        G.don.tier_idx = bet_tier;
        wager = G.don.lock_wager(bolts);
        G.mod->bolts(-wager);
        G.bet_prepaid = true;
        write_pending_bet(wager, tier_current_profile());
        log_info("[DOUBLE OR NOTHING] WAGER LOCKED: pct=%d%% wager=%d bolts_before=%d bolts_after=%d",
                 G.don.wager_pct(), wager, bolts, G.mem.read_i32(addr::PLAYER_BOLTS));
    }
    start(G.term);
    // Calling the native starter directly skips arena_menu_input, whose return value (3)
    // tells class_message_screen_update to fade out and leave the menu game mode.
    if (G.mem.read_i32(addr::GAME_MODE_CURRENT) == 3) {
        uint8_t term_state = G.mem.read_u8(G.term + addr::MOBY_STATE);
        if (term_state == 5 || term_state == 6) {
            G.mem.write_i32(addr::PAUSE_MENU_EXIT_ACTION, 10);
            G.mem.write_u8(addr::ARENA_SCREEN_STATE, 2);
            G.mem.write_f32(addr::SCREEN_FADE_LEVEL, 1.0f);
            G.mem.write_u16(addr::ARENA_SCREEN_TIMER, 0);
            log_info("Closing arena menu for %s", CHALLENGE_DEFS[G.selected].name);
        }
    }
    log_info("Native challenge started: %s row=%d term_state=%u mask=0x%x",
             CHALLENGE_DEFS[G.selected].name, static_cast<int>(G.mem.read_u8(tv + 0x38u)),
             static_cast<unsigned>(G.mem.read_u8(G.term + addr::MOBY_STATE)), G.player_mods);
    return true;
}

void on_pad_cb(void*, int port, uint8_t* report, int size) {
    if (port != 0 || !report || size < 2) return;

    bool in_menu = G.in_level7 && G.term != 0 && (G.term_state == 3 || G.term_state == 4) && !G.run.active;
    // UYA's built-in keyboard layout sends no L3 in the single-player arena menu.
    // Apply OpenRAC's actual L3 keyboard binding there.
    bool key_down = false;
    static bool prev_key_down = false;
    if (in_menu && !G.launch_locked && G.api && G.api->input) {
        cached_l3_key();
        const openrac_input* in = G.api->input();
        if (in && in->focused && !in->overlay) {
            for (int code : l3_key_binds) {
                if (openrac_bind_held(in, code) || openrac_bind_pressed(in, code)) key_down = true;
            }
        }
    }
    bool key_pressed = key_down && !prev_key_down;
    prev_key_down = key_down;

    uint16_t btns = static_cast<uint16_t>(report[0]) | (static_cast<uint16_t>(report[1]) << 8);
    auto just_pressed = [&](uint16_t mask) {
        return ((G.prev_buttons & mask) != 0) && ((btns & mask) == 0);
    };
    if ((btns & 0x4000u) != 0) G.hold_cross = false;
    if ((btns & 0x1000u) != 0) G.hold_triangle = false;

    if (in_menu) {
        // L3 toggles Retail <-> Modded
        if (!G.launch_locked && (just_pressed(0x0002u) || key_pressed)) {
            G.want_toggle_mode = true;
        }
        if (G.mode == ArenaMode::Modded && G.native_menu.patched) {
            uint8_t live_term = G.mem.read_u8(G.term + addr::MOBY_STATE);
            if (just_pressed(0x1000u) && live_term == 4 && G.menu_page != MenuPage::Challenges && !G.launch_locked) {
                G.want_page_back = true;
                G.want_confirm = false;
                G.hold_triangle = true;
            }
            if (just_pressed(0x4000u) && live_term == 4) {
                queue_confirm();
                G.hold_cross = true;
            }
            report[1] = static_cast<uint8_t>(report[1] | 0x40u);
            if (G.menu_page != MenuPage::Challenges || G.launch_locked) {
                report[1] = static_cast<uint8_t>(report[1] | 0x10u | 0x80u);
            }
        }
    } else if (G.in_level7 && G.run.active && G.run.is_modded && G.run.slot == SLOT_STERNALJET_GAUNT &&
               G.run.cur_special == SpecialRound::Checkpoint && !G.run.r75_bet_all && !G.run.r75_cashed_out) {
        if (just_pressed(0x0800u)) G.want_r75_bet = true;     // R1 = Bet full pot
        if (just_pressed(0x0400u)) G.want_r75_cashout = true; // L1 = Cash out safely
    } else if (G.mask_tri_frames > 0) {
        --G.mask_tri_frames;
    }
    // A held confirmation or back button must not leak into the game after changing screens.
    if (G.hold_cross) report[1] = static_cast<uint8_t>(report[1] | 0x40u);
    if (G.hold_triangle) report[1] = static_cast<uint8_t>(report[1] | 0x10u);
    G.prev_buttons = btns;
}

#if UYA_ARENA_DEV_HARNESS
void load_test_script() {
    std::ifstream f("uya_overhaul_test.txt");
    if (!f) return;
    G.test_log = std::fopen("uya_overhaul_test.log", "w");
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ss(line);
        TestCmd c;
        if (!(ss >> c.frame >> c.op)) continue;
        int v = 0;
        while (ss >> v) c.args.push_back(v);
        G.test_cmds.push_back(c);
    }
    log_info("test_script loaded: %zu commands", G.test_cmds.size());
}

void run_test_cmd(const TestCmd& c) {
    auto arg = [&](size_t i, int d = 0) { return i < c.args.size() ? c.args[i] : d; };
    if (c.op == "mode") {
        G.mode = arg(0) ? ArenaMode::Modded : ArenaMode::Retail;
        if (G.mode == ArenaMode::Retail) { G.karma.end(); G.run.active = false; }
        sync_round_patch();
        sync_native_menu(true);
        sync_dev_menu_from_state();
        log_info("TEST mode=%s", G.mode == ArenaMode::Modded ? "Modded" : "Retail");
    } else if (c.op == "slot") {
        int s = std::clamp(arg(0), 0, NUM_SLOTS - 1);
        G.selected = static_cast<ChallengeSlot>(s);
        enforce_modifier_lock();
        sync_round_patch();
        sync_native_menu(true, true);
        sync_dev_menu_from_state();
        log_info("TEST slot=%d (%s)", s, CHALLENGE_DEFS[s].name);
    } else if (c.op == "mod") {
        G.player_mods = static_cast<uint16_t>(arg(0));
        enforce_modifier_lock();
        sync_native_menu(true);
        sync_dev_menu_from_state();
        log_info("TEST player_mods=0x%x rigor=%.2f", G.player_mods, compute_rigor_multiplier(G.player_mods));
    } else if (c.op == "karma_start") {
        G.mode = ArenaMode::Modded;
        G.selected = SLOT_AMMO_KARMA;
        enforce_modifier_lock();
        G.karma.begin(G.mem);
        sync_dev_menu_from_state();
        log_info("TEST karma_start active=%d", G.karma.active ? 1 : 0);
    } else if (c.op == "test_guns") {
        for (int id : {39, 47, 16}) {
            G.mem.write_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id), 1);
            G.mem.write_u8(addr::ITEM_WEAPON_ROWS + static_cast<uint32_t>(id), static_cast<uint8_t>(id));
            G.mem.write_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u, weapon_max_ammo(G.mem, id));
        }
        log_karma_ammo("TEST GUNS");
    } else if (c.op == "test_pickup") {
        for (int id : UYA_GUNS) {
            if (!G.mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id))) continue;
            G.mem.write_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u, weapon_max_ammo(G.mem, id));
        }
        int n = G.karma.enforce_ammo_ceiling(G.mem);
        log_info("TEST pickup clamped=%d", n);
        log_karma_ammo("PICKUP");
    } else if (c.op == "karma_end") {
        G.karma.end();
        log_info("TEST karma_end");
    } else if (c.op == "ammoset") {
        int id = arg(0), val = arg(1);
        if (id >= 0 && id < addr::ITEM_COUNT) {
            G.mem.write_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u, val);
            if (G.karma.active) G.karma.allowed_ammo[id] = val;
            log_info("TEST ammoset item %d = %d", id, val);
        }
    } else if (c.op == "karma_kill") {
        uint8_t w = static_cast<uint8_t>(arg(0, 39));
        auto r = G.karma.apply_kill_refill(G.mem, w);
        log_info("TEST karma_kill weapon=%u valid=%d refilled=%d", w, r.valid_kill ? 1 : 0, r.guns_refilled);
        log_info("TEST karma refill target=%d amount=%d", r.refilled_gun, r.refilled_amount);
        log_karma_ammo("TEST KILL");
    } else if (c.op == "karma_ammo") {
        std::string s;
        char b[32];
        for (int id : UYA_GUNS) {
            if (G.mem.read_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id))) {
                int32_t a = G.mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u);
                std::snprintf(b, sizeof(b), " %d:%d", id, a);
                s += b;
            }
        }
        log_info("TEST karma_ammo:%s", s.c_str());
    } else if (c.op == "win_test") {
        int ch = std::clamp(arg(0, 0), 0, addr::ARENA_WINS_COUNT - 1);
        uint32_t a = addr::ARENA_WINS_BASE + static_cast<uint32_t>(ch);
        uint8_t before = G.mem.read_u8(a);
        G.win_guard.snapshot(G.mem);
        G.mem.write_u8(a, static_cast<uint8_t>(before + 1));
        uint8_t bumped = G.mem.read_u8(a);
        bool restored = G.win_guard.enforce(G.mem);
        uint8_t after = G.mem.read_u8(a);
        G.win_guard.clear();
        log_info("TEST win_test chal=%d before=%u bumped=%u restored=%d after=%u", ch, before, bumped, restored ? 1 : 0, after);
    } else if (c.op == "hud") {
        G.test_hud = arg(0) != 0;
    } else if (c.op == "turbo_log") {
        G.test_turbo_log = arg(0) != 0;
        if (G.test_turbo_log && !G.turbo_log) {
            G.turbo_log = std::fopen("uya_turbo_trace.csv", "w");
            if (G.turbo_log) std::fprintf(G.turbo_log, "frame,state,type,timer,mode,x,y,z,target_in,speed_in,target_out,speed_out,boosted,held\n");
        }
        log_info("TEST turbo_log=%d", G.test_turbo_log ? 1 : 0);
    } else if (c.op == "turbo_reset") {
        // Test harness only: return to the arena position where this test began.
        const uint32_t body = G.mem.read_u32(addr::HERO_BODY_PTR);
        if (G.mem.ok(body, addr::MOBY_SIZE)) {
            if (!G.test_turbo_home_set || arg(0) == 1) {
                for (int i = 0; i < 3; ++i) G.test_turbo_home[i] = G.mem.read_f32(addr::HERO_POS + 4u * i);
                G.test_turbo_home_set = true;
            } else {
                G.turbo.restore(G.mem);
                for (int i = 0; i < 3; ++i) {
                    G.mem.write_f32(addr::HERO_POS + 4u * i, G.test_turbo_home[i]);
                    G.mem.write_f32(body + 0x10u + 4u * i, G.test_turbo_home[i]);
                }
                G.turbo = TurboState{};
            }
            log_info("TEST turbo_reset %d", arg(0));
        }
    } else if (c.op == "god") {
        G.test_god = arg(0) != 0;
        log_info("TEST god=%d", G.test_god ? 1 : 0);
} else if (c.op == "page") {
        change_menu_page(arg(0) == 2 ? MenuPage::Bet : arg(0) == 1 ? MenuPage::Modifiers : MenuPage::Challenges);
        log_info("TEST page=%s", page_name(G.menu_page));
    } else if (c.op == "press_r3") {
        log_info("TEST press_r3 ignored page=%s", page_name(G.menu_page));
    } else if (c.op == "press_x" || c.op == "press_tri" || c.op == "press_l3") {
        uint16_t button = c.op == "press_x" ? 0x4000u : c.op == "press_tri" ? 0x1000u : 0x0002u;
        uint8_t down[2] = {static_cast<uint8_t>(0xFFu & ~button), static_cast<uint8_t>(0xFFu & ~(button >> 8))};
        uint8_t up[2] = {0xFF, 0xFF};
        on_pad_cb(nullptr, 0, up, 2);
        on_pad_cb(nullptr, 0, down, 2);
        log_info("TEST %s page=%s row=%d masked=%02x%02x", c.op.c_str(), page_name(G.menu_page), native_cursor_row(), down[1], down[0]);
        on_pad_cb(nullptr, 0, up, 2);
    } else if (c.op == "cursor") {
        int r = std::clamp(arg(0), 0, NativeMenuPatcher::kMaxRows - 1);
        G.mem.write_u8(addr::ARENA_MENU_CURSOR, static_cast<uint8_t>(r));
        G.mem.write_u8(addr::ARENA_MENU_SCROLL, static_cast<uint8_t>(std::max(0, r - 4)));
        if (G.term) {
            uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
            if (G.mem.ok(tv + 0x39u, 1)) G.mem.write_u8(tv + 0x38u, static_cast<uint8_t>(addr::MOD_ROW_BASE + r));
        }
        sync_native_menu(true, true);
        } else if (c.op == "prizes") {
        log_info("TEST prizes challenge_mode=%d multiplier=%.3f karma=%d roulette=%d term=%u",
            G.native_menu.challenge_mode ? 1 : 0, compute_rigor_multiplier(G.player_mods),
            compute_bolt_bonus(CHALLENGE_DEFS[0], G.player_mods),
            compute_bolt_bonus(CHALLENGE_DEFS[1], G.player_mods), G.term_state);
        for (int j = 0; j < addr::ARENA_MENU_COUNT; ++j) {
            const uint8_t* v = G.native_menu.vanilla_table.data() + j * addr::ARENA_MENU_STRIDE;
            int32_t prize = 0; std::memcpy(&prize, v + 8, 4);
            uint32_t row = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(j) * addr::ARENA_MENU_STRIDE;
            log_info("TEST row=%d vanilla_kind=%u vanilla_prize=%d current_prize=%d wins=%u",
                j, v[0], prize, G.mem.read_i32(row+8), G.mem.read_u8(addr::ARENA_WINS_BASE+j));
        }
    } else if (c.op == "don_status") {
        std::string text;
        uint32_t at = G.guest_str_buf + 0x200u + 3u * 0x100u;
        for (uint32_t i = 0; G.guest_str_buf && i < 255; ++i) {
            uint8_t ch = G.mem.read_u8(at + i);
            if (!ch) break;
            text.push_back(static_cast<char>(ch));
        }
        log_info("TEST DON selected=%d tier=%d%% bolts=%d desc=%s", static_cast<int>(G.selected),
                 G.don.wager_pct(), G.mem.read_i32(addr::PLAYER_BOLTS), text.c_str());
    } else if (c.op == "set_test_bolts") {
        G.mem.write_i32(addr::PLAYER_BOLTS, arg(0));
    } else if (c.op == "tier_finish") {
        // Optional test script only: finish a simulated run through the normal payout path.
        int slot = std::clamp(arg(0, 0), 0, NUM_SLOTS - 1);
        if (!G.run.active && G.in_level7) {
            sync_tier_profile();
            G.run = RunState{};
            G.run.active = true;
            G.run.is_modded = true;
            G.run.slot = static_cast<ChallengeSlot>(slot);
            enforce_modifier_lock();
            G.run.profile = tiers.profile;
            G.run.pay_spray.begin(PAY_TO_SPRAY_POT);
            G.run.max_round_reached = std::max(1, arg(2, 100));
            G.run.r75_bet_all = arg(3, 0) != 0;
            if (slot == SLOT_DOUBLE_NOTHING) G.don.lock_wager(20000);
            tier_test_result = arg(1, 1);
        }
    } else if (c.op == "tier_status") {
        int row = -1;
        if (G.term) {
            uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
            if (G.mem.ok(tv + 0x38u, 1)) row = G.mem.read_u8(tv + 0x38u);
        }
        std::string completed = completed_valid() ? footer_read(G.mem.read_u32(tiers.completed_elem + 0x3Cu)) : "?";
        log_info("TEST tier profile=%s row=%d selected=%d completed=%s prize_text=%s mods=0x%x",
                 tiers.profile.c_str(), row, static_cast<int>(G.selected), completed.c_str(),
                 footer_read(0x001E1710u).c_str(), G.player_mods);
        for (int i = 0; i < NUM_SLOTS; ++i) {
            const auto& r = G.native_menu.records[i];
            log_info("TEST tier slot=%d clears=%u repeats=%u best=%.4f next=%d tier=%.2f",
                     i, r.clears, r.repeats, r.best_multiplier,
                     compute_tiered_bonus(CHALLENGE_DEFS[i], G.player_mods, r),
                     repeat_tier(r, compute_rigor_multiplier(allowed_modifiers(static_cast<ChallengeSlot>(i), G.player_mods))));
        }
    } else if (c.op == "jump_round") {
        int r1 = std::clamp(arg(0, 1), 1, GAUNTLET_TOTAL_ROUNDS);
        if (G.ctrl && G.ctrl_pv && G.api && G.api->function) {
            using ResetFn = void(*)(uint32_t);
            auto reset = reinterpret_cast<ResetFn>(G.api->function("func_L07_00331150"));
            if (!reset) reset = reinterpret_cast<ResetFn>(G.api->function("arena_reset"));
            if (reset) reset(G.ctrl);
            uint8_t prev = (r1 == 1) ? 0xFFu : static_cast<uint8_t>(r1 - 2);
            G.mem.write_u8(G.ctrl_pv + addr::CTRL_PV_ROUND, prev);
            G.mem.write_u8(G.ctrl + addr::MOBY_STATE, 7u);
            G.run.last_round = -1;
            G.run.flood_dispatched = false;
            G.run.boss_phase2_triggered = false;
            G.run.twins_seen_active = false;
            G.frame_ms_sum = 0.0; G.frame_ms_max = 0.0; G.frame_ms_count = 0;
            log_info("TEST jump_round -> R%d (prev=%u)", r1, static_cast<unsigned>(prev));
        }
    } else if (c.op == "flood_override") {
        G.debug_flood_ground = arg(0, 0);
        G.debug_flood_hover = arg(1, 0);
        log_info("TEST flood_override ground=%d hover=%d", G.debug_flood_ground, G.debug_flood_hover);
    } else if (c.op == "arena_stats") {
        log_arena_stats();
    } else if (c.op == "kill_boss") {
        int b = std::clamp(arg(0, 0), 0, 2);
        if (G.ctrl && G.ctrl_pv) {
            uint32_t mbase = level7_moby_base();
            int32_t idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_LONE_BOSS + static_cast<uint32_t>(b) * 4u);
            uint32_t m = mbase + (static_cast<uint32_t>(idx) << 8);
            if (G.mem.ok(m, addr::MOBY_SIZE)) {
                G.mem.write_u8(m + addr::MOBY_STATE, 1u);
                log_info("TEST kill_boss b=%d moby=%08x -> state=1", b, m);
            }
        }
    } else if (c.op == "clear_wave") {
        if (G.ctrl && G.api && G.api->function) {
            using RemoveFn = void(*)(uint32_t);
            auto rem = reinterpret_cast<RemoveFn>(G.api->function("func_L07_003311C8"));
            if (!rem) rem = reinterpret_cast<RemoveFn>(G.api->function("arena_enemies_remove_all"));
            if (rem) {
                rem(G.ctrl);
                log_info("TEST clear_wave: called arena_enemies_remove_all");
            }
        }
    } else if (c.op == "spray_equip") {
        int id = std::clamp(arg(0, 39), 1, addr::ITEM_COUNT - 1);
        if (id != WRENCH_ITEM_ID) {
            int32_t mx = weapon_max_ammo(G.mem, id);
            G.mem.write_u8(addr::ITEM_OWNED + static_cast<uint32_t>(id), 1);
            if (G.mem.read_u8(addr::ITEM_WEAPON_ROWS + static_cast<uint32_t>(id)) == 0)
                G.mem.write_u8(addr::ITEM_WEAPON_ROWS + static_cast<uint32_t>(id), static_cast<uint8_t>(id));
            mx = weapon_max_ammo(G.mem, id);
            if (arg(1, 1)) G.mem.write_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u, mx);
            G.mem.write_i32(addr::EQUIPPED_GUN, id);
        }
        using RequestFn = void(*)(int32_t);
        auto request = footer_fn<RequestFn>("hero_item_request", "func_L01_0044CD60", 0x0044A430u);
        if (request) request(id);
        else {
            G.mem.write_i32(addr::HERO + 0x25F8u, id);
        }
        log_info("TEST spray_equip id=%d request=%d held=%d equipped=%d ammo=%d max=%d", id, request != nullptr,
                 G.mem.read_i32(addr::HELD_ITEM), G.mem.read_i32(addr::EQUIPPED_GUN),
                 G.mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(id) * 4u), weapon_max_ammo(G.mem, id));
    } else if (c.op == "spray_status" || c.op == "spray_target") {
        uint32_t base = level7_moby_base();
        uint32_t best = 0;
        float best_d = 1e9f;
        const float hx=G.mem.read_f32(addr::HERO_POS), hy=G.mem.read_f32(addr::HERO_POS+4), hz=G.mem.read_f32(addr::HERO_POS+8);
        const int groups[5]={2,3,1,17,7};
        for (int g=0; g<5; ++g) {
            int gid=groups[g];
            if (gid > G.mem.read_i32(addr::LAST_GROUP_ID_ADDR)) continue;
            uint32_t list=G.mem.read_u32(addr::GROUP_MEMBERS_TBL+static_cast<uint32_t>(gid)*4u);
            if (!G.mem.ok(list,2)) continue;
            for (uint32_t k=0;k<64;++k) {
                uint16_t v=G.mem.read_u16(list+k*2u);
                uint32_t m=base+(static_cast<uint32_t>(v&0x7FFFu)<<8);
                if (G.mem.ok(m,addr::MOBY_SIZE)) {
                    uint8_t st=G.mem.read_u8(m+addr::MOBY_STATE);
                    uint32_t pv=G.mem.read_u32(m+addr::MOBY_PVARS);
                    uint32_t dr=G.mem.ok(pv,4)?G.mem.read_u32(pv):0;
                    float hp=G.mem.ok(dr,0x20)?G.mem.read_f32(dr+addr::DMGREC_HEALTH):0;
                    float dx=G.mem.read_f32(m+0x10)-hx,dy=G.mem.read_f32(m+0x14)-hy,dz=G.mem.read_f32(m+0x18)-hz;
                    float d=std::sqrt(dx*dx+dy*dy+dz*dz);
                    if (st>1 && st<0xFD && hp>0) {
                        if (c.op=="spray_status" && arg(0))
                            log_info("TEST enemy m=%08x class=%u state=%u mode=%x hp=%.1f dr=%08x weapon=%u pos=%.2f,%.2f,%.2f d=%.2f",
                                m,G.mem.read_u16(m+addr::MOBY_OCLASS),st,G.mem.read_u16(m+addr::MOBY_MODE),hp,dr,
                                G.mem.read_u8(dr+addr::DMGREC_WEAPON),G.mem.read_f32(m+0x10),G.mem.read_f32(m+0x14),G.mem.read_f32(m+0x18),d);
                        float score=d+(g==4?100.f:0.f);
                        if(score<best_d){best_d=score;best=m;}
                    }
                }
                if(v&0x8000u)break;
            }
        }
        if(c.op=="spray_target" && best) {
            float yaw=G.mem.read_f32(addr::HERO+0x98u);
            float dist=static_cast<float>(arg(0,40))/10.f;
            uint32_t body=G.mem.read_u32(addr::HERO_BODY_PTR);
            // Face the enemy, then put it a fixed distance in front at the hero's height.
            float dx=G.mem.read_f32(best+0x10)-hx, dy=G.mem.read_f32(best+0x14)-hy;
            if(std::abs(dx)+std::abs(dy)>0.01f) yaw=std::atan2(dy,dx);
            G.mem.write_f32(addr::HERO+0x98u,yaw);
            G.mem.write_f32(addr::HERO+0x1A0u,yaw);
            if(G.mem.ok(body,addr::MOBY_SIZE)) G.mem.write_f32(body+0xF8u,yaw);
            G.mem.write_f32(best+0x10,hx+std::cos(yaw)*dist);
            G.mem.write_f32(best+0x14,hy+std::sin(yaw)*dist);
            G.mem.write_f32(best+0x18,hz);
            uint32_t pv=G.mem.read_u32(best+addr::MOBY_PVARS);
            uint32_t dr=G.mem.ok(pv,4)?G.mem.read_u32(pv):0;
            if(arg(1,0)>0 && G.mem.ok(dr,4)) G.mem.write_f32(dr+addr::DMGREC_HEALTH,static_cast<float>(arg(1)));
            log_info("TEST spray_target enemy=%08x distance=%.1f yaw=%.2f hp=%.1f",best,dist,yaw,G.mem.ok(dr,4)?G.mem.read_f32(dr):0);
        } else {
            int id=G.mem.read_i32(addr::HELD_ITEM);
            const auto& ps=G.run.pay_spray;
            int ammo=(id>=0 && id<addr::ITEM_COUNT)?G.mem.read_i32(addr::ITEM_AMMO+static_cast<uint32_t>(id)*4u):0;
            log_info("TEST spray active=%d r=%d ctrl=%u pot=%d shots=%d spent=%d wrench=%d earned=%d bolts=%d held=%d equipped=%d ammo=%d/%d state=%d hud=%d popup=%d/+%d",
                G.run.active, G.ctrl_round+1,G.ctrl_state,ps.pot,ps.shots_fired,ps.bolts_spent,ps.wrench_kills,ps.bolts_earned,
                G.mem.read_i32(addr::PLAYER_BOLTS),id,G.mem.read_i32(addr::EQUIPPED_GUN),ammo,weapon_max_ammo(G.mem,id),
                G.mem.read_i32(addr::HERO_STATE),pot_ui_valid(),G.run.pot_hud.spent,G.run.pot_hud.gained);
            if(c.op=="spray_status" && arg(0)==2) {
                for(int gun:UYA_GUNS) {
                    if(G.mem.read_u8(addr::ITEM_OWNED+static_cast<uint32_t>(gun)))
                        log_info("TEST gun %d row=%u ammo=%d/%d",gun,G.mem.read_u8(addr::ITEM_WEAPON_ROWS+static_cast<uint32_t>(gun)),
                          G.mem.read_i32(addr::ITEM_AMMO+static_cast<uint32_t>(gun)*4u),weapon_max_ammo(G.mem,gun));
                }
            }
        }
    } else if (c.op == "spray_set_pot") {
        G.run.pay_spray.pot = std::clamp(arg(0),0,PAY_TO_SPRAY_POT_CAP);
        log_info("TEST spray_set_pot=%d",G.run.pay_spray.pot);
    } else if (c.op == "spray_finish") {
        if(G.ctrl && G.ctrl_pv && G.run.active) {
            G.mem.write_u8(G.ctrl_pv+addr::CTRL_PV_RESULT,static_cast<uint8_t>(arg(0,1)?0:1));
            G.mem.write_u8(G.ctrl+addr::MOBY_STATE,8u);
            log_info("TEST spray_finish win=%d",arg(0,1));
        }
    } else if (c.op == "status") {
        log_info("TEST status lvl7=%d mode=%s slot=%d term=%08x term_st=%u ctrl=%08x ctrl_st=%u karma=%d",
            G.in_level7 ? 1 : 0, G.mode == ArenaMode::Modded ? "Modded" : "Retail",
            static_cast<int>(G.selected), G.term, G.term_state, G.ctrl, G.ctrl_state, G.karma.active ? 1 : 0);
    }
}
#endif

#if !UYA_ARENA_DEV_HARNESS
void load_test_script() {}
#endif

void read_settings() {
    if (!G.mod) return;
    G.hud_badges = G.mod->setting<bool>("hud_badges");
    G.trace = G.mod->setting<bool>("trace");
}

void load_mod(openrac::Mod& mod) {
    if (mod.game() != "rac3") {
        throw openrac::Error("UYA Arena Overhaul is for Ratchet & Clank: Up Your Arsenal (rac3) only");
    }

    G.api = &mod.api();
    G.handle = mod.handle();
    G.mod = &mod;
    G.mem = OpenRacMemory(G.api->memory);
    read_settings();
    load_test_script();

    // Upload color-coded 48x48 arcade badges
    if (G.api->size >= offsetof(openrac_api, overlay_image_create) + sizeof(G.api->overlay_image_create) &&
        G.api->overlay_image_create) {
        for (int i = 0; i < badges::BADGE_COUNT; ++i) {
            openrac_overlay_image img{};
            img.size = sizeof(img);
            img.width = badges::BADGE_W;
            img.height = badges::BADGE_H;
            img.rgba = badges::ALL_BADGE_RGBA[i];
            img.flags = OPENRAC_OVERLAY_IMAGE_SMOOTH;
            G.badge_ids[i] = G.api->overlay_image_create(G.handle, &img);
        }
        for (int i = 0; i < NUM_MODIFIERS; ++i) {
            auto rgba = native_badges::render_modifier_badge(i);
            openrac_overlay_image img{};
            img.size = sizeof(img);
            img.width = native_badges::W;
            img.height = native_badges::H;
            img.rgba = rgba.data();
            img.flags = OPENRAC_OVERLAY_IMAGE_SMOOTH;
            G.uya_badge_ids[i] = G.api->overlay_image_create(G.handle, &img);
        }
    }

    // Register SVG touch icons & Developer Menu tab
    if (G.api->touch_icon) {
        for (int i = 0; i < badges::BADGE_COUNT; ++i) {
            G.api->touch_icon(G.handle, badges::ALL_BADGE_NAMES[i], badges::ALL_BADGE_SVGS[i]);
        }
    }
    sync_dev_menu_from_state();
#if UYA_ARENA_DEV_HARNESS
    if (G.api->developer_menu) {
        static const openrac_developer_menu_item kItems[] = {
            { "Arena Mode",              "L3", ACT_MODE,          "UYA Arena" },
            { "Mod Challenge",           "",   ACT_CHALLENGE,     "UYA Arena" },
            { "HUD & Menu Overlay",      "",   ACT_HUD_BADGES,    "UYA Arena" },
            { "Armored Foes [EXP] (x1.35)", "", ACT_MOD_BASE + 0, "Debuffs (Boost Bolts)" },
            { "Double Damage (x1.15)",      "", ACT_MOD_BASE + 1, "Debuffs (Boost Bolts)" },
            { "Low Ammo 2x (x1.15)",        "", ACT_MOD_BASE + 2, "Debuffs (Boost Bolts)" },
            { "One-Hit Death (x2.50)",      "", ACT_MOD_BASE + 8, "Debuffs (Boost Bolts)" },
            { "Turbo 1.4x (x0.90)",         "", ACT_MOD_BASE + 3, "Buffs (Lower Bolts)" },
            { "Iron Ratchet 0.5x (x0.90)",  "", ACT_MOD_BASE + 4, "Buffs (Lower Bolts)" },
            { "Nano Leech +1HP (x0.90)",    "", ACT_MOD_BASE + 5, "Buffs (Lower Bolts)" },
            { "Heavy Hitter [EXP] (x0.85)", "", ACT_MOD_BASE + 6, "Buffs (Lower Bolts)" },
            { "Bottomless Ammo (x0.85)",    "", ACT_MOD_BASE + 7, "Buffs (Lower Bolts)" },
        };
        G.api->developer_menu(G.handle, "Arena Overhaul", kItems, sizeof(kItems) / sizeof(kItems[0]));
        sync_dev_menu_from_state();

        if (G.api->developer_menu_look) {
            openrac_developer_menu_look look{};
            look.size = sizeof(look);
            look.progress = -1.0f;
            look.icon = badges::ALL_BADGE_NAMES[badges::BADGE_MODDED_ARENA];
            G.api->developer_menu_look(G.handle, ACT_MODE, &look);
            for (int i = 0; i < NUM_MODIFIERS; ++i) {
                look.icon = badges::ALL_BADGE_NAMES[MODIFIER_DEFS[i].badge];
                G.api->developer_menu_look(G.handle, ACT_MOD_BASE + static_cast<uint32_t>(i), &look);
            }
        }
    }
#endif

    // Overlay over both gameplay and arena menu
    if (G.api->on_overlay_phases) {
        G.api->on_overlay_phases(G.handle, on_overlay_draw, nullptr, OPENRAC_OVERLAY_PLAYING | OPENRAC_OVERLAY_MENU);
    }

    if (G.api->on_pad) {
        G.api->on_pad(G.handle, on_pad_cb, nullptr);
    }

    if (G.api->on_settings) {
        G.api->on_settings(G.handle, [](void*) { read_settings(); }, nullptr);
    }

    // --- RAC3 Hooks ---

    // 1. Incoming damage (uses actual health delta, NOT reported amount)
    mod.hook<openrac::rac3::Hero_TakeDamage>([](auto original, int32_t amount) {
        if (!G.in_level7 || G.mode == ArenaMode::Retail) {
            original(amount);
            return;
        }
#if UYA_ARENA_DEV_HARNESS
        if (G.test_god) {
            // Test-only god mode: one-hit roulette kills inside the damage call, before the
            // end-of-frame health restore, so skip the hit entirely.
            return;
        }
#endif
        int32_t before = G.mem.read_i32(addr::HERO_HEALTH);
        original(amount);
        int32_t after = G.mem.read_i32(addr::HERO_HEALTH);
        uint16_t mask = active_modifier_mask();
        int32_t adjusted = adjust_health_after_damage(before, after, mask);
        if (adjusted != after) {
            G.mem.write_i32(addr::HERO_HEALTH, adjusted);
            log_trace("take_damage delta %d -> hp %d -> %d (mask 0x%x)", before - after, after, adjusted, mask);
        }
    });

    // 2. Weapon ammo consumption (Bottomless & Low Ammo, plus Ammo Karma tracking)
    mod.hook<openrac::rac3::Weapon_TakeAmmo>([](auto original, int32_t item, int32_t amount) -> int32_t {
        if (!G.in_level7 || G.mode == ArenaMode::Retail) {
            return original(item, amount);
        }
        uint16_t mask = active_modifier_mask();
        const bool karma_run = G.run.active && G.run.is_modded && G.run.slot == SLOT_AMMO_KARMA;
        if ((mask & MOD_BOTTOMLESS) != 0 && !karma_run) {
            charge_pay_to_spray(item, amount, 1);
            return 1;
        }
        int32_t resolved = (item < 0) ? G.mem.read_i32(addr::HELD_ITEM) : item;
        int32_t eff_amount = ((mask & MOD_LOW_AMMO) != 0 && amount > 0) ? (amount * 2) : amount;
        int32_t r = original(item, eff_amount);
        charge_pay_to_spray(item, amount, r);
        if (G.karma.active && resolved >= 0 && resolved < addr::ITEM_COUNT) {
            int32_t now = G.mem.read_i32(addr::ITEM_AMMO + static_cast<uint32_t>(resolved) * 4u);
            G.karma.note_ammo_spent(resolved, now);
        }
        return r;
    });

    // 3. Weapon ammo addition (blocked during Ammo Karma!)
    mod.hook<openrac::rac3::Weapon_AddAmmo>([](auto original, int32_t item, int32_t amount) -> int32_t {
        if (G.in_level7 && is_ammo_karma_active()) {
            log_trace("add_ammo BLOCKED (Ammo Karma) item %d amount %d", item, amount);
            return 0;
        }
        return original(item, amount);
    });

    // 4. Enemy death (Ammo Karma kill refill + Nano Leech)
    mod.hook<openrac::rac3::Moby_RecordDeath>([](auto original, uint32_t moby, int32_t hit, int32_t killer) {
        if (G.in_level7 && G.mode == ArenaMode::Modded) {
            if (G.karma.active) {
                auto res = G.karma.on_record_death(G.mem, moby);
                if (res.valid_kill) {
                    log_trace("Ammo Karma kill by %s (%u) -> refilled %d other guns (item %d, +%d)",
                              weapon_name(res.killer_weapon), res.killer_weapon, res.guns_refilled,
                              res.refilled_gun, res.refilled_amount);
                    log_karma_ammo("KILL");
                }
            }
            if (G.run.active && G.run.is_modded && G.run.pay_spray.active &&
                G.run.pay_spray.standard_25 && G.mem.ok(moby, addr::MOBY_SIZE)) {
#if UYA_ARENA_DEV_HARNESS
                {
                    uint32_t tp = G.mem.read_u32(moby + addr::MOBY_PVARS);
                    uint32_t td = G.mem.ok(tp, 4) ? G.mem.read_u32(tp) : 0;
                    log_trace("TEST death moby=%08x class=%u mode=%x weapon=%d hit=%d",
                        moby, G.mem.read_u16(moby + addr::MOBY_OCLASS), G.mem.read_u16(moby + addr::MOBY_MODE),
                        G.mem.ok(td, 0x20) ? static_cast<int>(G.mem.read_u8(td + addr::DMGREC_WEAPON)) : -1, hit);
                }
#endif
                uint16_t oclass = G.mem.read_u16(moby + addr::MOBY_OCLASS);
                uint16_t mode = G.mem.read_u16(moby + addr::MOBY_MODE);
                if (!(oclass >= addr::CLASS_CRATE_MIN && oclass <= addr::CLASS_CRATE_MAX) && (mode & 0x20u)) {
                    uint32_t pv = G.mem.read_u32(moby + addr::MOBY_PVARS);
                    uint32_t dr = G.mem.ok(pv, 4) ? G.mem.read_u32(pv) : 0;
                    if (G.mem.ok(dr, 0x20) && G.mem.read_u8(dr + addr::DMGREC_WEAPON) == WRENCH_ITEM_ID) {
                        int32_t bonus = G.run.pay_spray.on_kill(WRENCH_ITEM_ID);
                        G.run.pot_hud.gain(bonus, G.run.pay_spray.pot);
                        log_trace("[PAY TO SPRAY] wrench kill +%d pot=%d", bonus, G.run.pay_spray.pot);
                    }
                }
            }
            if ((active_modifier_mask() & MOD_NANO_LEECH) != 0 && G.mem.ok(moby, addr::MOBY_SIZE)) {
                uint16_t oclass = G.mem.read_u16(moby + addr::MOBY_OCLASS);
                uint16_t mode = G.mem.read_u16(moby + addr::MOBY_MODE);
                if (!(oclass >= addr::CLASS_CRATE_MIN && oclass <= addr::CLASS_CRATE_MAX) && (mode & 0x20u)) {
                    uint32_t pv = G.mem.read_u32(moby + addr::MOBY_PVARS);
                    uint32_t dr = G.mem.ok(pv, 4) ? G.mem.read_u32(pv) : 0;
                    if (G.mem.ok(dr, 0x20) && G.mem.read_u8(dr + addr::DMGREC_WEAPON) != 0xFFu) {
                        int32_t hp = G.mem.read_i32(addr::HERO_HEALTH);
                        int32_t max_hp = G.mem.read_i32(addr::HERO_MAX_HEALTH);
                        if (hp > 0 && max_hp > 0 && hp < max_hp) {
                            G.mem.write_i32(addr::HERO_HEALTH, hp + 1);
                        }
                    }
                }
            }
        }
        original(moby, hit, killer);
    });

    // --- Per-frame update ---
    mod.on_frame([] {
        ++G.frame;
        {
            auto now = std::chrono::steady_clock::now();
            if (G.has_frame_tp) {
                double ms = std::chrono::duration<double, std::milli>(now - G.last_frame_tp).count();
                G.frame_ms_sum += ms;
                if (ms > G.frame_ms_max) G.frame_ms_max = ms;
                ++G.frame_ms_count;
            }
            G.last_frame_tp = now;
            G.has_frame_tp = true;
        }
        poll_dev_menu();
        enforce_modifier_lock();

        int lvl = G.mod->loaded_level();
        if (lvl != addr::LEVEL_ANNIHILATION) {
            G.turbo = TurboState{};
            if (G.in_level7) {
                footer = FooterState{};
                pot_ui = PotWidgets{};
                tiers.completed_elem = 0;
                G.native_menu.restore_retail(G.mem);
                G.native_menu.reset();
                G.round_patch.restore(G.mem);
                if (G.don.run_active) {
                    int32_t lost = G.don.settle_loss();
                    if (lost > 0) log_info("[DOUBLE OR NOTHING] LOST: wager=%d reason=level_exit", lost);
                    clear_pending_bet("level_exit");
                }
                G.karma.end();
                G.win_guard.clear();
                G.run.active = false;
                G.launch_locked = false;
                G.bet_prepaid = false;
                G.want_confirm = false;
                G.want_page_back = false;
                G.menu_page = MenuPage::Challenges;
                G.in_level7 = false;
                G.moby_base = 0;
                G.ctrl = 0;
                G.term = 0;
            }
            return;
        }

        if (!G.in_level7) {
            G.in_level7 = true;
            G.moby_base = 0;
            G.ctrl = 0;
            G.term = 0;
            find_level7_mobys();
            sync_round_patch();
            sync_native_menu(false);
            G.pending_bet_checked = false;
            G.resume_cap_checked = false;
            log_info("Entered Annihilation Nation (level 7): ctrl %08x term %08x", G.ctrl, G.term);
        }

        if (!G.pending_bet_checked && G.term != 0 && G.term_state >= 1 && G.frame > 360) {
            G.pending_bet_checked = true;
            settle_pending_bet_if_unresolved();
        }
        if (!G.resume_cap_checked && G.term != 0 && G.term_state >= 1 && G.frame > 360) {
            G.resume_cap_checked = true;
            settle_resume_cap_if_exhausted();
        }
        find_level7_mobys();
        if (G.ctrl != 0 && G.mem.ok(G.ctrl, addr::MOBY_SIZE)) {
            G.ctrl_state = G.mem.read_u8(G.ctrl + addr::MOBY_STATE);
            if (G.mem.ok(G.ctrl_pv, 0xB0)) {
                G.ctrl_round = G.mem.read_u8(G.ctrl_pv + addr::CTRL_PV_ROUND);
                G.ctrl_result = G.mem.read_u8(G.ctrl_pv + addr::CTRL_PV_RESULT);
            }
        }
        if (G.term != 0 && G.mem.ok(G.term, addr::MOBY_SIZE)) {
            G.prev_term_state = G.term_state;
            G.term_state = G.mem.read_u8(G.term + addr::MOBY_STATE);
            if (G.term_state == 3 && G.prev_term_state != 3 && !G.run.active) {
                // Re-apply before arena_menu_open runs so header 0xC44 picks up our guest_block pointer!
                sync_native_menu(false);
            }
            if (G.term_state != 4 && G.prev_term_state == 4 && G.menu_page != MenuPage::Challenges) {
                G.menu_page = MenuPage::Challenges;
                sync_native_menu(false);
            }
            if (G.term_state == 4 && !G.run.active) {
                bool just_opened = (G.prev_term_state != 4);
                if (just_opened) {
                    G.menu_page = MenuPage::Challenges;
                    G.launch_locked = false;
                    G.want_confirm = false;
                    G.want_page_back = false;
                }
                sync_native_menu(just_opened, !just_opened);
                if (G.mode == ArenaMode::Modded && G.menu_page == MenuPage::Challenges && G.native_menu.patched) {
                    uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
                    if (G.mem.ok(tv + 0x39u, 1)) {
                        uint8_t sel_row = G.mem.read_u8(tv + 0x38u);
                        if (sel_row >= addr::MOD_ROW_BASE && sel_row < addr::MOD_ROW_BASE + NUM_SLOTS) {
                            ChallengeSlot ns = static_cast<ChallengeSlot>(sel_row - addr::MOD_ROW_BASE);
                            if (ns != G.selected) {
                                G.selected = ns;
                                enforce_modifier_lock();
                                sync_round_patch();
                                sync_dev_menu_from_state();
                            }
                        }
                    }
                }
            }
        }

        // L3 switches Retail/Modded; X selects, toggles or starts; Triangle goes back.
        if (G.want_toggle_mode) {
            G.want_toggle_mode = false;
            G.want_confirm = false;
            G.want_page_back = false;
            G.mode = (G.mode == ArenaMode::Modded) ? ArenaMode::Retail : ArenaMode::Modded;
            G.menu_page = MenuPage::Challenges;
            if (G.mode == ArenaMode::Retail) {
                if (G.don.run_active) {
                    int32_t lost = G.don.settle_loss();
                    if (lost > 0) log_info("[DOUBLE OR NOTHING] LOST: wager=%d reason=retail_toggle", lost);
                    clear_pending_bet("retail_toggle");
                }
                if (G.run.active && G.run.slot == SLOT_STERNALJET_GAUNT) {
                    delete_gauntlet_resume(G.run.profile);
                }
                G.karma.end();
                G.run.pay_spray.end();
                G.run.active = false;
            }
            sync_round_patch();
            if (G.mode == ArenaMode::Modded && G.term_state == 4) change_menu_page(MenuPage::Challenges);
            else sync_native_menu(true);
            sync_dev_menu_from_state();
            log_info("L3 toggled mode -> %s", G.mode == ArenaMode::Modded ? "Modded" : "Retail");
        }
        bool menu_ready = G.mode == ArenaMode::Modded && G.term && G.term_state == 4 &&
                          G.mem.read_u8(G.term + addr::MOBY_STATE) == 4 && !G.run.active && !G.launch_locked;
        if (G.want_page_back) {
            G.want_page_back = false;
            G.want_confirm = false;
            if (menu_ready && G.menu_page != MenuPage::Challenges) change_menu_page(MenuPage::Challenges);
        }
        if (G.want_confirm) {
            G.want_confirm = false;
            int row = G.confirm_row;
            MenuPage page = G.confirm_page;
            if (menu_ready && page == G.menu_page && row >= 0 &&
                row < menu_page_rows(page, G.selected, G.native_menu.page_bolts, G.native_menu.gauntlet_resume_round)) {
                if (page == MenuPage::Challenges) {
                    ChallengeSlot slot = static_cast<ChallengeSlot>(row);
                    if (slot < NUM_SLOTS && CHALLENGE_DEFS[slot].implemented) {
                        G.selected = slot;
                        enforce_modifier_lock();
                        sync_round_patch();
                        sync_dev_menu_from_state();
                        change_menu_page(MenuPage::Modifiers);
                    }
                } else if (page == MenuPage::Modifiers) {
                    if (G.selected == SLOT_STERNALJET_GAUNT && G.native_menu.gauntlet_resume_round >= 1) {
                        if (row == 0) {
                            G.pending_gauntlet_resume = load_gauntlet_resume();
                            if (G.pending_gauntlet_resume.valid &&
                                G.pending_gauntlet_resume.resumes_used >= GAUNTLET_RESUME_LIMIT) {
                                settle_resume_cap_if_exhausted();
                                G.pending_gauntlet_resume = GauntletResumeData{};
                                sync_native_menu(true, true);
                            } else if (G.pending_gauntlet_resume.valid) {
                                G.pending_gauntlet_resume.resumes_used =
                                    std::min(GAUNTLET_RESUME_LIMIT, G.pending_gauntlet_resume.resumes_used + 1);
                                G.pending_gauntlet_resume.in_progress = true;
                                save_gauntlet_resume(G.pending_gauntlet_resume);
                                log_info("Gauntlet RESUME selected -> R%d resumes_used=%d r75bet=%d",
                                         G.pending_gauntlet_resume.round_1based,
                                         G.pending_gauntlet_resume.resumes_used,
                                         G.pending_gauntlet_resume.r75_bet_all ? 1 : 0);
                                launch_menu_challenge();
                            }
                        } else if (row == 1) {
                            delete_gauntlet_resume();
                            G.pending_gauntlet_resume = GauntletResumeData{};
                            launch_menu_challenge();
                        }
                    } else if (row == 0) {
                        if (G.selected == SLOT_DOUBLE_NOTHING) change_menu_page(MenuPage::Bet);
                        else launch_menu_challenge();
                    } else if (G.selected != SLOT_MOD_ROULETTE && G.selected != SLOT_STERNALJET_GAUNT && row - 1 < NUM_NATIVE_MODIFIERS) {
                        const auto& d = MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[row - 1]];
                        G.player_mods = toggle_modifier(G.selected, G.player_mods, d.bit);
                        sync_native_menu(true, true);
                        sync_dev_menu_from_state();
                        log_info("Toggled modifier %s -> %s (mask=0x%x, rigor=%.2f)",
                                 d.name, (G.player_mods & d.bit) ? "ON" : "OFF",
                                 G.player_mods, compute_rigor_multiplier(G.player_mods));
                    }
                } else if (page == MenuPage::Bet) {
                    if (wager_for_tier(2, G.native_menu.page_bolts) <= 0) {
                        if (row == 1) change_menu_page(MenuPage::Challenges);
                        else log_info("[DOUBLE OR NOTHING] Not enough bolts; cannot start");
                    } else if (row == 3) {
                        change_menu_page(MenuPage::Challenges);
                    } else if (row < 3) {
                        launch_menu_challenge(row);
                    }
                }
            }
        }

        if (G.want_r75_bet) {
            G.want_r75_bet = false;
            G.run.r75_bet_all = true;
            if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                int r1 = static_cast<int>(G.ctrl_round) + 1;
                save_gauntlet_resume(make_resume_snapshot(r1), G.run.profile);
            }
            log_info("STERNALJET GAUNTLET R75 CHECKPOINT: Player BET FULL POT for 2x at Round 100!");
        }
        if (G.want_r75_cashout) {
            G.want_r75_cashout = false;
            G.run.r75_cashed_out = true;
            int32_t cash = compute_gauntlet_tiered_payout(75,
                              gauntlet_average_multiplier(G.run.cleared_mult_sum + G.run.current_round_mult,
                                                          G.run.cleared_mult_count + 1),
                              tier_record(SLOT_STERNALJET_GAUNT, G.run.profile));
            cash = award_mod_bolts(cash);
            tier_record_gauntlet_partial(G.run.profile, 75);
            delete_gauntlet_resume(G.run.profile);
            G.run.bonus_paid = true;
            G.run.last_bonus = cash;
            log_info("STERNALJET GAUNTLET R75 CHECKPOINT: Player CASHED OUT safely for +%d bolts!", cash);
        }

        // Track arena fight lifecycle
        bool fighting = (G.ctrl != 0) && arena_controller_in_fight(G.ctrl_state);
        if (fighting && !G.run.active) {
            G.run = RunState{};
            G.run.active = true;
            G.run.is_modded = (G.mode == ArenaMode::Modded);
            G.run.slot = G.selected;
            enforce_modifier_lock();
            if (G.run.is_modded) {
                sync_tier_profile();
                G.run.profile = tiers.profile;
                G.win_guard.snapshot(G.mem);
                G.win_guard_cooldown = 600;
                if (G.run.slot == SLOT_AMMO_KARMA) {
                    G.karma.begin(G.mem);
                    G.karma.rng.state ^= G.frame * 2654435761u + G.rng.state;
                    if (!G.karma.rng.state) G.karma.rng.state = 1;
                    log_karma_ammo("START");
                } else if (G.run.slot == SLOT_PAY_TO_SPRAY) {
                    G.run.pay_spray.begin_standard(PAY_TO_SPRAY_POT);
                    G.run.pot_hud.clear();
                } else if (G.run.slot == SLOT_DOUBLE_NOTHING && G.bet_prepaid) {
                    G.bet_prepaid = false;
                    log_info("[DOUBLE OR NOTHING] Fight started with prepaid wager=%d bolts=%d",
                             G.don.wager_amount, G.mem.read_i32(addr::PLAYER_BOLTS));
                } else if (G.run.slot == SLOT_DOUBLE_NOTHING) {
                    int32_t cur_bolts = G.mem.read_i32(addr::PLAYER_BOLTS);
                    int32_t wager = G.don.lock_wager(cur_bolts);
                    if (wager > 0) G.mod->bolts(-wager);
                    if (wager > 0) write_pending_bet(wager, G.run.profile);
                    log_info("[DOUBLE OR NOTHING] WAGER LOCKED: pct=%d%% wager=%d bolts_before=%d",
                             G.don.wager_pct(), wager, cur_bolts);
                } else if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                    G.gauntlet_seed = G.pending_gauntlet_resume.valid
                                        ? G.pending_gauntlet_resume.gauntlet_seed
                                        : (G.frame ^ 0x57E21E71u);
                    G.gauntlet_rounds = generate_gauntlet_100(G.gauntlet_seed);
                    if (G.gauntlet_buf) {
                        G.round_patch.apply_gauntlet_100(G.mem, G.gauntlet_buf, G.gauntlet_rounds);
                    }
                }
                log_info("Modded run started: %s", CHALLENGE_DEFS[G.run.slot].name);
            }
        }
        if (!fighting && G.run.active) {
            if (G.run.is_modded) {
                double mult = compute_rigor_multiplier(active_modifier_mask());
#if UYA_ARENA_DEV_HARNESS
                bool won = tier_test_result >= 0 ? tier_test_result == 1 : arena_challenge_won(G.ctrl_state, G.ctrl_result);
#else
                bool won = arena_challenge_won(G.ctrl_state, G.ctrl_result);
#endif
                if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                    double sum = G.run.cleared_mult_sum;
                    int count = G.run.cleared_mult_count;
                    if (won) {
                        sum += G.run.current_round_mult;
                        count += 1;
                    }
                    mult = gauntlet_average_multiplier(sum, count);
                }
                tier_test_result = -1;
                if (!G.run.bonus_paid) {
                    int32_t payout = 0;
                    ChallengeRecord rec = tier_record(G.run.slot, G.run.profile);
                    if (G.run.slot == SLOT_DOUBLE_NOTHING) {
                        if (won) {
                            int32_t base_p = compute_tiered_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], active_modifier_mask(), rec);
                            payout = G.don.settle_win(base_p, mult);
                            clear_pending_bet("win");
                            log_info("[DOUBLE OR NOTHING] WON: wager=%d mult=%.2f payout=%d", G.don.wager_amount, mult, payout);
                        } else {
                            int32_t lost = G.don.settle_loss();
                            clear_pending_bet("loss");
                            log_info("[DOUBLE OR NOTHING] LOST: wager=%d reason=defeat_or_quit", lost);
                        }
                    } else if (G.run.slot == SLOT_PAY_TO_SPRAY) {
                        if (won) {
                            payout = G.run.pay_spray.final_payout_tiered(mult, rec);
                            log_info("[PAY TO SPRAY] WON: pot=%d shots=%d wrench_kills=%d mult=%.2f payout=%d",
                                     G.run.pay_spray.pot, G.run.pay_spray.shots_fired, G.run.pay_spray.wrench_kills, mult, payout);
                        }
                    } else if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                        int cleared = won ? GAUNTLET_TOTAL_ROUNDS : std::max(0, G.run.max_round_reached - 1);
                        delete_gauntlet_resume(G.run.profile);
                        if (G.run.r75_bet_all && !won) {
                            payout = 0;
                            log_info("[STERNALJET GAUNTLET] LOST R75 DOUBLE-OR-NOTHING BET at round %d (payout=0)", G.run.max_round_reached);
                        } else {
                            payout = compute_gauntlet_tiered_payout(cleared, mult, rec, G.run.r75_bet_all && won);
                            log_info("[STERNALJET GAUNTLET] Ended at R%d (cleared=%d, won=%d, mult=%.2f) -> payout=%d",
                                     G.run.max_round_reached, cleared, won ? 1 : 0, mult, payout);
                            if (!won && cleared > 0 && G.mode == ArenaMode::Modded) {
                                tier_record_gauntlet_partial(G.run.profile, cleared);
                            }
                        }
                    } else if (won) {
                        payout = compute_tiered_bonus(CHALLENGE_DEFS[G.run.slot], active_modifier_mask(), rec);
                    }

                    const int32_t uncapped_payout = payout;
                    if (payout > 0) {
                        payout = award_mod_bolts(payout);
                        G.run.last_bonus = payout;
                        log_info("Modded challenge payout: +%d bolts via bolts()", payout);
                    }
                    G.run.bonus_paid = true;
                    if (won && G.mode == ArenaMode::Modded) {
                        tier_record_clear(G.run.slot, G.run.profile, mult);
                    }
                    if (G.mode == ArenaMode::Modded && (won || G.run.slot == SLOT_STERNALJET_GAUNT)) {
                        // D) Native results breakdown, including Gauntlet partials so resume count can show.
                        int32_t base_disp = CHALLENGE_DEFS[G.run.slot].base_bonus_bolts;
                        if (G.run.slot == SLOT_PAY_TO_SPRAY) base_disp = std::max<int32_t>(0, G.run.pay_spray.pot);
                        else if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                            int cleared_disp = won ? GAUNTLET_TOTAL_ROUNDS : std::max(0, G.run.max_round_reached - 1);
                            base_disp = compute_gauntlet_payout(cleared_disp, 1.0);
                        }
                        ResultBet result_bet = ResultBet::None;
                        if (G.run.slot == SLOT_STERNALJET_GAUNT && G.run.r75_bet_all)
                            result_bet = won ? ResultBet::Doubled : ResultBet::Lost;
                        else if (G.run.slot == SLOT_DOUBLE_NOTHING && won)
                            result_bet = ResultBet::WagerWon;
                        int result_rounds = GAUNTLET_TOTAL_ROUNDS;
                        if (G.run.slot == SLOT_STERNALJET_GAUNT && !won)
                            result_rounds = std::max(0, G.run.max_round_reached - 1);
                        G.last_result_reason = format_payout_reason(G.run.slot, base_disp, mult, rec, result_rounds,
                                                                    result_bet, payout < uncapped_payout);
                        G.last_result_base = base_disp;
                        G.last_result_mult = mult;
                        G.last_result_final = payout;
                        G.last_result_avg = G.run.slot == SLOT_STERNALJET_GAUNT;
                        G.last_result_resumes = G.run.slot == SLOT_STERNALJET_GAUNT ? G.run.resumes_used : -1;
                        G.last_result_pending = won || G.run.slot == SLOT_STERNALJET_GAUNT;
                    }
                    if (G.term_state == 7 && G.term && payout > 0) {
                        uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
                        if (G.mem.ok(tv, 0x40) && G.mem.read_i32(tv + 0x30u) == 0)
                            G.mem.write_i32(tv + 0x30u, payout);
                    }
                }
                if (G.karma.active) {
                    G.karma.end();
                    log_karma_ammo("END");
                }
                G.run.pay_spray.end();
                G.win_guard_cooldown = 600;
            }
            G.run.active = false;
        }

        // Active fight per-frame effects
        if (G.run.active && G.run.is_modded) {
            int round_idx = static_cast<int>(G.ctrl_round);
            if (round_idx != G.run.last_round) {
                G.run.last_round = round_idx;
                int r1 = round_idx + 1;
                if (G.run.slot == SLOT_STERNALJET_GAUNT && G.run.resume_target > 0 && r1 != G.run.resume_target) {
                    // Ignore the brief round-1 setup while a crash resume jumps back to the saved round.
                } else {
                if (G.run.resume_target > 0 && r1 == G.run.resume_target) G.run.resume_target = 0;
                if (r1 > G.run.max_round_reached) G.run.max_round_reached = r1;
                if (is_standard_challenge(G.run.slot)) {
                    static const std::vector<GauntletRound> standard = generate_standard_25();
                    G.run.flood_dispatched = false;
                    G.run.cur_special = (r1 >= 1 && r1 <= STANDARD_TOTAL_ROUNDS)
                                        ? standard[r1 - 1].kind : SpecialRound::Normal;
                    log_info("%s R%d/%d%s", CHALLENGE_DEFS[G.run.slot].name, r1, STANDARD_TOTAL_ROUNDS,
                             G.run.cur_special == SpecialRound::Flood ? ": ARENA FLOOR FLOOD: ALL 6 CAGES!" : "");
                }

                if (G.run.slot == SLOT_MOD_ROULETTE) {
                    G.run.roulette_mods = allowed_modifiers(G.run.slot, static_cast<uint16_t>(roll_roulette_modifier(G.rng, G.player_mods)));
                    G.run.roulette_splash_frames = 180;
                    log_info("MOD ROULETTE round %d -> mod 0x%x", r1, static_cast<unsigned>(G.run.roulette_mods));
                } else if (G.run.slot == SLOT_STERNALJET_GAUNT) {
                    // Rounds 1-50: no modifiers (x1.00); rounds 51-100: roulette rolls alone.
                    if (r1 >= GAUNTLET_ROULETTE_START) {
                        G.run.roulette_mods = roll_gauntlet_roulette_mods(G.rng, MOD_NONE);
                        G.run.roulette_splash_frames = 180;
                        log_info("STERNALJET GAUNTLET R%d/100 ROULETTE -> mods=0x%x mult=%.2f",
                                 r1, static_cast<unsigned>(G.run.roulette_mods),
                                 compute_rigor_multiplier(active_modifier_mask()));
                    } else {
                        G.run.roulette_mods = MOD_NONE;
                    }
                    // Average multiplier: rounds already cleared contribute their own multiplier.
                    // A resume restarts the same round, so only count the previous round when advancing.
                    if (G.run.last_saved_round > 0 && r1 > G.run.last_saved_round) {
                        G.run.cleared_mult_sum += G.run.current_round_mult;
                        G.run.cleared_mult_count += 1;
                    }
                    G.run.current_round_mult = (r1 >= GAUNTLET_ROULETTE_START)
                        ? compute_rigor_multiplier(active_modifier_mask())
                        : 1.0;
                    G.run.last_saved_round = r1;
                    // In-progress flag at round start, including round 1.
                    if (!G.pending_gauntlet_resume.valid) {
                        save_gauntlet_resume(make_resume_snapshot(r1), G.run.profile);
                    }
                    // Apply special round rule for this round
                    SpecialRound sp = (round_idx >= 0 && round_idx < static_cast<int>(G.gauntlet_rounds.size()))
                                        ? G.gauntlet_rounds[round_idx].kind : SpecialRound::Normal;
                    G.run.cur_special = sp;
                    G.run.flood_dispatched = false;
                    G.run.boss_phase2_triggered = false;
                    G.run.twins_seen_active = false;
                    if (sp == SpecialRound::AmmoKarma) G.karma.begin(G.mem);
                    else G.karma.end();
                    if (sp == SpecialRound::PayToSpray) G.run.pay_spray.begin(2000 * PAY_TO_SPRAY_SCALE);
                    else G.run.pay_spray.end();
                    G.run.dodge_frames = 0;
                    if (sp != SpecialRound::Normal) {
                        log_info("STERNALJET GAUNTLET R%d/100: %s", r1, special_round_name(sp));
                    }
                }
                }
            }
            // A) Execute pending Gauntlet crash-resume once arena enters combat
            if (G.run.slot == SLOT_STERNALJET_GAUNT && G.pending_gauntlet_resume.valid &&
                G.ctrl && G.ctrl_pv && G.ctrl_state == 5u) {
                GauntletResumeData rd = G.pending_gauntlet_resume;
                G.pending_gauntlet_resume = GauntletResumeData{};
                G.run.max_round_reached = rd.max_round_reached;
                G.run.r75_bet_all = rd.r75_bet_all;
                G.run.resumes_used = rd.resumes_used;
                G.run.cleared_mult_sum = rd.cleared_mult_sum;
                G.run.cleared_mult_count = rd.cleared_mult_count;
                G.run.last_saved_round = rd.round_1based;
                G.run.resume_target = rd.round_1based;
                G.rng.state = rd.rng_state;
                using RemoveAllFn = void(*)(uint32_t);
                using SetStateFn = void(*)(uint32_t, int32_t, int32_t);
                static auto remove_all = reinterpret_cast<RemoveAllFn>(G.api && G.api->function ? G.api->function("func_L07_003311C8") : nullptr);
                static auto set_state  = reinterpret_cast<SetStateFn>(G.api && G.api->function ? G.api->function("moby_set_state") : nullptr);
                if (remove_all) remove_all(G.ctrl);
                // Set round to target - 2 so state 4 increments to target - 1 (restarting the exact round they were on)
                // State 4 advances the round once, so seed the previous round.
                G.mem.write_u8(G.ctrl_pv + addr::CTRL_PV_ROUND, static_cast<uint8_t>(std::max(0, rd.round_1based - 1)));
                G.run.last_round = -1;
                if (set_state) set_state(G.ctrl, 4, -1);
                else G.mem.write_u8(G.ctrl + addr::MOBY_STATE, 4u);
                log_info("Gauntlet RESUME applied -> restarting R%d (max=%d r75bet=%d resumes_used=%d)",
                         rd.round_1based, rd.max_round_reached, rd.r75_bet_all ? 1 : 0, rd.resumes_used);
            }
            update_native_combat_hud();

            if (is_standard_challenge(G.run.slot) && G.ctrl && G.ctrl_pv &&
                G.run.cur_special == SpecialRound::Flood && !G.run.flood_dispatched && G.ctrl_state == 5u) {
                static const std::vector<GauntletRound> standard = generate_standard_25();
                int r_idx = static_cast<int>(G.ctrl_round);
                if (r_idx >= 0 && r_idx < STANDARD_TOTAL_ROUNDS &&
                    dispatch_gauntlet_flood(standard[r_idx].enemies)) {
                    G.run.flood_dispatched = true;
                }
            }

            // Gauntlet special spawn orchestration (6-cage flood, R100 triple boss, R50 phase-2 Scorpio)
            if (G.run.slot == SLOT_STERNALJET_GAUNT && G.ctrl && G.ctrl_pv) {
                int r_idx = static_cast<int>(G.ctrl_round);
                if (G.run.cur_special == SpecialRound::Flood && !G.run.flood_dispatched && G.ctrl_state == 5u) {
                    if (r_idx >= 0 && r_idx < static_cast<int>(G.gauntlet_rounds.size())) {
                        if (dispatch_gauntlet_flood(G.gauntlet_rounds[r_idx].enemies)) {
                            G.run.flood_dispatched = true;
                        }
                    }
                } else if (G.run.cur_special == SpecialRound::BossBoth && !G.run.boss_phase2_triggered &&
                           (G.ctrl_state == 5u || G.ctrl_state == 6u)) {
                    // R100: Stock arena_boss_spawn starts Scorpio first; once Scorpio is out and hatch returns
                    // to state 1, trigger the hatch again for Gary & Helen so all 3 bosses fight at once!
                    uint32_t mbase = level7_moby_base();
                    int32_t sc_idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_LONE_BOSS);
                    uint32_t sc_moby = mbase + (static_cast<uint32_t>(sc_idx) << 8);
                    if (G.mem.ok(sc_moby, addr::MOBY_SIZE) && G.mem.read_u8(sc_moby + addr::MOBY_STATE) >= 2u) {
                        if (trigger_boss_hatch(false, true)) {
                            G.run.boss_phase2_triggered = true;
                        }
                    }
                } else if (G.run.cur_special == SpecialRound::BossTwinsPhase2 && !G.run.boss_phase2_triggered &&
                           G.ctrl_state == 5u) {
                    // R50: Gary & Helen fight first; when either twin falls, Scorpio enters from the boss hatch.
                    uint32_t mbase = level7_moby_base();
                    int32_t gary_idx  = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_LONE_BOSS + 4u);
                    int32_t helen_idx = G.mem.read_i32(G.ctrl_pv + addr::CTRL_PV_LONE_BOSS + 8u);
                    uint32_t gary_m  = mbase + (static_cast<uint32_t>(gary_idx) << 8);
                    uint32_t helen_m = mbase + (static_cast<uint32_t>(helen_idx) << 8);
                    if (G.mem.ok(gary_m, addr::MOBY_SIZE) && G.mem.ok(helen_m, addr::MOBY_SIZE)) {
                        uint8_t gs = G.mem.read_u8(gary_m + addr::MOBY_STATE);
                        uint8_t hs = G.mem.read_u8(helen_m + addr::MOBY_STATE);
                        if (gs >= 2u && hs >= 2u) {
                            G.run.twins_seen_active = true;
                        } else if (G.run.twins_seen_active && (gs == 1u || hs == 1u)) {
                            if (trigger_boss_hatch(true, false)) {
                                G.run.boss_phase2_triggered = true;
                            }
                        }
                    }
                }
            }
            // Enforce Wrench-Only & Dodge gun lock (force held item to wrench id 9)
            if (is_guns_locked()) {
                uint8_t held = G.mem.read_u8(addr::HELD_ITEM);
                if (held != WRENCH_ITEM_ID && held != 0u) {
                    G.mem.write_u8(addr::HELD_ITEM, WRENCH_ITEM_ID);
                }
                if (G.run.cur_special == SpecialRound::Dodge) {
                    ++G.run.dodge_frames;
                }
            }
        }

        // Turbo affects only ordinary stick-driven movement; restore the game's speed
        // as soon as the hero enters an attack, a special move, or a cutscene.
        {
            bool enabled = G.run.active && G.run.is_modded && (active_modifier_mask() & MOD_TURBO) != 0;
            float before_target = G.mem.read_f32(addr::HERO_SPEED_TARGET);
            float before_speed = G.mem.read_f32(addr::HERO_SPEED);
            bool boosted = G.turbo.update(G.mem, enabled);
#if UYA_ARENA_DEV_HARNESS
            if (G.test_turbo_log && G.turbo_log && G.run.active) {
                std::fprintf(G.turbo_log, "%u,%d,%d,%d,%d,%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f,%d,%u\n",
                    G.frame, G.mem.read_i32(addr::HERO_STATE), G.mem.read_i32(addr::HERO_STATE_TYPE),
                    G.mem.read_i32(addr::HERO + 0x1B8u), G.mem.read_i32(addr::GAME_MODE_CURRENT),
                    G.mem.read_f32(addr::HERO + 0x80u), G.mem.read_f32(addr::HERO + 0x84u),
                    G.mem.read_f32(addr::HERO + 0x88u),
                    before_target, before_speed,
                    G.mem.read_f32(addr::HERO_SPEED_TARGET), G.mem.read_f32(addr::HERO_SPEED),
                    boosted ? 1 : 0, static_cast<unsigned>(G.mem.read_u8(addr::HELD_ITEM)));
                std::fflush(G.turbo_log);
            }
#endif
        }

        // Ammo Karma ceiling enforcement (neutralizes vendor "Max out Ammo" direct writes)
        if (is_ammo_karma_active()) {
            int clamped = G.karma.enforce_ammo_ceiling(G.mem);
            if (clamped > 0) {
                log_trace("Ammo Karma neutralized unauthorized ammo increase on %d weapon(s)", clamped);
            }
        }

        // Save-safe win count enforcement during and right after modded runs
        if (G.win_guard.active) {
            if (G.win_guard.enforce(G.mem)) {
                log_info("WinCountGuard restored vanilla win count(s) (total restores: %d)", G.win_guard.restores);
            }
            if (!G.run.active) {
                if (G.win_guard_cooldown > 0) --G.win_guard_cooldown;
                else G.win_guard.clear();
            }
        }

        enforce_single_mod_payout();
        if (G.in_level7 && G.mode == ArenaMode::Modded && G.native_menu.patched &&
            !G.run.active && G.run.is_modded && G.run.bonus_paid && G.term && G.term_state == 7) {
            uint32_t tv = G.mem.read_u32(G.term + addr::MOBY_PVARS);
            if (G.mem.ok(tv, 0x40) && G.mem.read_i32(tv + 0x30u) == 0)
                G.mem.write_i32(tv + 0x30u, G.run.last_bonus);
        }

        sync_locked_modifier_row();
        enforce_modifier_lock();
        sync_native_footer();
#if UYA_ARENA_DEV_HARNESS
        if (G.test_god && G.in_level7) {
            int32_t max_hp = G.mem.read_i32(addr::HERO_MAX_HEALTH);
            if (max_hp > 0) G.mem.write_i32(addr::HERO_HEALTH, max_hp);
            // Test-only: the arena floor can sink the hero; three sink jumps in a row kill him
            // (hero state 0x7E) even at full health.
            G.mem.write_i32(addr::HERO + 0x1B70u, 0);
        }
#endif
        sync_completed();
        sync_native_clear_results();
        sync_pot_hud();

#if UYA_ARENA_DEV_HARNESS
        // Optional automated test script
        while (G.test_next < G.test_cmds.size() && G.test_cmds[G.test_next].frame <= G.frame) {
            run_test_cmd(G.test_cmds[G.test_next++]);
        }
#endif
    });

    log_info("UYA Arena Overhaul v%s loaded (API 1.43, 4 hooks, Retail/Modded toggle, Ammo Karma, MOD ROULETTE)", MOD_VERSION_TAG);
}

} // namespace

OPENRAC_MOD_CPP("uya-arena-overhaul", "1.0.0", load_mod)

extern "C" OPENRAC_MOD_EXPORT void openrac_mod_unload(void) {
    if (G.in_level7) {
        pot_remove();
        restore_all_footer();
        restore_completed();
        G.native_menu.restore_retail(G.mem);
        G.round_patch.restore(G.mem);
        G.karma.end();
        G.win_guard.clear();
    }
    if (G.turbo_log) {
        std::fclose(G.turbo_log);
        G.turbo_log = nullptr;
    }
    if (G.test_log) {
        std::fclose(G.test_log);
        G.test_log = nullptr;
    }
    if (G.api && G.handle &&
        G.api->size >= offsetof(openrac_api, overlay_image_destroy) + sizeof(G.api->overlay_image_destroy) &&
        G.api->overlay_image_destroy) {
        for (int i = 0; i < badges::BADGE_COUNT; ++i) {
            if (G.badge_ids[i] >= 0) {
                G.api->overlay_image_destroy(G.handle, G.badge_ids[i]);
                G.badge_ids[i] = -1;
            }
        }
        for (int i = 0; i < NUM_MODIFIERS; ++i) {
            if (G.uya_badge_ids[i] >= 0) {
                G.api->overlay_image_destroy(G.handle, G.uya_badge_ids[i]);
                G.uya_badge_ids[i] = -1;
            }
        }
    }
}
