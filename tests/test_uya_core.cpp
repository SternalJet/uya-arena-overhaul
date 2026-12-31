#include <cfenv>
#include "uya_core.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <cstdio>
#include <sstream>
#include <cstring>
#include <vector>

using namespace uya_arena;

struct MockMemory final : IMemory {
    std::vector<uint8_t> ram;
    MockMemory() : ram(addr::RAM_HIGH, 0) {}

    bool ok(uint32_t a, uint32_t size = 4) const override {
        return a >= addr::RAM_LOW && (a + size) <= addr::RAM_HIGH;
    }
    uint8_t  read_u8 (uint32_t a) const override { return ok(a, 1) ? ram[a] : 0; }
    uint16_t read_u16(uint32_t a) const override { uint16_t v=0; if (ok(a,2)) std::memcpy(&v, &ram[a], 2); return v; }
    uint32_t read_u32(uint32_t a) const override { uint32_t v=0; if (ok(a,4)) std::memcpy(&v, &ram[a], 4); return v; }
    int32_t  read_i32(uint32_t a) const override { int32_t  v=0; if (ok(a,4)) std::memcpy(&v, &ram[a], 4); return v; }
    float    read_f32(uint32_t a) const override { float    v=0; if (ok(a,4)) std::memcpy(&v, &ram[a], 4); return v; }
    void write_u8 (uint32_t a, uint8_t  v) override { if (ok(a, 1)) ram[a] = v; }
    void write_u16(uint32_t a, uint16_t v) { if (ok(a, 2)) std::memcpy(&ram[a], &v, 2); }
    void write_u32(uint32_t a, uint32_t v) override { if (ok(a, 4)) std::memcpy(&ram[a], &v, 4); }
    void write_i32(uint32_t a, int32_t  v) override { if (ok(a, 4)) std::memcpy(&ram[a], &v, 4); }
    void write_f32(uint32_t a, float    v) override { if (ok(a, 4)) std::memcpy(&ram[a], &v, 4); }
};


void test_turbo_states() {
    static MockMemory* mem = new MockMemory();
    MockMemory& m = *mem;
    const uint32_t body = 0x00300000u;
    auto set_state = [&](int32_t s) {
        m.write_i32(addr::HERO_STATE, s);
        int32_t t = s == 2 || s == 0x75 ? 1 :
                    (s >= 7 && s <= 0x12 && s != 8) ? 4 :
                    (s >= 0x13 && s <= 0x15) ? 6 : 0;
        m.write_i32(addr::HERO_STATE_TYPE, t);
    };
    m.write_u32(addr::HERO_BODY_PTR, body);
    m.write_i32(addr::HERO_HEALTH, 10);
    m.write_i32(addr::GAME_MODE_CURRENT, 0);
    auto near = [](float a, float b) { return std::fabs(a - b) < 0.0001f; };
    TurboState tb;

    // Running, strafing/wading and ordinary jumps retain the 1.4x boost.
    for (int s : {0x02, 0x75, 0x07, 0x09}) {
        tb = TurboState{};
        set_state(s);
        m.write_i32(addr::HERO + 0x1434u, s == 2 ? 1 : 0);
        m.write_f32(addr::HERO_SPEED_TARGET, 0.10f);
        m.write_f32(addr::HERO_SPEED, 0.08f);
        assert(tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED), 0.14f));
        // A retained target must not compound on subsequent frames.
        for (int i = 0; i < 30; ++i) assert(tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED_TARGET), 0.14f));
    }
    m.write_i32(addr::HERO + 0x1434u, 0);

    // Every game-driven state restores the carried boost and then leaves the game alone.
    for (int s = 0; s <= 0xB1; ++s) {
        if (s == 0x02 || s == 0x75 || s == 0x07 || s == 0x09) continue;
        tb = TurboState{};
        set_state(2);
        m.write_f32(addr::HERO_SPEED_TARGET, 0.10f);
        m.write_f32(addr::HERO_SPEED, 0.10f);
        assert(tb.update(m, true));
        set_state(s);
        assert(!tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED_TARGET), 0.10f));
        assert(near(m.read_f32(addr::HERO_SPEED), 0.10f));
        m.write_f32(addr::HERO_SPEED_TARGET, 0.30f);
        m.write_f32(addr::HERO_SPEED, 0.45f);
        assert(!tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED_TARGET), 0.30f));
        assert(near(m.read_f32(addr::HERO_SPEED), 0.45f));
    }

    // Don't overwrite a speed the game chose when entering the new state.
    tb = TurboState{};
    set_state(2);
    m.write_f32(addr::HERO_SPEED_TARGET, 0.10f);
    assert(tb.update(m, true));
    set_state(0x15);
    m.write_f32(addr::HERO_SPEED_TARGET, 0.0f);
    m.write_f32(addr::HERO_SPEED, 0.0f);
    assert(!tb.update(m, true));
    assert(m.read_f32(addr::HERO_SPEED_TARGET) == 0.0f && m.read_f32(addr::HERO_SPEED) == 0.0f);

    // Cutscenes, external impulses, mismatched state types, and disabling Turbo.
    set_state(2);
    m.write_f32(addr::HERO_SPEED_TARGET, 0.10f);
    assert(tb.update(m, true));
    m.write_i32(addr::GAME_MODE_CURRENT, 2);
    assert(!tb.update(m, true));
    assert(near(m.read_f32(addr::HERO_SPEED), 0.10f));
    m.write_i32(addr::GAME_MODE_CURRENT, 0);
    assert(tb.update(m, true));
    assert(!tb.update(m, false));
    assert(near(m.read_f32(addr::HERO_SPEED), 0.10f));
    m.write_f32(addr::HERO + 0x9F0u, 0.1f);
    assert(!tb.update(m, true));
    m.write_f32(addr::HERO + 0x9F0u, 0.0f);
    m.write_i32(addr::HERO_STATE_TYPE, 6);
    assert(!tb.update(m, true));

    // Bound the written speed and the resulting per-frame displacement.
    tb = TurboState{};
    set_state(2);
    m.write_f32(addr::HERO_POS, 10.0f);
    m.write_f32(addr::HERO_POS + 4u, 20.0f);
    m.write_f32(addr::HERO_POS + 8u, 30.0f);
    m.write_f32(body + 0x10u, 10.0f);
    m.write_f32(body + 0x14u, 20.0f);
    m.write_f32(addr::HERO_SPEED_TARGET, 0.16f);
    assert(tb.update(m, true));
    assert(near(m.read_f32(addr::HERO_SPEED), TURBO_MAX_SPEED));

    m.write_f32(addr::HERO_POS, 11.0f);
    m.write_f32(body + 0x10u, 11.0f);
    assert(tb.update(m, true));
    assert(near(m.read_f32(addr::HERO_POS), 10.0f + TURBO_MAX_STEP));
    assert(near(m.read_f32(body + 0x10u), 10.0f + TURBO_MAX_STEP));
    assert(near(m.read_f32(addr::HERO_POS + 8u), 30.0f));

    // Normal boosted movement is unchanged.
    const float x = m.read_f32(addr::HERO_POS);
    m.write_f32(addr::HERO_POS, x + 0.14f);
    assert(tb.update(m, true));
    assert(near(m.read_f32(addr::HERO_POS), x + 0.14f));

    // The game's own arena relocation must survive.
    m.write_f32(addr::HERO_POS, 100.0f);
    assert(tb.update(m, true));
    assert(near(m.read_f32(addr::HERO_POS), 100.0f));

    // UYA can leave a normalized stick value in speed_target on a state transition.
    for (int s : {2, 7, 9}) {
        tb = TurboState{};
        set_state(s);
        m.write_f32(addr::HERO_SPEED_TARGET, 1.0f);
        m.write_f32(addr::HERO_SPEED, 0.08f);
        assert(!tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED_TARGET), 1.0f));
        assert(near(m.read_f32(addr::HERO_SPEED), 0.08f));

        m.write_f32(addr::HERO_SPEED_TARGET, 0.10f);
        assert(tb.update(m, true));
        m.write_f32(addr::HERO_SPEED_TARGET, 1.0f);
        assert(!tb.update(m, true));
        assert(near(m.read_f32(addr::HERO_SPEED_TARGET), 1.0f));
        assert(near(m.read_f32(addr::HERO_SPEED), 0.10f));
    }

    // Stopping and invalid values never write a boost.
    tb = TurboState{};
    m.write_f32(addr::HERO_SPEED_TARGET, 0.0f);
    m.write_f32(addr::HERO_SPEED, 0.0f);
    assert(!tb.update(m, true));
    m.write_f32(addr::HERO_SPEED_TARGET, std::numeric_limits<float>::quiet_NaN());
    assert(!tb.update(m, true));
    assert(m.read_f32(addr::HERO_SPEED) == 0.0f);
}

void test_pay_to_spray() {
    assert(PayToSprayState::per_shot_cost(200) == 200);
    assert(PayToSprayState::per_shot_cost(25)  == 1600);
    assert(PayToSprayState::per_shot_cost(4)   == 8000);
    assert(PayToSprayState::per_shot_cost(999) == 100);

    PayToSprayState ps;
    ps.begin(100000); // legacy Gauntlet Pay to Spray round
    assert(ps.pot == 100000);
    assert(ps.on_gun_shot(WRENCH_ITEM_ID, 1) == 0);
    assert(ps.on_gun_shot(39, 100) == 400);
    assert(ps.pot == 99600);
    assert(ps.on_kill(39) == 0);
    assert(ps.on_kill(WRENCH_ITEM_ID) == 8000);
    assert(ps.pot == 107600);
    assert(ps.final_payout(1.50) == 161400);
    ps.pot = 10131;
    assert(ps.final_payout(1.0) == 10100);
    ps.pot = 2147483647;
    assert(ps.on_kill(WRENCH_ITEM_ID) == 8000);
    assert(ps.pot > 0);
    assert(ps.final_payout(4.0) == GAME_MAX_BOLTS);

    ps.pot = -1200;
    assert(ps.final_payout(2.0) == 0);
}

void test_double_or_nothing() {
    DoubleOrNothingState d;
    assert(d.wager_pct() == 10);
    assert(d.preview_wager(100000) == 10000);
    d.cycle_tier();
    assert(d.wager_pct() == 25);
    assert(d.preview_wager(100000) == 25000);
    d.cycle_tier();
    assert(d.wager_pct() == 50);
    d.cycle_tier();
    assert(d.wager_pct() == 10);

    // Win settles once and pays base + 2*wager*mult
    assert(d.lock_wager(20000) == 2000);
    int32_t base = compute_bolt_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], MOD_NONE);
    assert(base == 175000);
    int32_t win_pay = d.settle_win(base, 1.50); // 175000 + 2*2000*1.5 = 181000
    assert(win_pay == 181000);
    assert(d.settle_win(base, 1.50) == 0);      // no double pay!
    assert(d.settle_loss() == 0);               // already settled

    // Loss settles once and never refunds
    assert(d.lock_wager(50000) == 5000);
    assert(d.settle_loss() == 5000);
    assert(d.settle_loss() == 0);               // no double loss
    assert(d.settle_win(5000, 1.0) == 0);       // cannot win after loss

    // E3: Bet winnings (2x bet * mult) capped at 650,000; 175k base unaffected!
    d.cycle_tier(); d.cycle_tier(); // 50%
    assert(d.lock_wager(GAME_MAX_BOLTS) == 49999999);
    assert(DoubleOrNothingState::is_wager_win_capped(49999999, 1.0));
    assert(!DoubleOrNothingState::is_wager_win_capped(50000, 1.0)); // 100k <= 250k
    assert(d.settle_win(base, 2.0) == base + 650000); // 175,000 + 650,000 = 825,000
}

void test_sternaljet_gauntlet() {
    auto rounds = generate_gauntlet_100(12345u);
    assert(rounds.size() == 100u);

    // Boss rounds every 10; R50 = Gary & Helen Phase 2; R100 = All 3 Bosses
    assert(rounds[9].kind  == SpecialRound::BossScorpio && rounds[9].enemies[9] == 1);
    assert(rounds[19].kind == SpecialRound::BossTwins   && rounds[19].enemies[10] == 1 && rounds[19].enemies[11] == 1);
    assert(rounds[49].kind == SpecialRound::BossTwinsPhase2 && rounds[49].enemies[9] == 0 && rounds[49].enemies[10] == 1 && rounds[49].enemies[11] == 1);
    assert(rounds[99].kind == SpecialRound::BossBoth    && rounds[99].enemies[9] == 1 && rounds[99].enemies[10] == 1 && rounds[99].enemies[11] == 1);

    // Special rounds present and NEVER stacked on boss rounds (multiples of 10)
    int karma_cnt = 0, spray_cnt = 0, wrench_cnt = 0;
    for (const auto& r : rounds) {
        if (r.kind == SpecialRound::AmmoKarma)  { ++karma_cnt;  assert(r.round_1based % 10 != 0); }
        if (r.kind == SpecialRound::PayToSpray) { ++spray_cnt;  assert(r.round_1based % 10 != 0); }
        if (r.kind == SpecialRound::WrenchOnly) { ++wrench_cnt; assert(r.round_1based % 10 != 0); }
    }
    assert(karma_cnt == 4 && spray_cnt == 4 && wrench_cnt == 2);
    assert(rounds[74].kind == SpecialRound::Checkpoint);
    assert(rounds[75].kind == SpecialRound::Dodge);

    // Ninjas + boss rounds (60, 70, 80, 90) and R100 all three bosses + regular enemies
    assert(rounds[59].kind == SpecialRound::BossScorpio && rounds[59].enemies[9] == 1 && rounds[59].enemies[4] == 4);
    assert(rounds[69].kind == SpecialRound::BossTwins   && rounds[69].enemies[10] == 1 && rounds[69].enemies[11] == 1 && rounds[69].enemies[4] == 4);
    assert(rounds[79].kind == SpecialRound::BossTwins   && rounds[79].enemies[10] == 1 && rounds[79].enemies[11] == 1 && rounds[79].enemies[4] == 3);
    assert(rounds[89].kind == SpecialRound::BossScorpio && rounds[89].enemies[9] == 1 && rounds[89].enemies[4] == 5);
    assert(rounds[99].enemies[3] > 0 && rounds[99].enemies[4] > 0 && rounds[99].enemies[5] > 0 && rounds[99].enemies[8] > 0);

    // Flood rounds (55, 56, 79, 84, 95) and pool-cap check on ALL 100 rounds
    assert(rounds[54].kind == SpecialRound::Flood && rounds[55].kind == SpecialRound::Flood);
    assert(rounds[78].kind == SpecialRound::Flood && rounds[83].kind == SpecialRound::Flood && rounds[94].kind == SpecialRound::Flood);
    for (const auto& r : rounds) {
        assert(r.enemies[2] <= POOL_TRAIL);
        assert(r.enemies[3] <= POOL_BEAM);
        assert(r.enemies[4] <= POOL_NINJA);
        assert(static_cast<int>(r.enemies[5]) + r.enemies[6] + r.enemies[7] <= POOL_GLADIATOR);
        assert(r.enemies[8] <= POOL_HOVER);
    }

    // 6-cage distributor: every cage gets enemies, never overflows group[4] or special[4]
    {
        auto loads = distribute_all_six_cages(rounds[55].enemies);
        int sum_g = 0, sum_h = 0;
        for (int c = 0; c < REGULAR_CAGES; ++c) {
            int g = loads[c].counts[0] + loads[c].counts[1] + loads[c].counts[2] +
                    loads[c].counts[3] + loads[c].counts[4] + loads[c].counts[5];
            int h = loads[c].counts[6];
            assert(g > 0 && g <= CAGE_MAX_GROUND);
            assert(h > 0 && h <= CAGE_MAX_HOVER);
            sum_g += g; sum_h += h;
        }
        assert(sum_g == rounds[55].enemies[2] + rounds[55].enemies[3] + rounds[55].enemies[4] + rounds[55].enemies[5]);
        assert(sum_h == rounds[55].enemies[8]);

        // Extreme overflow test: 50 of everything clamps to 24 ground + 24 hover cleanly
        std::array<uint8_t, 12> huge{};
        huge[2] = 50; huge[3] = 50; huge[4] = 50; huge[5] = 50; huge[8] = 50;
        auto clamped = distribute_all_six_cages(huge);
        int cg = 0, ch = 0;
        for (int c = 0; c < REGULAR_CAGES; ++c) {
            int g = clamped[c].counts[0] + clamped[c].counts[1] + clamped[c].counts[2] +
                    clamped[c].counts[3] + clamped[c].counts[4] + clamped[c].counts[5];
            int h = clamped[c].counts[6];
            assert(g == CAGE_MAX_GROUND && h == CAGE_MAX_HOVER);
            cg += g; ch += h;
        }
        assert(cg == 24 && ch == 24);
    }

    // C: Round 51+ Roulette never rolls [EXP] modifiers AND always rolls at least one debuff
    Rng rng{ 999u };
    for (int i = 0; i < 200; ++i) {
        uint16_t m = roll_gauntlet_roulette_mods(rng, MOD_NONE);
        assert(m != 0);
        assert(has_any_debuff(m));
        assert((m & MOD_ARMORED_FOES) == 0);
        assert((m & MOD_HEAVY_HITTER) == 0);
    }

    // Partial scaling payout: dying at round 60 still pays substantially, scaled by rigor
    int32_t p60 = compute_gauntlet_payout(60, 1.0);
    int32_t p60_hard = compute_gauntlet_payout(60, 1.5);
    int32_t p100 = compute_gauntlet_payout(100, 1.0);
    assert(p60 == 366000 && p60_hard == 549000 && p100 == 1000000);
    assert(compute_gauntlet_payout(0, 1.0) == 0);
    assert(compute_gauntlet_payout(75, 1.0) == 547800);
    assert(compute_gauntlet_payout(100, 0.9) == 900000);
    assert(compute_gauntlet_payout(100, 1.5) == 1500000);
    assert(compute_gauntlet_payout(100, 1000.0) == GAME_MAX_BOLTS);
    int previous = 0, previous_nonboss_gain = 0;
    for (int r = 1; r <= 100; ++r) {
        int current = compute_gauntlet_payout(r, 1.0);
        assert(current >= previous && current % 100 == 0);
        if (r % 10 == 0) {
            // Compare with the same curve extended through the following non-boss round.
            if (r < 100) {
                double before = 725000.0 * (r - 1) * (r - 1) / 10000.0;
                double at = 725000.0 * r * r / 10000.0;
                int boss = 5000 * (r / 10);
                assert(std::abs((current - previous) - (at - before + boss)) <= 100);
            }
        } else {
            assert(current - previous + 100 >= previous_nonboss_gain);
            previous_nonboss_gain = current - previous;
        }
        previous = current;
    }
    assert(compute_gauntlet_payout(90, 1.0) - compute_gauntlet_payout(80, 1.0) >
           compute_gauntlet_payout(20, 1.0) - compute_gauntlet_payout(10, 1.0));

    // RoundPatchGuard patches CHAL_TABLE[0] to 100 rounds and restores byte-for-byte
    MockMemory mem;
    mem.write_u32(addr::CHAL_TABLE + 0, 10u);
    mem.write_u32(addr::CHAL_TABLE + 4, addr::CHAL_0_ROWS);
    mem.write_u32(addr::CHAL_TABLE + 8, 0x001DCF20u);
    mem.write_u32(addr::CHAL_TABLE + 12, 0u);
    RoundPatchGuard rpg;
    assert(rpg.apply_gauntlet_100(mem, 0x000A1000u, rounds));
    assert(mem.read_u32(addr::CHAL_TABLE + 0) == 100u);
    assert(mem.read_u32(addr::CHAL_TABLE + 4) == 0x000A1000u);
    assert(mem.read_u32(addr::CHAL_TABLE + 12) == 0u);
    rpg.restore(mem);
    assert(mem.read_u32(addr::CHAL_TABLE + 0) == 10u);
    assert(mem.read_u32(addr::CHAL_TABLE + 4) == addr::CHAL_0_ROWS);
}

void test_payout_reasons() {
    const std::string nl(1, '\x01');
    auto check = [](const std::string& reason, const std::string& expected) {
        if (reason != expected) std::printf("reason mismatch: got [%s], expected [%s]\n", reason.c_str(), expected.c_str());
        assert(reason == expected);
        size_t start = 0;
        std::stringstream ss(reason);
        std::string line;
        while (std::getline(ss, line, '\x01')) assert(line.size() <= 42);
        (void)start;
        for (size_t i = 0; i < reason.size(); ++i) {
            char ch = reason[i];
            bool multiplier_x = ch == 'x' && i + 1 < reason.size() && reason[i + 1] == '2';
            assert(!(ch >= 'a' && ch <= 'z') || multiplier_x);
        }
    };

    ChallengeRecord fresh{};
    for (int s = 0; s < NUM_SLOTS; ++s) {
        ChallengeSlot slot = static_cast<ChallengeSlot>(s);
        int32_t base = CHALLENGE_DEFS[s].base_bonus_bolts;
        check(format_payout_reason(slot, base, 1.0, fresh), "");
        check(format_payout_reason(slot, base, 1.15, fresh), ""); // rounding is not a reduction
        check(format_payout_reason(slot, base, 3.0, fresh), "");

        ChallengeRecord rec{};
        record_modded_clear(rec, 0.80, slot == SLOT_STERNALJET_GAUNT);
        int32_t before = rounded_prize(base * 0.80);
        std::string before_text = std::to_string(before);
        for (int i = static_cast<int>(before_text.size()) - 3; i > 0; i -= 3) before_text.insert(static_cast<size_t>(i), ",");
        check(format_payout_reason(slot, base, 1.0, rec), "NEW BEST BONUS (PAID BEFORE: " + before_text + ")");

        record_modded_clear(rec, 2.50, slot == SLOT_STERNALJET_GAUNT);
        check(format_payout_reason(slot, base, 2.50, rec), "REPEAT CLEAR 33%");
        check(format_payout_reason(slot, base, 1.0, rec), "REPEAT CLEAR 33%");
        record_modded_clear(rec, 2.50, slot == SLOT_STERNALJET_GAUNT);
        check(format_payout_reason(slot, base, 1.0, rec), "REPEAT CLEAR 10%");
        check(format_payout_reason(slot, base, 1.0, rec, 100, ResultBet::WagerWon), "REPEAT CLEAR 10% + BET WIN");
    }

    ChallengeRecord old{};
    record_modded_clear(old, 0.7992, true);
    std::string why = format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 1.0, old);
    check(why, "NEW BEST BONUS (PAID BEFORE: 799,200)");
    assert(format_clear_results(1000000, 1.0, 200800, true, 1, why) ==
           "BASE: 1,000,000  AVG MULT x1.00" + nl + "NEW BEST BONUS (PAID BEFORE: 799,200)" + nl +
           "PAYOUT: 200,800 BOLTS" + nl + "RESUMES 1/2");
    assert(format_clear_results(1000000, 1.0, 1000000, true, 0, format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 1.0, fresh)) ==
           "BASE: 1,000,000  AVG MULT x1.00" + nl + "FINAL PAYOUT: 1,000,000 BOLTS" + nl + "RESUMES 0/2");

    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 1.0, old, 100, ResultBet::Doubled),
          "NEW BEST (BEFORE 799,200) + BET x2");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 1.0, fresh, 100, ResultBet::Doubled), "BET WON: PAYOUT x2");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 0.5, old, 100, ResultBet::Doubled), "REPEAT CLEAR 33%, BET x2");
    ChallengeRecord twice = old;
    record_modded_clear(twice, 0.5, true);
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 1000000, 0.5, twice, 100, ResultBet::Doubled), "REPEAT CLEAR 10%, BET x2");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 547800, 1.0, old, 75, ResultBet::Lost), "BET LOST: NO PAYOUT");

    ChallengeRecord part{};
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 366000, 1.0, part, 60), "");
    record_gauntlet_partial(part, 60);
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 547800, 1.0, part, 75), "NEW BEST ROUND BONUS");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 366000, 1.0, part, 60), "REPEAT 33%");
    record_gauntlet_partial(part, 60);
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, compute_gauntlet_payout(50, 1.0), 1.0, part, 50), "REPEAT 10%");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 0, 1.0, part, 0), "");
    check(format_payout_reason(SLOT_PAY_TO_SPRAY, 0, 1.0, fresh), "");
    check(format_payout_reason(SLOT_PAY_TO_SPRAY, 50000, 1.0, fresh, 100, ResultBet::None, true), "BOLT LIMIT REACHED");
    check(format_payout_reason(SLOT_STERNALJET_GAUNT, 3000000, 3.0, twice, 100, ResultBet::None, true), "NEW BEST BONUS, BOLT LIMIT");
}

void test_higher_multiplier_cap() {
    assert(std::fabs(compute_rigor_multiplier(MOD_ONE_HIT) - 2.50) < 1e-9);
    assert(std::fabs(compute_rigor_multiplier(MOD_ONE_HIT | MOD_GLASS_CANNON) - 2.875) < 1e-9);
    const uint16_t stack = MOD_ONE_HIT | MOD_GLASS_CANNON | MOD_LOW_AMMO;
    assert(compute_rigor_multiplier(stack) == 3.00);
    const double all_buffs = compute_rigor_multiplier(static_cast<uint16_t>(MOD_TURBO | MOD_IRON_RATCHET | MOD_NANO_LEECH | MOD_BOTTOMLESS | MOD_HEAVY_HITTER));
    assert(all_buffs >= 0.50 && std::fabs(all_buffs - (0.90 * 0.90 * 0.90 * 0.85 * 0.85)) < 1e-9);
    double m = compute_rigor_multiplier(stack);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], stack) == 450000);
    assert(compute_gauntlet_payout(100, m) == 3000000);
    assert(compute_gauntlet_tiered_payout(100, m, ChallengeRecord{}, true) == 6000000);
    assert(std::fabs(gauntlet_average_multiplier(49.0 * 3.0 + 2.5, 50) - 2.99) < 1e-9);

    ModdedWinStore store, loaded;
    for (int s = 0; s < NUM_SLOTS; ++s) record_modded_clear(store.profiles["slot0"][s], 3.0, s == SLOT_STERNALJET_GAUNT);
    record_modded_clear(store.profiles["slot1"][0], 2.0); // record saved under the old cap
    assert(loaded.deserialize(store.serialize()));
    for (int s = 0; s < NUM_SLOTS; ++s) assert(loaded.get("slot0", s).best_multiplier == 3.0);
    assert(loaded.get("slot1", 0).best_multiplier == 2.0);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[0], MOD_ONE_HIT, loaded.get("slot1", 0)) == 75000);

    DoubleOrNothingState d;
    int32_t w = d.lock_wager(100000); // 10%
    assert(w == 10000);
    assert(!DoubleOrNothingState::is_wager_win_capped(w, m));
    assert(d.settle_win(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], stack, ChallengeRecord{}), m) == 525000 + 60000);
    DoubleOrNothingState big;
    w = big.lock_wager(GAME_MAX_BOLTS);
    w = big.lock_wager(GAME_MAX_BOLTS);
    assert(big.settle_win(180000, m) == 180000 + DON_BET_WINNINGS_CAP);
}

void test_ammo_karma_bottomless_lock(MockMemory& mem, NativeMenuPatcher& nmp, uint32_t tbl) {
    auto text = [&](int index) {
        uint32_t ptr = mem.read_u32(tbl + static_cast<uint32_t>(index) * 16u);
        std::string out;
        for (uint32_t i = 0; i < 255; ++i) {
            uint8_t ch = mem.read_u8(ptr + i);
            if (!ch) break;
            out.push_back(static_cast<char>(ch));
        }
        return out;
    };
    int row = -1, ohd = -1;
    for (int r = 0; r < NUM_NATIVE_MODIFIERS; ++r) {
        if (MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[r]].bit == MOD_BOTTOMLESS) row = r + 1;
        if (MODIFIER_DEFS[NATIVE_MODIFIER_INDICES[r]].bit == MOD_ONE_HIT) ohd = r + 1;
    }
    assert(row > 0 && ohd > 0);
    auto title = [&](int r) { return text(1 + r); };
    auto desc = [&](int r) { return text(1 + NativeMenuPatcher::kMaxRows + r); };

    const uint16_t both = MOD_BOTTOMLESS | MOD_ONE_HIT;
    assert(!modifier_allowed(SLOT_AMMO_KARMA, MOD_BOTTOMLESS));
    assert(allowed_modifiers(SLOT_AMMO_KARMA, both) == MOD_ONE_HIT);
    assert(toggle_modifier(SLOT_AMMO_KARMA, MOD_ONE_HIT, MOD_BOTTOMLESS) == MOD_ONE_HIT);
    assert(toggle_modifier(SLOT_AMMO_KARMA, both, MOD_BOTTOMLESS) == MOD_ONE_HIT);
    assert(toggle_modifier(SLOT_AMMO_KARMA, MOD_NONE, MOD_ONE_HIT) == MOD_ONE_HIT);
    assert(toggle_modifier(SLOT_DOUBLE_NOTHING, MOD_NONE, MOD_BOTTOMLESS) == MOD_BOTTOMLESS);
    assert(toggle_modifier(SLOT_DOUBLE_NOTHING, MOD_BOTTOMLESS, MOD_BOTTOMLESS) == MOD_NONE);

    ChallengeRecord empty{};
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_BOTTOMLESS) == 150000);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], both, empty) == 375000);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], MOD_BOTTOMLESS, empty) == 148800);

    assert(nmp.apply_modded(mem, both, MenuPage::Modifiers, SLOT_AMMO_KARMA));
    assert(title(row) == "[+] BOTTOMLESS AMMO  LOCKED");
    assert(desc(row).find("not available in Ammo Karma") != std::string::npos);
    assert(desc(row).find("BOLT MULTIPLIER x2.50") != std::string::npos);
    assert(desc(ohd).find("Debuff (Bolts x2.50)") != std::string::npos);
    nmp.update_modded_prizes(mem, both);
    uint32_t r0 = addr::ARENA_MENU_TABLE + addr::MOD_ROW_BASE * addr::ARENA_MENU_STRIDE;
    assert(mem.read_i32(r0 + 8u) == native_display_prize(mem, addr::MOD_ROW_BASE, 375000, nmp.challenge_mode));

    // The challenge list shows each challenge's own multiplier.
    assert(nmp.apply_modded(mem, both, MenuPage::Challenges, SLOT_DOUBLE_NOTHING));
    assert(desc(SLOT_AMMO_KARMA).find("BOLT MULTIPLIER x2.50") != std::string::npos);
    assert(desc(SLOT_AMMO_KARMA).find("1 DEBUFF") != std::string::npos);
    assert(desc(SLOT_DOUBLE_NOTHING).find("BOLT MULTIPLIER x2.13") != std::string::npos);

    assert(nmp.apply_modded(mem, both, MenuPage::Modifiers, SLOT_DOUBLE_NOTHING));
    assert(title(row) == "[+] BOTTOMLESS AMMO  ON");

    // No roulette roll can give Ammo Karma a forbidden modifier; the line below is also filtered.
    Rng rng; rng.seed(77);
    for (int i = 0; i < 100; ++i) {
        uint16_t rolled = static_cast<uint16_t>(roll_roulette_modifier(rng, MOD_NONE));
        assert((allowed_modifiers(SLOT_AMMO_KARMA, static_cast<uint16_t>(rolled | MOD_BOTTOMLESS)) & MOD_BOTTOMLESS) == 0);
        assert((roll_roulette_modifier(rng, MOD_NONE) & MOD_BOTTOMLESS) == 0);
    }
}

void test_repeat_tiers() {
    const double normal = compute_rigor_multiplier(MOD_NONE);
    const double hard = compute_rigor_multiplier(MOD_ONE_HIT);
    ChallengeRecord r{};
    assert(repeat_tier(r, normal) == 1.0);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_NONE, r) == 150000);

    record_modded_clear(r, normal);
    assert(r.clears == 1 && r.repeats == 0 && r.best_multiplier == 1.0);
    assert(repeat_tier(r, normal) == 0.33);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_NONE, r) == 49500);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_MOD_ROULETTE], MOD_NONE, r) == 66000);
    // E1: A higher multiplier pays ONLY the difference over the old best (375,000 - 150,000 = 225,000).
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_ONE_HIT, r) == 225000);
    // A lower multiplier is still a normal repeat (33%).
    assert(repeat_tier(r, 0.9) == 0.33);

    PayToSprayState ps;
    ps.begin();
    assert(ps.final_payout_tiered(normal, r) == 99000);
    assert(ps.final_payout_tiered(hard, r) == 450000); // E1 delta: 750,000 - 300,000 = 450,000

    DoubleOrNothingState d;
    assert(d.lock_wager(20000) == 2000);
    int32_t base = compute_tiered_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], MOD_NONE, r);
    assert(base == 57800);
    assert(d.settle_win(base, normal) == 61800); // 57,800 + full 4,000 wager return

    // E2: Gauntlet full clear uses E1; partial pays full ONLY on new best_round, else 100/33/10 decay!
    assert(compute_gauntlet_tiered_payout(100, normal, r) == 330000);
    assert(compute_gauntlet_tiered_payout(100, normal, r, true) == 660000);
    assert(compute_gauntlet_tiered_payout(100, hard, r) == 1500000); // E1 delta: 2.5M - 1.0M
    ChallengeRecord gr{};
    assert(compute_gauntlet_tiered_payout(60, normal, gr) == 366000); // 1st partial -> new best R60 -> 100%
    record_gauntlet_partial(gr, 60);
    assert(gr.best_round == 60 && gr.partial_runs == 0);
    assert(compute_gauntlet_tiered_payout(60, normal, gr) == 120800); // repeat <= R60 -> 33%
    record_gauntlet_partial(gr, 50);
    assert(gr.best_round == 60 && gr.partial_runs == 1);
    assert(compute_gauntlet_tiered_payout(60, normal, gr) == 36600);  // 2nd repeat <= R60 -> 10%
    assert(compute_gauntlet_tiered_payout(75, normal, gr) == 547800 - 366000); // new best pays only the delta over old best partial
    record_gauntlet_partial(gr, 75);
    assert(gr.best_round == 75 && gr.partial_runs == 0);

    record_modded_clear(r, 0.9);
    assert(r.clears == 2 && r.repeats == 1 && r.best_multiplier == 1.0);
    assert(repeat_tier(r, normal) == 0.10);
    assert(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_NONE, r) == 15000);
    assert(ps.final_payout_tiered(normal, r) == 30000);
    assert(compute_gauntlet_tiered_payout(100, normal, r, true) == 200000);

    // E3: Double or Nothing 650k bet winnings cap even with max bolts (17.5k repeat base + 650k cap)
    d.cycle_tier(); d.cycle_tier();
    assert(d.lock_wager(GAME_MAX_BOLTS) > 0);
    assert(d.settle_win(compute_tiered_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], MOD_NONE, r), normal) == 17500 + DON_BET_WINNINGS_CAP);

    record_modded_clear(r, hard);
    assert(r.clears == 3 && r.repeats == 0 && r.best_multiplier == hard);
    assert(repeat_tier(r, hard) == 0.33);
    assert(repeat_tier(r, normal) == 0.33);
    record_modded_clear(r, hard);
    assert(r.clears == 4 && r.repeats == 1);
    assert(repeat_tier(r, hard) == 0.10);

    ModdedWinStore store;
    store.profiles["slot0"][SLOT_AMMO_KARMA] = r;
    store.profiles["slot1"][SLOT_STERNALJET_GAUNT] = ChallengeRecord{};
    record_modded_clear(store.profiles["slot1"][SLOT_STERNALJET_GAUNT], 1.15 * 1.15);
    record_modded_clear(store.profiles["unsaved"][SLOT_PAY_TO_SPRAY], 0.85);
    ModdedWinStore loaded;
    assert(loaded.deserialize(store.serialize()));
    assert(loaded.get("slot0", SLOT_AMMO_KARMA).clears == 4);
    assert(loaded.get("slot0", SLOT_AMMO_KARMA).repeats == 1);
    assert(loaded.get("slot0", SLOT_AMMO_KARMA).best_multiplier == hard);
    assert(loaded.get("slot0", SLOT_MOD_ROULETTE).clears == 0);
    assert(loaded.get("slot1", SLOT_AMMO_KARMA).clears == 0);
    assert(loaded.get("slot1", SLOT_STERNALJET_GAUNT).best_multiplier == 1.15 * 1.15);
    assert(loaded.get("unsaved", SLOT_PAY_TO_SPRAY).clears == 1);
    assert(loaded.get("slot2", SLOT_AMMO_KARMA).clears == 0);
    assert(!loaded.deserialize("corrupt"));
    assert(!loaded.deserialize("UYA_ARENA_WINS 1\nslot0 9 1 0 1\n"));
    assert(loaded.get("slot0", SLOT_AMMO_KARMA).clears == 4);

    // Menu values use modded records while leaving vanilla win counts untouched.
    MockMemory mem;
    const uint32_t tbl = 0x00400000u;
    mem.write_u32(addr::TEXT_TABLE_PTR, tbl);
    auto seed = [&](int idx, int32_t key) {
        mem.write_u32(tbl + idx * 16u, 0x00410000u + idx * 16u);
        mem.write_i32(tbl + idx * 16u + 4u, key);
    };
    seed(0, addr::HEADER_TEXT_ID);
    for (int i = 0; i < NativeMenuPatcher::kMaxRows; ++i) {
        uint32_t row = addr::ARENA_MENU_TABLE + (addr::MOD_ROW_BASE + i) * addr::ARENA_MENU_STRIDE;
        mem.write_i32(row + 0x14u, 0x2000 + i);
        mem.write_i32(row + 0x18u, 0x3000 + i);
        seed(1 + i, 0x2000 + i);
        seed(1 + NativeMenuPatcher::kMaxRows + i, 0x3000 + i);
    }
    mem.write_u8(addr::ARENA_WINS_BASE + 4, 1);
    NativeMenuPatcher n;
    assert(n.init_snapshot(mem, 0x00500000u));
    n.records = store.profiles["slot0"];
    uint32_t row = addr::ARENA_MENU_TABLE + 4u * addr::ARENA_MENU_STRIDE;
    assert(n.apply_modded(mem, MOD_NONE, MenuPage::Challenges, SLOT_AMMO_KARMA));
    assert(mem.read_i32(row + 8u) == native_display_prize(mem, 4, 15000, false));
    assert(n.apply_modded(mem, MOD_ONE_HIT | MOD_GLASS_CANNON, MenuPage::Challenges, SLOT_AMMO_KARMA));
    // E1: preview for new best mult shows the delta over old best (2.50 -> 2.875)
    int desired = compute_tiered_bonus(CHALLENGE_DEFS[0], MOD_ONE_HIT | MOD_GLASS_CANNON, store.profiles["slot0"][0]);
    assert(mem.read_i32(row + 8u) == native_display_prize(mem, 4, desired, false));
    assert(n.apply_modded(mem, MOD_NONE, MenuPage::Modifiers, SLOT_AMMO_KARMA));
    uint32_t row2 = row + addr::ARENA_MENU_STRIDE;
    assert(mem.read_i32(row2 + 8u) == 15000);
    n.update_modded_prizes(mem, MOD_NONE);
    assert(mem.read_i32(row + 8u) == native_display_prize(mem, 4, 15000, false));
    assert(mem.read_u8(addr::ARENA_WINS_BASE + 4) == 1);
}

void test_extended_challenges() {
    const int32_t prizes[4] = {150000, 200000, 300000, 175000};
    assert(CHALLENGE_DEFS[SLOT_AMMO_KARMA].base_bonus_bolts < CHALLENGE_DEFS[SLOT_MOD_ROULETTE].base_bonus_bolts);
    assert(CHALLENGE_DEFS[SLOT_MOD_ROULETTE].base_bonus_bolts < CHALLENGE_DEFS[SLOT_PAY_TO_SPRAY].base_bonus_bolts);
    assert(CHALLENGE_DEFS[SLOT_STERNALJET_GAUNT].base_bonus_bolts == 1000000);
    assert(generate_gauntlet_100(1u).size() == 100);
    assert(!is_standard_challenge(SLOT_STERNALJET_GAUNT));

    auto waves = generate_standard_25();
    assert(waves.size() == 25);
    int floods = 0;
    for (int i = 0; i < 25; ++i) {
        const auto& w = waves[i];
        int r = i + 1;
        assert(w.round_1based == r);
        bool flood = r == 10 || r == 20 || r == 25;
        assert((w.kind == SpecialRound::Flood) == flood);
        floods += flood ? 1 : 0;
        assert(w.enemies[2] <= 4 && w.enemies[3] <= 10 && w.enemies[4] <= 9 && w.enemies[5] <= 8);
        int ground = w.enemies[2] + w.enemies[3] + w.enemies[4] + w.enemies[5];
        assert(ground > 0 && ground <= 24 && w.enemies[8] <= 24);
        for (int b : {9, 10, 11}) assert(w.enemies[b] == 0);
    }
    auto total = [](const GauntletRound& w) {
        int n = 0;
        for (uint8_t e : w.enemies) n += e;
        return n;
    };
    assert(floods == 3);
    assert(total(waves[0]) < total(waves[8]));
    assert(total(waves[9]) < total(waves[19]) && total(waves[19]) < total(waves[24]));
    assert(total(waves[10]) < total(waves[18]));

    MockMemory mem;
    for (uint32_t i = 0; i < 16; ++i) mem.write_u8(addr::CHAL_TABLE + i, static_cast<uint8_t>(i + 1));
    RoundPatchGuard guard;
    assert(!guard.apply_standard_25(mem, 0));
    const uint32_t buf = 0x00600000u;
    assert(guard.apply_standard_25(mem, buf));
    assert(mem.read_u32(addr::CHAL_TABLE) == 25u);
    assert(mem.read_u32(addr::CHAL_TABLE + 4) == buf);
    assert(mem.read_u32(addr::CHAL_TABLE + 8) == buf + 0x500u);
    for (int i = 0; i < 25; ++i)
        for (int b = 0; b < 12; ++b)
            assert(mem.read_u8(buf + static_cast<uint32_t>(i * 12 + b)) == waves[i].enemies[b]);
    guard.restore(mem);
    for (uint32_t i = 0; i < 16; ++i) assert(mem.read_u8(addr::CHAL_TABLE + i) == static_cast<uint8_t>(i + 1));

    // Farming rules remain unchanged for every extended challenge.
    for (int c = 0; c < 4; ++c) {
        ChallengeSlot slot = static_cast<ChallengeSlot>(c);
        assert(is_standard_challenge(slot));
        assert(CHALLENGE_DEFS[c].base_bonus_bolts == prizes[c]);
        assert(prizes[c] < 1000000);
        ChallengeRecord r{};
        assert(compute_tiered_bonus(CHALLENGE_DEFS[c], MOD_NONE, r) == prizes[c]);
        record_modded_clear(r, 1.0);
        assert(compute_tiered_bonus(CHALLENGE_DEFS[c], MOD_NONE, r) == rounded_prize(prizes[c] * 0.33));
        assert(compute_tiered_bonus(CHALLENGE_DEFS[c], MOD_ONE_HIT, r) == rounded_prize(prizes[c] * 1.5));
        record_modded_clear(r, 1.0);
        assert(compute_tiered_bonus(CHALLENGE_DEFS[c], MOD_NONE, r) == rounded_prize(prizes[c] * 0.10));
        int32_t best = compute_bolt_bonus(CHALLENGE_DEFS[c], MOD_ONE_HIT | MOD_GLASS_CANNON | MOD_LOW_AMMO);
        assert(best == prizes[c] * 3);
        assert(limited_award(GAME_MAX_BOLTS - 100, best) == 100);
    }

    assert(DON_BET_WINNINGS_CAP == 650000);
    assert(!DoubleOrNothingState::is_wager_win_capped(325000, 1.0));
    assert(DoubleOrNothingState::is_wager_win_capped(325100, 1.0));
    DoubleOrNothingState don;
    assert(don.lock_wager(10000000) == 1000000);
    int32_t don_max = don.settle_win(525000, 3.0);
    assert(don_max == 1175000);
    assert(format_don_risk_line(1000000, don_max) == "RISK 1,000,000 TO WIN UP TO 1,175,000");

    // Ammo Karma: random selection, one eligible gun, caps, pickups and restoration.
    assert(karma_start_ammo(0) == 0 && karma_ammo_cap(0) == 0 && karma_kill_refill(0) == 0);
    assert(karma_start_ammo(1) == 1 && karma_ammo_cap(1) == 1 && karma_kill_refill(1) == 1);
    const int guns[4] = {39, 47, 16, 119};
    for (int c = 0; c < 3; ++c) {
        int g = guns[c];
        mem.write_u8(addr::ITEM_OWNED + g, 1);
        mem.write_u8(addr::ITEM_WEAPON_ROWS + g, static_cast<uint8_t>(g));
        mem.write_i32(addr::ITEM_AMMO + g * 4, weapon_max_ammo(mem, g));
    }
    mem.write_u8(addr::ITEM_WEAPON_ROWS + 119, 119);
    auto ammo = [&](int g) { return addr::ITEM_AMMO + static_cast<uint32_t>(g) * 4u; };
    AmmoKarmaState k;
    int seen47 = 0, seen16 = 0;
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        k.rng.seed(seed);
        k.begin(mem);
        auto r = k.apply_kill_refill(mem, 39);
        assert(r.guns_refilled == 1 && r.refilled_gun != 39);
        seen47 += r.refilled_gun == 47;
        seen16 += r.refilled_gun == 16;
        k.end();
    }
    assert(seen47 > 0 && seen16 > 0);

    k.begin(mem);
    for (int n = 0; n < 100; ++n) {
        k.apply_kill_refill(mem, 9);
        for (int c = 0; c < 3; ++c)
            assert(mem.read_i32(ammo(guns[c])) <= karma_ammo_cap(weapon_max_ammo(mem, guns[c])));
    }
    assert(k.apply_kill_refill(mem, 9).guns_refilled == 0);
    assert(mem.read_i32(ammo(47)) == 75 && mem.read_i32(ammo(16)) == 7 && mem.read_i32(ammo(39)) == 15);

    mem.write_i32(ammo(47), 73);
    k.note_ammo_spent(47, 73);
    auto partial = k.apply_kill_refill(mem, 39);
    assert(partial.refilled_gun == 47 && partial.refilled_amount == 2 && mem.read_i32(ammo(47)) == 75);

    mem.write_i32(ammo(16), 0);
    int only = k.apply_kill_refill(mem, 47).refilled_gun;
    assert(only == 16 && mem.read_i32(ammo(16)) == 2);
    mem.write_i32(ammo(16), 15); // pickup
    assert(k.enforce_ammo_ceiling(mem) == 1);
    assert(mem.read_i32(ammo(16)) == 2);
    assert(mem.read_i32(ammo(119)) == 0);
    k.end();
    for (int c = 0; c < 3; ++c) assert(mem.read_i32(ammo(guns[c])) == weapon_max_ammo(mem, guns[c]));
    mem.write_i32(ammo(16), 14); // normal pickups work again after the challenge
    assert(k.enforce_ammo_ceiling(mem) == 0 && mem.read_i32(ammo(16)) == 14);

    // Pay to Spray 25-round economy stays bounded.
    PayToSprayState ps;
    ps.begin_standard();
    assert(ps.pot == 300000);
    assert(ps.on_gun_shot(39, 100) == 300 && ps.pot == 299700);
    assert(ps.on_kill(WRENCH_ITEM_ID) == 2000 && ps.pot == 301700);
    for (int n = 0; n < 300; ++n) ps.on_gun_shot(47, 150);
    assert(ps.pot > 250000 && ps.pot < 302000);
    for (int n = 0; n < 400; ++n) ps.on_kill(WRENCH_ITEM_ID);
    assert(ps.pot == PAY_TO_SPRAY_POT_CAP);
    assert(ps.final_payout(3.0) == 1125000);
    for (int n = 0; n < 1000; ++n) ps.on_gun_shot(16, 1);
    assert(ps.pot == 0);
    assert(PayToSprayState::standard_shot_cost(254, 10000) >= 10);
    ps.end();
    ps.begin(100000);
    assert(!ps.standard_25);
}

void test_pay_to_spray_cost_table() {
    struct Cost { uint8_t id; int32_t bolts; };
    const Cost expected[] = {
        {151, 5000},
        {95, 3000},
        {19, 2500},
        {119, 2000},
        {87, 2000},
        {111, 1500},
        {21, 1250},
        {16, 1000},
        {71, 1250},
        {55, 1000},
        {22, 750},
        {103, 750},
        {63, 750},
        {79, 600},
        {39, 300},
        {127, 300},
        {17, 175},
        {47, 150}
    };
    PayToSprayState ps;
    for (const auto& e : expected) {
        const int mx = weapon_max_ammo_for_row(e.id);
        assert(mx > 0);
        ps.begin_standard();
        assert(ps.on_gun_shot(e.id, mx) == e.bolts);
        assert(ps.pot == PAY_TO_SPRAY_POT - e.bolts);
        // Upgraded ammunition capacity doesn't change the price.
        assert(PayToSprayState::standard_shot_cost(e.id, mx * 2) == e.bolts);
    }
    for (int id : UYA_GUNS) {
        bool listed = false;
        for (const auto& e : expected) listed = listed || e.id == id;
        assert(listed || weapon_max_ammo_for_row(static_cast<uint8_t>(id)) == 0);
    }
    using P = PayToSprayState;
    assert(P::standard_shot_cost(WRENCH_ITEM_ID, 1) == 0);
    // N60 Storm fires every 14 frames; Shock Blaster every 33.
    assert(P::standard_shot_cost(47, 150) < P::standard_shot_cost(39, 30));
    assert(P::standard_shot_cost(47, 150) * 33 >= P::standard_shot_cost(39, 30) * 14);
    for (const auto& e : expected)
        assert(P::standard_shot_cost(151, 25) >= e.bolts);
    assert(P::standard_shot_cost(254, 10000) >= 150);

    ps.begin_standard();
    ps.on_gun_shot(151, 25);
    assert(ps.on_kill(WRENCH_ITEM_ID) == 2000 && ps.pot == 297000);
    // Model mixed run across roughly 344 enemies.
    ps.begin_standard();
    for (int i = 0; i < 150; ++i) ps.on_gun_shot(39, 30);   // ~100 kills
    for (int i = 0; i < 480; ++i) ps.on_gun_shot(47, 150);  // ~120 kills
    for (int i = 0; i < 20; ++i) ps.on_gun_shot(119, 8);    // ~80 kills
    for (int i = 0; i < 10; ++i) ps.on_gun_shot(95, 8);     // ~44 kills
    const int drained = PAY_TO_SPRAY_POT - ps.pot;
    assert(drained >= 150000 && drained <= 210000);
}

void test_pay_to_spray_hud() {
    PayToSprayState ps;
    PayToSprayHud h;
    ps.begin_standard();
    assert(PayToSprayHud::pot_text(ps.pot) == "POT 300,000");
    assert(h.spent_text().empty());
    assert(h.second_text(ps.pot, ps.start_pot).empty());

    assert(PayToSprayState::standard_shot_cost(39, 30) == 300);
    for (int i = 0; i < 5; ++i) {
        h.spend(ps.on_gun_shot(39, 30));
        h.tick();
    }
    assert(ps.pot == 298500);
    assert(h.spent_text() == "-1,500");

    h.gain(ps.on_kill(WRENCH_ITEM_ID), ps.pot);
    assert(ps.pot == 300500);
    assert(h.second_text(ps.pot, ps.start_pot) == "+2,000");
    assert(h.second_color(ps.pot, ps.start_pot) == PayToSprayHud::GREEN);
    assert(h.spent_text() == "-1,500");

    for (int i = 0; i < PayToSprayHud::DURATION_FRAMES; ++i) h.tick();
    assert(h.spent_text().empty());
    assert(h.second_text(ps.pot, ps.start_pot).empty());
    h.spend(0);
    assert(h.spent_text().empty());
    h.spend(40);
    assert(h.spent_text() == "-40");

    assert(!PayToSprayHud::low(75000, 300000));
    assert(PayToSprayHud::low(74999, 300000));
    ps.pot = 74999;
    assert(h.second_text(ps.pot, ps.start_pot) == "LOW POT - USE WRENCH");
    assert(h.second_color(ps.pot, ps.start_pot) == PayToSprayHud::ORANGE);
    ps.pot = 0;
    assert(PayToSprayHud::pot_text(ps.pot) == "POT 0");
    assert(h.second_text(ps.pot, ps.start_pot) == "POT EMPTY");
    assert(h.second_color(ps.pot, ps.start_pot) == PayToSprayHud::RED);

    ps.pot = PAY_TO_SPRAY_POT_CAP - 500;
    h.gain(ps.on_kill(WRENCH_ITEM_ID), ps.pot);
    assert(ps.pot == PAY_TO_SPRAY_POT_CAP);
    assert(h.second_text(ps.pot, ps.start_pot) == "+500");
    h.clear();
    h.gain(ps.on_kill(WRENCH_ITEM_ID), ps.pot);
    assert(ps.pot == PAY_TO_SPRAY_POT_CAP);
    assert(h.second_text(ps.pot, ps.start_pot) == "POT MAX");
    h.clear();
    assert(h.spent_text().empty() && h.second_text(300000, 300000).empty());

    // Same payout under normal host rounding and under the game's PS2 rounding mode.
    int previous_rounding = std::fegetround();
    for (int mode : {FE_TONEAREST, FE_TOWARDZERO}) {
        std::fesetround(mode);
        volatile double mult = compute_rigor_multiplier(MOD_GLASS_CANNON);
        ps.pot = 375000;
        int32_t capped = ps.final_payout(mult);
        ps.pot = 299960;
        int32_t regular = ps.final_payout(mult);
        ps.pot = 300000;
        int32_t repeat = ps.final_payout(mult, 0.33);
        char label[32];
        std::snprintf(label, sizeof(label), "%.2f", static_cast<double>(mult));
        int32_t below = rounded_prize(431249);
        int32_t one = rounded_prize(300000);
        std::fesetround(previous_rounding);
        assert(capped == 431300);
        assert(regular == 345000); // 299,960 x 1.15 = 344,954
        assert(repeat == 113900);  // 300,000 x 1.15 x 0.33 = 113,850
        assert(std::string(label) == "1.15");
        assert(below == 431200);
        assert(one == 300000);
    }
}

int main() {
    MockMemory mem;

    // 1. Test Ammo Karma kill attribution & refill-all-EXCEPT-killer + chained death ignore
    // Own Shock Blaster (39, V1 max 30), N60 Storm (47, V1 max 150), Plasma Coil (16, V1 max 15)
    mem.write_u8(addr::ITEM_OWNED + 39, 1); mem.write_u8(addr::ITEM_WEAPON_ROWS + 39, 39); mem.write_i32(addr::ITEM_AMMO + 39 * 4, 5);
    mem.write_u8(addr::ITEM_OWNED + 47, 1); mem.write_u8(addr::ITEM_WEAPON_ROWS + 47, 47); mem.write_i32(addr::ITEM_AMMO + 47 * 4, 20);
    mem.write_u8(addr::ITEM_OWNED + 16, 1); mem.write_u8(addr::ITEM_WEAPON_ROWS + 16, 16); mem.write_i32(addr::ITEM_AMMO + 16 * 4, 1);
    // Unowned gun: Nitro Launcher (119)
    mem.write_u8(addr::ITEM_OWNED + 119, 0); mem.write_i32(addr::ITEM_AMMO + 119 * 4, 0);

    AmmoKarmaState karma;
    karma.rng.seed(2026);
    karma.begin(mem);
    assert(mem.read_i32(addr::ITEM_AMMO + 39 * 4) == 8);
    assert(mem.read_i32(addr::ITEM_AMMO + 47 * 4) == 38);
    assert(mem.read_i32(addr::ITEM_AMMO + 16 * 4) == 4);

    // Build a fake enemy moby with damage record: weapon+0x17 = 39 (Shock Blaster)
    uint32_t moby = 0x019AB880u, pvar = 0x01A20000u, dmgrec = 0x01A24A90u;
    mem.write_u16(moby + addr::MOBY_OCLASS, 6610);
    mem.write_u16(moby + addr::MOBY_MODE, 0x20);
    mem.write_u32(moby + addr::MOBY_PVARS, pvar);
    mem.write_u32(pvar, dmgrec);
    mem.write_u8(dmgrec + addr::DMGREC_WEAPON, 39);

    auto r1 = karma.on_record_death(mem, moby);
    assert(r1.valid_kill && r1.killer_weapon == 39 && r1.guns_refilled == 1);
    assert(r1.refilled_gun == 47 || r1.refilled_gun == 16);
    assert(mem.read_i32(addr::ITEM_AMMO + 39 * 4) == 8);   // Shock Blaster NOT refilled!
    assert(mem.read_i32(addr::ITEM_AMMO + 47 * 4) == 38 + (r1.refilled_gun == 47 ? 15 : 0));
    assert(mem.read_i32(addr::ITEM_AMMO + 16 * 4) == 4 + (r1.refilled_gun == 16 ? 2 : 0));
    assert(mem.read_i32(addr::ITEM_AMMO + 119 * 4) == 0);  // Unowned untouched!

    // Chained death (weapon == 255) must be ignored!
    mem.write_i32(addr::ITEM_AMMO + 47 * 4, 10);
    karma.note_ammo_spent(47, 10);
    mem.write_u8(dmgrec + addr::DMGREC_WEAPON, 0xFF);
    auto r2 = karma.on_record_death(mem, moby);
    assert(!r2.valid_kill && r2.guns_refilled == 0);
    assert(mem.read_i32(addr::ITEM_AMMO + 47 * 4) == 10);

    // Unauthorized ammo increase (e.g., vendor Max out Ammo direct write) must be clamped back!
    mem.write_i32(addr::ITEM_AMMO + 39 * 4, 30);
    mem.write_i32(addr::ITEM_AMMO + 47 * 4, 150);
    int clamped = karma.enforce_ammo_ceiling(mem);
    assert(clamped == 2);
    assert(mem.read_i32(addr::ITEM_AMMO + 39 * 4) == 8);
    assert(mem.read_i32(addr::ITEM_AMMO + 47 * 4) == 10);

    karma.end();
    assert(!karma.active);
    assert(mem.read_i32(addr::ITEM_AMMO + 39 * 4) == 5);
    assert(mem.read_i32(addr::ITEM_AMMO + 47 * 4) == 20);
    assert(mem.read_i32(addr::ITEM_AMMO + 16 * 4) == 1);

    // 2. Test take_damage health-delta adjustments (using actual delta 10->5 = 5)
    assert(adjust_health_after_damage(10, 5, MOD_NONE) == 5);
    assert(adjust_health_after_damage(10, 5, MOD_GLASS_CANNON) == 0); // 5 - 5 = 0
    assert(adjust_health_after_damage(20, 15, MOD_GLASS_CANNON) == 10); // 15 - 5 = 10
    assert(adjust_health_after_damage(10, 5, MOD_IRON_RATCHET) == 7); // 5 + 5/2 = 7
    assert(adjust_health_after_damage(10, 5, MOD_ONE_HIT) == 0);

    // 3. Test non-compounding Turbo speed
    float sp = 0.0f;
    assert(compute_turbo_speed(0.1028f, 1.40f, sp) && std::fabs(sp - 0.14392f) < 0.001f);
    assert(!compute_turbo_speed(0.0f, 1.40f, sp));
    assert(!compute_turbo_speed(5.0f, 1.40f, sp)); // rejects insane target

    // 4. Test rigor-weighted bolt multiplier & bonus
    assert(std::fabs(compute_rigor_multiplier(MOD_NONE) - 1.0) < 1e-6);
    assert(std::fabs(compute_rigor_multiplier(MOD_GLASS_CANNON | MOD_LOW_AMMO) - (1.15 * 1.15)) < 1e-6);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_NONE) == 150000);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_PAY_TO_SPRAY], MOD_NONE) == 300000);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_DOUBLE_NOTHING], MOD_NONE) == 175000);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_STERNALJET_GAUNT], MOD_NONE) == 1000000);
    assert(limited_award(1000, 50000) == 50000);
    assert(limited_award(GAME_MAX_BOLTS - 123, 50000) == 123);
    assert(limited_award(GAME_MAX_BOLTS, 50000) == 0);
    assert(limited_award(2147483647, 2147483647) == 0);
    assert(rounded_prize(99999980) == GAME_MAX_BOLTS);
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_MOD_ROULETTE], MOD_NONE) == 200000);
    {
        uint16_t buffs = 0, debuffs = 0;
        for (int i = 0; i < NUM_MODIFIERS; ++i) {
            const auto& d = MODIFIER_DEFS[i];
            assert(d.is_buff != d.is_debuff);
            if (d.is_buff) {
                buffs |= d.bit;
                assert(d.rigor > 0.0 && d.rigor < 1.0);
                assert(compute_rigor_multiplier(d.bit) < 1.0);
                assert(d.color_rgba == BUFF_COLOR);
            } else {
                debuffs |= d.bit;
                assert(d.rigor > 1.0);
                assert(compute_rigor_multiplier(d.bit) > 1.0);
                assert(d.color_rgba == DEBUFF_COLOR);
            }
        }
        assert(MODIFIER_DEFS[3].is_buff); // Turbo makes dodging easier.
        for (unsigned mask = 0; mask < (1u << NUM_MODIFIERS); ++mask) {
            double m = compute_rigor_multiplier(static_cast<uint16_t>(mask));
            if (mask && (mask & debuffs) == 0) {
                assert(m < 1.0);
                if (mask == MOD_BOTTOMLESS) assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], mask) == 150000);
                else assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], mask) < 150000);
            }
            if (mask && (mask & buffs) == 0) {
                assert(m > 1.0);
                assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], mask) > 150000);
            }
            double raw = 1.0;
            for (int i = 0; i < NUM_MODIFIERS; ++i) {
                if (mask & MODIFIER_DEFS[i].bit) raw *= MODIFIER_DEFS[i].rigor;
            }
            assert(m >= 0.50 && m <= 3.00);
            for (int i = 0; i < NUM_MODIFIERS; ++i) {
                const auto& d = MODIFIER_DEFS[i];
                if (mask & d.bit) continue;
                double next = compute_rigor_multiplier(static_cast<uint16_t>(mask | d.bit));
                double expected = std::clamp(raw * d.rigor, 0.50, 3.00);
                assert(std::fabs(next - expected) < 1e-9);
                if (d.is_buff) assert(next <= m);
                if (d.is_debuff) assert(next >= m);
            }
            for (int c = 0; c < 2; ++c) {
                int prize = compute_bolt_bonus(CHALLENGE_DEFS[c], mask);
                assert(prize > 0 && prize <= GAME_MAX_BOLTS && prize % 100 == 0);
            }
        }
        double dm = compute_rigor_multiplier(debuffs);
        assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], debuffs) == static_cast<int>(std::llround(150000 * dm / 100.0)) * 100);
        assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_TURBO) == 135000);
        assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_ONE_HIT) == 375000);
        assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_AMMO_KARMA], MOD_GLASS_CANNON | MOD_TURBO) == 155300);
    }
    assert(compute_bolt_bonus(CHALLENGE_DEFS[SLOT_PAY_TO_SPRAY], MOD_GLASS_CANNON) > 0);

    // 5. Test MOD ROULETTE never rolls experimental modifiers AND always rolls a debuff (C)
    Rng rng; rng.seed(12345);
    for (int i = 0; i < 200; ++i) {
        ModBit m = roll_roulette_modifier(rng, MOD_NONE);
        assert(has_any_debuff(m));
        assert((m & (MOD_ARMORED_FOES | MOD_HEAVY_HITTER)) == 0);
    }

    // 5b. Test A (Gauntlet crash-only resume), B (Native HUD readout), D (Clear results), E3 (Bet WIN cap string)
    {
        GauntletResumeData rd{};
        rd.valid = true;
        rd.round_1based = 56;
        rd.max_round_reached = 56;
        rd.roulette_mods = MOD_GLASS_CANNON;
        rd.r75_bet_all = false;
        rd.rng_state = 0x12345678u;
        rd.gauntlet_seed = 0xABCDEF01u;
        rd.resumes_used = 1;
        rd.in_progress = true;
        rd.cleared_mult_sum = 55.0 + 1.15;
        rd.cleared_mult_count = 56;
        GauntletResumeData parsed{};
        assert(deserialize_gauntlet_resume(serialize_gauntlet_resume(rd), parsed) == ResumeLoadStatus::Ok);
        assert(parsed.valid && parsed.round_1based == 56 && parsed.roulette_mods == MOD_GLASS_CANNON);
        assert(parsed.resumes_used == 1 && parsed.in_progress);
        assert(parsed.r75_bet_all == false);
        assert(std::fabs(parsed.cleared_mult_sum - (55.0 + 1.15)) < 1e-9 && parsed.cleared_mult_count == 56);
        assert(gauntlet_resumes_left(0) == 2 && gauntlet_resumes_left(1) == 1 && gauntlet_resumes_left(2) == 0);
        assert(deserialize_gauntlet_resume("UYA_GAUNTLET_RESUME 1\n56 56 2 0 1 1\n", parsed) == ResumeLoadStatus::BadFormat);
        assert(!parsed.valid);
        rd.r75_bet_all = true;
        assert(deserialize_gauntlet_resume(serialize_gauntlet_resume(rd), parsed) == ResumeLoadStatus::Ok);
        assert(parsed.r75_bet_all); // resume keeps the R75 run-payout bet; it is not refunded or re-offered
        assert(menu_page_rows(MenuPage::Modifiers, SLOT_STERNALJET_GAUNT, 0, 0) == 1);
        assert(menu_page_rows(MenuPage::Modifiers, SLOT_STERNALJET_GAUNT, 0, 56) == 2);

        {
            std::string current = serialize_gauntlet_resume(rd);
            GauntletResumeData check{};
            assert(deserialize_gauntlet_resume(current, check) == ResumeLoadStatus::Ok);
            assert(gauntlet_resume_version_compatible(check));
            std::string old = current;
            size_t at = old.find(MOD_VERSION_TAG);
            assert(at != std::string::npos);
            old.replace(at, std::string(MOD_VERSION_TAG).size(), "0.1.0");
            assert(deserialize_gauntlet_resume(old, check) == ResumeLoadStatus::Ok);
            assert(!gauntlet_resume_version_compatible(check));
            check.mod_version.clear();
            assert(!gauntlet_resume_version_compatible(check));

            PendingBetRecord legacyBet{};
            assert(deserialize_pending_bet("UYA_DON_PENDING 1 0.1.0\n250000 1700000000 slot0\n", legacyBet) == ResumeLoadStatus::Ok);
            assert(legacyBet.valid && legacyBet.amount == 250000);
            assert(bolts_after_pending_bet_loss(400000, legacyBet.amount) == 150000);
        }

        PendingBetRecord pb{};
        pb.amount = 250000;
        pb.timestamp = 1700000000;
        pb.profile = "slot0";
        PendingBetRecord pbo{};
        assert(deserialize_pending_bet(serialize_pending_bet(pb), pbo) == ResumeLoadStatus::Ok);
        assert(pbo.valid && pbo.amount == 250000 && pbo.profile == "slot0" && pbo.timestamp == 1700000000);
        assert(deserialize_pending_bet("UYA_DON_PENDING 9 0.1.0\n1 2 slot0\n", pbo) == ResumeLoadStatus::BadFormat);
        assert(bolts_after_pending_bet_loss(100000, 250000) == 0);
        assert(bolts_after_pending_bet_loss(400000, 250000) == 150000);
        assert(std::fabs(gauntlet_average_multiplier(50.0 + 1.5, 51) - (51.5 / 51.0)) < 1e-9);
        std::string avg = format_clear_results(366000, 1.23, 1000, true, 1);
        assert(avg.find("AVG MULT x1.23") != std::string::npos);
        assert(avg.find("RESUMES 1/2") != std::string::npos);
        std::string risk = format_don_risk_line(2000000, 175000 * 3 + DON_BET_WINNINGS_CAP);
        assert(risk == "RISK 2,000,000 TO WIN UP TO 1,175,000");

        std::string hud = format_native_hud_readout(MOD_GLASS_CANNON, 1.15, true, 84200, false, MOD_NONE);
        assert(hud.find("POT: 84,200") != std::string::npos && hud.find("1.15") != std::string::npos);
        std::string splash = format_native_hud_readout(MOD_ONE_HIT, 2.50, false, 0, true, MOD_ONE_HIT);
        assert(splash.find("ROULETTE:") != std::string::npos && splash.find("One-Hit") != std::string::npos);
        std::string res = format_clear_results(60000, 1.50, 90000);
        assert(res.find("BASE: 60,000") != std::string::npos && res.find("1.50") != std::string::npos && res.find("90,000") != std::string::npos);
    }

    // 6. Test Save-Safe WinCountGuard
    mem.write_u8(addr::ARENA_WINS_BASE + 0, 2);
    mem.write_u8(addr::ARENA_ALL_DONE, 0);
    WinCountGuard wg;
    wg.snapshot(mem);
    mem.write_u8(addr::ARENA_WINS_BASE + 0, 3);
    mem.write_u8(addr::ARENA_ALL_DONE, 1);
    assert(wg.enforce(mem));
    assert(mem.read_u8(addr::ARENA_WINS_BASE + 0) == 2);
    assert(mem.read_u8(addr::ARENA_ALL_DONE) == 0);

    // 7. Test RoundPatchGuard backup & restore
    for (uint32_t i = 0; i < 120; ++i) mem.write_u8(addr::CHAL_0_ROWS + i, static_cast<uint8_t>(i & 0xFF));
    RoundPatchGuard rpg;
    rpg.apply_ammo_karma_waves(mem);
    assert(mem.read_u8(addr::CHAL_0_ROWS + 9 * 12 + 9) == 1); // Scorpio finale
    rpg.restore(mem);
    assert(mem.read_u8(addr::CHAL_0_ROWS + 9 * 12 + 9) == static_cast<uint8_t>((9 * 12 + 9) & 0xFF));

    // 8. Test NativeMenuPatcher snapshot, Modded rewrite, and exact Retail restore
    const uint32_t kTextTbl = 0x00400000u;
    const uint32_t kGuestBuf = 0x00500000u;
    mem.write_u32(addr::TEXT_TABLE_PTR, kTextTbl);
    // Seed 11 text entries: header 0xC44 + 5 titles + 5 descs
    auto seed_text = [&](int idx, int32_t key, uint32_t ptr) {
        mem.write_u32(kTextTbl + idx * 16u, ptr);
        mem.write_i32(kTextTbl + idx * 16u + 4u, key);
    };
    seed_text(0, addr::HEADER_TEXT_ID, 0x00410000u);
    for (int s = 0; s < NativeMenuPatcher::kMaxRows; ++s) {
        uint32_t ra = addr::ARENA_MENU_TABLE + static_cast<uint32_t>(addr::MOD_ROW_BASE + s) * addr::ARENA_MENU_STRIDE;
        mem.write_u8 (ra + 0x00u, 1);
        mem.write_i32(ra + 0x08u, 5000 + s * 100);
        mem.write_i32(ra + 0x14u, 0x2000 + s);
        mem.write_i32(ra + 0x18u, 0x3000 + s);
        mem.write_i32(ra + 0x20u, 0x123);
        seed_text(1 + s,                          0x2000 + s, 0x00411000u + s * 16u);
        seed_text(1 + NativeMenuPatcher::kMaxRows + s, 0x3000 + s, 0x00412000u + s * 16u);
    }
    NativeMenuPatcher nmp;
    assert(nmp.init_snapshot(mem, kGuestBuf));
    assert(nmp.found_texts == 17);
    assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Challenges, SLOT_AMMO_KARMA));
    // Verify text_table header redirected to guest_block and contains "MODDED CHALLENGES"
    uint32_t hdr_ptr = mem.read_u32(kTextTbl);
    assert(hdr_ptr == kGuestBuf);
    assert(mem.read_u8(hdr_ptr) == 'M' && mem.read_u8(hdr_ptr + 1) == 'O');
    // Verify Modifiers page writes "MODIFIERS" header and ON/OFF rows
    assert(nmp.apply_modded(mem, MOD_GLASS_CANNON, MenuPage::Modifiers, SLOT_AMMO_KARMA));
    assert(mem.read_u8(hdr_ptr) == 'M' && mem.read_u8(hdr_ptr + 3) == 'I');
    assert(mem.read_u8(mem.read_u32(kTextTbl + 16u)) == 'S'); // START CHALLENGE
    uint32_t r4_title = mem.read_u32(kTextTbl + 32u);
    assert(mem.read_u8(r4_title) == '[' && mem.read_u8(r4_title + 1) == '-'); // [-] DOUBLE DAMAGE ON
    // Verify row 4 unlocked with wave kind=0, id=0, and Ammo Karma prize
    uint32_t r4 = addr::ARENA_MENU_TABLE + 4u * addr::ARENA_MENU_STRIDE;
    assert(mem.read_u8(r4) == 0 && mem.read_i32(r4 + 0x20u) == 0);
    mem.write_u8(addr::ARENA_WINS_BASE + 4, 2);
    assert(native_display_prize(mem, 4, 5000, false) == 50000);
    assert(native_display_prize(mem, 4, 5000, true) == 5000);
    mem.write_u8(addr::ARENA_WINS_BASE + 4, 0);
    suppress_native_mod_prizes(mem);
    for (int s = 0; s < NUM_SLOTS; ++s)
        assert(mem.read_i32(addr::ARENA_MENU_TABLE + (addr::MOD_ROW_BASE + s) * addr::ARENA_MENU_STRIDE + 8) == 0);

    // Double or Nothing warning and exact, comma-separated wager for every tier.
    {
        auto desc_text = [&](int slot) {
            uint32_t ptr = mem.read_u32(kTextTbl + static_cast<uint32_t>(1 + NativeMenuPatcher::kMaxRows + slot) * 16u);
            std::string out;
            for (uint32_t i = 0; i < 255; ++i) {
                uint8_t ch = mem.read_u8(ptr + i);
                if (!ch) break;
                out.push_back(static_cast<char>(ch));
            }
            return out;
        };
        auto title_text = [&](int slot) {
            uint32_t ptr = mem.read_u32(kTextTbl + static_cast<uint32_t>(1 + slot) * 16u);
            std::string out;
            for (uint32_t i = 0; i < 63; ++i) {
                uint8_t ch = mem.read_u8(ptr + i);
                if (!ch) break;
                out.push_back(static_cast<char>(ch));
            }
            return out;
        };
        auto visible = [&](int slot) {
            return mem.read_i32(addr::ARENA_MENU_TABLE + static_cast<uint32_t>(addr::MOD_ROW_BASE + slot) * addr::ARENA_MENU_STRIDE + 0x20u) == 0;
        };
        const std::string nl(1, '\x01');
        const int tiers[] = {10, 25, 50};
        const char* amounts[] = {"5,000", "12,500", "25,000"};
        const char* wins[] = {"185,000", "200,000", "225,000"};
        assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Challenges, SLOT_DOUBLE_NOTHING, 10, 50000));
        assert(desc_text(SLOT_DOUBLE_NOTHING).find(nl + "Select to place your bet" + nl) != std::string::npos);
        assert(desc_text(SLOT_DOUBLE_NOTHING).find("YOUR BET") == std::string::npos);
        assert(desc_text(SLOT_AMMO_KARMA) == "25 rounds, 3 floods." + nl + "Ammo 25%, max 50%." + nl + "Kill: other gun +10%." + nl + "No ammo pickups." + nl + "BOLT MULTIPLIER x1.00" + nl + "NO MODIFIERS");
        assert(nmp.apply_modded(mem, MOD_GLASS_CANNON | MOD_LOW_AMMO | MOD_TURBO, MenuPage::Challenges, SLOT_AMMO_KARMA, 10, 50000));
        assert(desc_text(SLOT_AMMO_KARMA).find(nl + "BOLT MULTIPLIER x1.19" + nl + "2 DEBUFFS  1 BUFF") != std::string::npos);
        {
            auto saved = nmp.records;
            nmp.records = {};
            const char* expected[] = {"PRIZE: 150,000 BOLTS", "PRIZE: 200,000 BOLTS", "PRIZE: 300,000 BOLTS", "PRIZE: 175,000 BOLTS"};
            assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Challenges, SLOT_AMMO_KARMA, 10, 50000));
            for (int c = 0; c < 4; ++c) {
                assert(desc_text(c).find(c == 0 ? "25 rounds, 3 floods." : "25 rounds. Floods at 10, 20, 25.") != std::string::npos);
            }
            for (int c = 0; c < 4; ++c) {
                assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Modifiers, static_cast<ChallengeSlot>(c), 10, 50000));
                assert(desc_text(0).find(expected[c]) != std::string::npos);
            }
            assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Bet, SLOT_DOUBLE_NOTHING, 10, GAME_MAX_BOLTS));
            assert(desc_text(0).find("(650K BET CAP)") != std::string::npos ||
                   desc_text(0).find("(650K CAP HIT)") != std::string::npos);
            assert(desc_text(0).find("WIN: 825,000 BOLTS") != std::string::npos);
            assert(desc_text(0).find("RISK ") != std::string::npos && desc_text(0).find("TO WIN UP TO 825,000") != std::string::npos);
            nmp.records = saved;
            assert(nmp.apply_modded(mem, MOD_GLASS_CANNON | MOD_LOW_AMMO | MOD_TURBO, MenuPage::Challenges, SLOT_AMMO_KARMA, 10, 50000));
        }
        for (int slot = 0; slot < NUM_SLOTS; ++slot) {
            assert(desc_text(slot).find("Mods:") == std::string::npos);
            assert(desc_text(slot).find("BOLT MULTIPLIER x") != std::string::npos);
        }

        assert(nmp.apply_modded(mem, MOD_GLASS_CANNON, MenuPage::Modifiers, SLOT_AMMO_KARMA));
        assert(title_text(0) == "START CHALLENGE");
        assert(title_text(1) == "[-] DOUBLE DAMAGE  ON");
        assert(title_text(7) == "[+] BOTTOMLESS AMMO  LOCKED");
        assert(visible(7) && !visible(8));
        assert(desc_text(7).find("BOLT MULTIPLIER x1.15" + nl + "PRIZE: ") != std::string::npos);
        for (int a = 0; a < NativeMenuPatcher::kMaxRows; ++a) {
            uint32_t t = NativeMenuPatcher::title_offset(a), d = NativeMenuPatcher::desc_offset(a);
            assert(d + 256u <= 4096u && t + 64u <= 4096u);
            assert(!(t >= 0x900u && t < 0xD00u) && !(d >= 0x900u && d < 0xD00u));
            for (int b2 = 0; b2 < NativeMenuPatcher::kMaxRows; ++b2) {
                if (a == b2) continue;
                assert(t != NativeMenuPatcher::title_offset(b2) && d != NativeMenuPatcher::desc_offset(b2));
            }
        }
        assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Modifiers, SLOT_MOD_ROULETTE));
        assert(title_text(0) == "START CHALLENGE" && visible(0) && !visible(1));
        assert(nmp.apply_modded(mem, MOD_GLASS_CANNON | MOD_LOW_AMMO | MOD_TURBO, MenuPage::Modifiers, SLOT_STERNALJET_GAUNT));
        assert(title_text(0) == "START CHALLENGE" && visible(0) && !visible(1));
        assert(desc_text(0).find("No modifiers in rounds 1-50.") != std::string::npos);
        assert(desc_text(0).find("BOLT MULTIPLIER x1.00" + nl + "PRIZE: ") != std::string::npos);
        assert(desc_text(0).find("PRIZE: 1,000,000 BOLTS") != std::string::npos);
        assert(nmp.apply_modded(mem, MOD_GLASS_CANNON | MOD_LOW_AMMO | MOD_TURBO, MenuPage::Challenges, SLOT_STERNALJET_GAUNT));
        assert(desc_text(SLOT_STERNALJET_GAUNT).find(nl + "BOLT MULTIPLIER x1.00" + nl + "Random from round 51") != std::string::npos);
        assert(desc_text(SLOT_AMMO_KARMA).find("BOLT MULTIPLIER x1.19") != std::string::npos);
        assert(menu_page_rows(MenuPage::Modifiers, SLOT_STERNALJET_GAUNT, 50000) == 1);
        assert(menu_page_rows(MenuPage::Modifiers, SLOT_AMMO_KARMA, 50000) == 8);

        for (int i = 0; i < 3; ++i) {
            assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Bet, SLOT_DOUBLE_NOTHING, 10, 50000));
            assert(title_text(i) == "BET " + std::to_string(tiers[i]) + "% - " + amounts[i] + " BOLTS");
            std::string d = desc_text(i);
            assert(d.find("Bets your REAL bolts." + nl + "Lost if you die, quit or leave.") != std::string::npos);
            assert(d.find("WIN: " + std::string(wins[i]) + " BOLTS") != std::string::npos);
            assert(d.find('\n') == std::string::npos);
            assert(d.size() < 180);
        }
        assert(title_text(3) == "CANCEL" && visible(3) && !visible(4));
        nmp.update_modded_prizes(mem, MOD_NONE);
        assert(mem.read_i32(r4 + 8u) == native_display_prize(mem, 4, 185000, false));
        assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Bet, SLOT_DOUBLE_NOTHING, 50, 1800));
        assert(title_text(2) == "BET 50% - 900 BOLTS");
        assert(nmp.apply_modded(mem, MOD_NONE, MenuPage::Bet, SLOT_DOUBLE_NOTHING, 10, 0));
        assert(title_text(0) == "NOT ENOUGH BOLTS" && title_text(1) == "CANCEL");
        assert(visible(1) && !visible(2));
        assert(wager_for_tier(0, 0) == 0 && wager_for_tier(1, -5) == 0 && wager_for_tier(3, 50000) == 0);
        for (MenuPage page : {MenuPage::Challenges, MenuPage::Modifiers, MenuPage::Bet}) {
            assert(nmp.apply_modded(mem, MOD_NONE, page, SLOT_AMMO_KARMA, 10, 50000));
            for (int slot = 0; slot < menu_page_rows(page, SLOT_AMMO_KARMA, 50000); ++slot) {
                std::string d = desc_text(slot);
                assert(d.find("L3") == std::string::npos && d.find("R3") == std::string::npos);
                assert(d.find("X: Toggle") == std::string::npos && d.find("Triangle") == std::string::npos);
            }
        }
        mem.write_u8(addr::ARENA_WINS_BASE + 4, 2);
        assert(native_display_prize(mem, 4, GAME_MAX_BOLTS, false) == 999999990);
        mem.write_u8(addr::ARENA_WINS_BASE + 4, 0);
    }

    {
        auto saved_records = nmp.records;
        nmp.records = {};
        test_ammo_karma_bottomless_lock(mem, nmp, kTextTbl);
        nmp.records = saved_records;
    }

    // Verify Retail restore brings back exact original values
    nmp.restore_retail(mem);
    assert(mem.read_u32(kTextTbl) == 0x00410000u);
    assert(mem.read_u8(r4) == 1 && mem.read_i32(r4 + 0x08u) == 5000 && mem.read_i32(r4 + 0x20u) == 0x123);

    // Resumed Gauntlet runs died once the spawners finished and the controller moved from
    // state 5 to state 6 (combat). States 6 and 7 are still part of the fight; 8 is the end.
    for (int s = 0; s <= 9; ++s) {
        bool in_fight = arena_controller_in_fight(static_cast<uint8_t>(s));
        assert(in_fight == (s >= 2 && s <= 7));
    }
    assert(arena_controller_in_fight(6));
    assert(!arena_controller_in_fight(8));
    assert(arena_challenge_won(8, 0));
    assert(!arena_challenge_won(8, 1));
    assert(!arena_challenge_won(1, 0));
    assert(!arena_challenge_won(6, 0));

    test_pay_to_spray();
    test_pay_to_spray_hud();
    test_pay_to_spray_cost_table();
    test_double_or_nothing();
    test_sternaljet_gauntlet();
    test_repeat_tiers();
    test_payout_reasons();
    test_higher_multiplier_cap();
    test_extended_challenges();
    test_turbo_states();
    std::printf("ALL 17 UYA ARENA OVERHAUL CORE UNIT TESTS PASSED!\n");
    return 0;
}
