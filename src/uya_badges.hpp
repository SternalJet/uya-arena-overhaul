#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include "uya_core.hpp"

namespace uya_arena::native_badges {

inline constexpr int W = 48;
inline constexpr int H = 48;

enum Role : uint8_t {
    ROLE_BUFF    = 0, // Green
    ROLE_DEBUFF  = 1, // Red / Crimson
    ROLE_NEUTRAL = 2, // Gold / Amber
};

struct RGBA { uint8_t r, g, b, a; };

inline void blend_px(uint8_t* buf, int x, int y, RGBA c) {
    if (x < 0 || x >= W || y < 0 || y >= H || c.a == 0) return;
    int idx = (y * W + x) * 4;
    if (c.a == 255 || buf[idx + 3] == 0) {
        buf[idx + 0] = c.r; buf[idx + 1] = c.g; buf[idx + 2] = c.b; buf[idx + 3] = c.a;
        return;
    }
    float sa = c.a / 255.0f;
    float da = buf[idx + 3] / 255.0f;
    float oa = sa + da * (1.0f - sa);
    if (oa <= 0.0f) return;
    buf[idx + 0] = static_cast<uint8_t>((c.r * sa + buf[idx + 0] * da * (1.0f - sa)) / oa);
    buf[idx + 1] = static_cast<uint8_t>((c.g * sa + buf[idx + 1] * da * (1.0f - sa)) / oa);
    buf[idx + 2] = static_cast<uint8_t>((c.b * sa + buf[idx + 2] * da * (1.0f - sa)) / oa);
    buf[idx + 3] = static_cast<uint8_t>(oa * 255.0f);
}

inline void draw_disc(uint8_t* buf, float cx, float cy, float rad, RGBA c) {
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float dx = (x + 0.5f) - cx, dy = (y + 0.5f) - cy;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d <= rad - 0.5f) blend_px(buf, x, y, c);
            else if (d <= rad + 0.5f) {
                RGBA aa = c;
                aa.a = static_cast<uint8_t>(c.a * (rad + 0.5f - d));
                blend_px(buf, x, y, aa);
            }
        }
    }
}

inline void draw_seg(uint8_t* buf, float x0, float y0, float x1, float y1, float thick, RGBA c) {
    float vx = x1 - x0, vy = y1 - y0;
    float len2 = vx * vx + vy * vy;
    if (len2 < 1e-4f) { draw_disc(buf, x0, y0, thick, c); return; }
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float px = x + 0.5f - x0, py = y + 0.5f - y0;
            float t = (px * vx + py * vy) / len2;
            if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
            float dx = px - vx * t, dy = py - vy * t;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d <= thick - 0.5f) blend_px(buf, x, y, c);
            else if (d <= thick + 0.5f) {
                RGBA aa = c;
                aa.a = static_cast<uint8_t>(c.a * (thick + 0.5f - d));
                blend_px(buf, x, y, aa);
            }
        }
    }
}

inline void draw_uya_frame(uint8_t* buf, Role role) {
    // Octagonal beveled UYA gold-and-umber medal frame
    RGBA glow = (role == ROLE_BUFF)   ? RGBA{ 40, 210,  90, 90 }
              : (role == ROLE_DEBUFF) ? RGBA{ 230,  45,  35, 95 }
                                      : RGBA{ 245, 185,  45, 85 };
    RGBA rim_hi = { 246, 192,  76, 255 }; // bright UYA gold bevel
    RGBA rim_lo = { 148,  92,  20, 255 }; // dark bronze bevel
    RGBA rim_dk = {  66,  38,   8, 255 }; // outer dark trim
    RGBA bg_top = {  68,  38,  10, 245 }; // warm umber
    RGBA bg_bot = {  34,  18,   4, 245 }; // deep espresso

    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            float dx = std::fabs((x + 0.5f) - 24.0f);
            float dy = std::fabs((y + 0.5f) - 24.0f);
            // Octagon SDF (chamfered UYA square)
            float oct = std::fmax(std::fmax(dx, dy), (dx + dy) * 0.72f);
            if (oct > 23.0f) continue;
            if (oct > 21.5f) {
                blend_px(buf, x, y, rim_dk);
            } else if (oct > 18.8f) {
                bool hi = (x + y) < 48;
                blend_px(buf, x, y, hi ? rim_hi : rim_lo);
            } else if (oct > 17.6f) {
                blend_px(buf, x, y, rim_dk);
            } else {
                float t = static_cast<float>(y) / 48.0f;
                RGBA bg{
                    static_cast<uint8_t>(bg_top.r * (1.0f - t) + bg_bot.r * t),
                    static_cast<uint8_t>(bg_top.g * (1.0f - t) + bg_bot.g * t),
                    static_cast<uint8_t>(bg_top.b * (1.0f - t) + bg_bot.b * t),
                    245
                };
                blend_px(buf, x, y, bg);
                // Inner role radial glow
                float r = std::sqrt(dx * dx + dy * dy);
                if (r < 16.0f) {
                    RGBA g = glow;
                    g.a = static_cast<uint8_t>(glow.a * (1.0f - r / 16.0f));
                    blend_px(buf, x, y, g);
                }
            }
        }
    }
}

// Modifier index 0..8 matches MODIFIER_DEFS order:
// 0: Armored Foes (debuff/red)
// 1: Double Damage / Glass Cannon (debuff/red)
// 2: Low Ammo (debuff/red)
// 3: Turbo (buff/green)
// 4: Iron Ratchet (buff/green)
// 5: Nano Leech (buff/green)
// 6: Heavy Hitter (buff/green)
// 7: Bottomless Ammo (buff/green)
// 8: One-Hit Death (debuff/red)
inline std::array<uint8_t, W * H * 4> render_modifier_badge(int mod_idx) {
    std::array<uint8_t, W * H * 4> buf{};
    Role role = ROLE_DEBUFF;
    if (MODIFIER_DEFS[mod_idx].is_buff) role = ROLE_BUFF;

    draw_uya_frame(buf.data(), role);

    RGBA fg = (role == ROLE_BUFF)   ? RGBA{  72, 240, 118, 255 }
            : (role == ROLE_DEBUFF) ? RGBA{ 255,  76,  62, 255 }
                                    : RGBA{ 255, 214,  68, 255 };
    RGBA hi = { 255, 246, 215, 235 };
    RGBA dk = {  42,  16,   6, 220 };

    switch (mod_idx) {
    case 0: // Armored Foes: spiked red armor shield
        draw_seg(buf.data(), 14, 14, 34, 14, 2.2f, fg);
        draw_seg(buf.data(), 14, 14, 15, 26, 2.2f, fg);
        draw_seg(buf.data(), 34, 14, 33, 26, 2.2f, fg);
        draw_seg(buf.data(), 15, 26, 24, 35, 2.4f, fg);
        draw_seg(buf.data(), 33, 26, 24, 35, 2.4f, fg);
        draw_seg(buf.data(), 24, 14, 24, 33, 1.8f, hi);
        draw_seg(buf.data(), 16, 22, 32, 22, 1.8f, hi);
        break;
    case 1: // Double Damage / Glass Cannon: crimson starburst + cracked core
        for (int k = 0; k < 8; ++k) {
            float a = k * 0.785398f;
            float r1 = (k % 2 == 0) ? 13.0f : 9.0f;
            draw_seg(buf.data(), 24, 24, 24 + std::cos(a) * r1, 24 + std::sin(a) * r1, 2.0f, fg);
        }
        draw_disc(buf.data(), 24, 24, 5.5f, fg);
        draw_disc(buf.data(), 24, 24, 2.8f, hi);
        break;
    case 2: // Low Ammo: red bullet with slash
        draw_seg(buf.data(), 24, 13, 24, 33, 4.2f, fg);
        draw_disc(buf.data(), 24, 14, 4.0f, hi);
        draw_seg(buf.data(), 13, 35, 35, 13, 2.5f, dk);
        draw_seg(buf.data(), 13, 35, 35, 13, 1.7f, hi);
        break;
    case 3: // Turbo: golden lightning bolt
        draw_seg(buf.data(), 28, 11, 17, 25, 2.8f, fg);
        draw_seg(buf.data(), 17, 25, 28, 25, 2.6f, fg);
        draw_seg(buf.data(), 28, 25, 19, 37, 2.8f, fg);
        draw_seg(buf.data(), 27, 13, 19, 24, 1.2f, hi);
        break;
    case 4: // Iron Ratchet: green sturdy shield
        draw_seg(buf.data(), 15, 14, 33, 14, 2.4f, fg);
        draw_seg(buf.data(), 15, 14, 16, 26, 2.4f, fg);
        draw_seg(buf.data(), 33, 14, 32, 26, 2.4f, fg);
        draw_seg(buf.data(), 16, 26, 24, 35, 2.6f, fg);
        draw_seg(buf.data(), 32, 26, 24, 35, 2.6f, fg);
        draw_disc(buf.data(), 24, 23, 4.5f, fg);
        draw_disc(buf.data(), 24, 23, 2.0f, hi);
        break;
    case 5: // Nano Leech: green nanotech orb + health cross
        draw_disc(buf.data(), 24, 24, 10.5f, fg);
        draw_disc(buf.data(), 24, 24, 8.2f, RGBA{ 24, 88, 42, 255 });
        draw_seg(buf.data(), 24, 17, 24, 31, 2.4f, hi);
        draw_seg(buf.data(), 17, 24, 31, 24, 2.4f, hi);
        break;
    case 6: // Heavy Hitter: green double upward power chevrons
        draw_seg(buf.data(), 15, 24, 24, 14, 2.6f, fg);
        draw_seg(buf.data(), 33, 24, 24, 14, 2.6f, fg);
        draw_seg(buf.data(), 15, 33, 24, 23, 2.6f, hi);
        draw_seg(buf.data(), 33, 33, 24, 23, 2.6f, hi);
        break;
    case 7: // Bottomless Ammo: green infinity symbol
        for (int k = 0; k < 24; ++k) {
            float t0 = k * (6.28318f / 24.0f);
            float t1 = (k + 1) * (6.28318f / 24.0f);
            auto pt = [](float t, float& ox, float& oy) {
                float s = std::sin(t), c = std::cos(t);
                float d = 1.0f + s * s;
                ox = 24.0f + (12.5f * c) / d;
                oy = 24.0f + (10.5f * s * c) / d;
            };
            float x0, y0, x1, y1;
            pt(t0, x0, y0); pt(t1, x1, y1);
            draw_seg(buf.data(), x0, y0, x1, y1, 2.1f, fg);
        }
        draw_disc(buf.data(), 24, 24, 2.0f, hi);
        break;
    case 8: // One-Hit Death: crimson skull
    default:
        draw_disc(buf.data(), 24, 21, 9.5f, fg);
        draw_seg(buf.data(), 19, 31, 29, 31, 3.0f, fg);
        draw_disc(buf.data(), 20.5f, 20.5f, 2.4f, dk);
        draw_disc(buf.data(), 27.5f, 20.5f, 2.4f, dk);
        draw_seg(buf.data(), 24, 24, 24, 26.5f, 1.3f, dk);
        draw_seg(buf.data(), 21.5f, 30, 21.5f, 33, 1.0f, dk);
        draw_seg(buf.data(), 24.0f, 30, 24.0f, 33, 1.0f, dk);
        draw_seg(buf.data(), 26.5f, 30, 26.5f, 33, 1.0f, dk);
        break;
    }
    return buf;
}

} // namespace uya_arena::native_badges
