#include "CreditsState.h"

#include "core/Game.h"
#include "input/InputState.h"
#include "render/Renderer.h"

#include <algorithm>
#include <cmath>

namespace rr99 {

using namespace menu_theme;

namespace {

enum class LineKind { Heading, Name, Text, Small, Finale, Badge, Gap };

struct CreditLine {
    LineKind kind;
    const char* text;
};

constexpr CreditLine kRoll[] = {
    { LineKind::Text, "A fan-made re-implementation of" },
    { LineKind::Name, "Rollercoaster Revolution:" },
    { LineKind::Name, "99 Tracks" },
    { LineKind::Small, "Digital Chocolate, 2009" },
    { LineKind::Gap, nullptr },

    { LineKind::Heading, "DEVELOPMENT" },
    { LineKind::Name, "mgiannopoulos24" },
    { LineKind::Name, "vaghred" },
    { LineKind::Gap, nullptr },

    { LineKind::Heading, "ORIGINAL GAME" },
    { LineKind::Name, "Digital Chocolate" },
    { LineKind::Gap, nullptr },

    { LineKind::Heading, "BUILT WITH" },
    { LineKind::Text, "C++20" },
    { LineKind::Text, "SDL2  \xc2\xb7  SDL_image  \xc2\xb7  SDL_mixer  \xc2\xb7  SDL_ttf" },
    { LineKind::Text, "SQLite" },
    { LineKind::Gap, nullptr },

    { LineKind::Heading, "TYPEFACE" },
    { LineKind::Text, "Open Sans" },
    { LineKind::Gap, nullptr },

    { LineKind::Heading, "SPECIAL THANKS" },
    { LineKind::Text, "Everyone who rode the original" },
    { LineKind::Text, "on a tiny phone screen" },
    { LineKind::Text, "and you, for playing!" },
    { LineKind::Gap, nullptr },
    { LineKind::Gap, nullptr },

    { LineKind::Finale, "THANKS FOR RIDING!" },
    { LineKind::Badge, "99" },
    { LineKind::Gap, nullptr },
    { LineKind::Small, "Not affiliated with or endorsed by Digital Chocolate." },
};

constexpr float kAutoScrollSpeed = 38.0f; // px per second
constexpr float kPushImpulse = 420.0f;
constexpr int kEdgeFade = 70;

} // namespace

CreditsState::CreditsState(Game& game)
    : m_game(&game) {
}

void CreditsState::enter() {
    m_animTimer = 0.0f;
    m_scroll = 0.0f;
    m_push = 0.0f;
    m_background.load(m_game->getRenderer());
}

void CreditsState::exit() {
    m_background.unload(m_game->getRenderer());
}

void CreditsState::tick(float dt) {
    m_animTimer += dt;
    m_background.tick(dt);

    m_scroll += (kAutoScrollSpeed + m_push) * dt;
    m_push *= std::exp(-dt * 3.5f);
    m_scroll = std::max(m_scroll, 0.0f);

    // Once the whole roll has passed out of the top, start again from the bottom.
    if (m_rollHeight > 0 && m_scroll > m_rollHeight + m_viewHeight) {
        m_scroll = 0.0f;
    }
}

void CreditsState::drawHeader(Renderer& renderer, int w) {
    float intro = easeOutBack(m_animTimer / 0.7f);
    int y = 28 + static_cast<int>((1.0f - intro) * -70.0f);

    const std::string sub = "ROLLERCOASTER REVOLUTION 99";
    renderer.drawTextPx((w - renderer.textWidthPx(sub, 12, true)) / 2, y, sub, kPink, 12, 0, true);

    const std::string title = "CREDITS";
    const int px = 40;
    int tw = renderer.textWidthPx(title, px, true);
    int tx = (w - tw) / 2;
    int ty = y + 16;
    renderer.drawTextPx(tx + 3, ty + 4, title, withAlpha(kInk, 0.6f), px, 0, true);
    renderer.drawTextPx(tx, ty, title, kInk, px, 3, true);
    renderer.drawTextPx(tx, ty, title, kWhite, px, 0, true);

    // Gradient underline that sweeps in
    float sweep = std::clamp((m_animTimer - 0.2f) / 0.5f, 0.0f, 1.0f);
    int barW = static_cast<int>((tw + 20) * sweep);
    if (barW > 8) {
        renderer.fillRoundedGradient({ (w - barW) / 2, ty + px + 10, barW, 6 }, 3, kPink, kOrange);
    }
}

int CreditsState::drawRoll(Renderer& renderer, int w, int top, int viewTop, int viewBottom) {
    int y = top;

    // Lines fade out as they approach the header/footer instead of hard-clipping.
    auto fadeAt = [&](int lineY, int lineH) {
        float mid = lineY + lineH * 0.5f;
        float a = std::min((mid - viewTop) / kEdgeFade, (viewBottom - mid) / kEdgeFade);
        return std::clamp(a, 0.0f, 1.0f);
    };
    auto centered = [&](const char* text, int px, bool bold, SDL_Color c, int outline = 0) {
        int x = (w - renderer.textWidthPx(text, px, bold)) / 2;
        renderer.drawTextPx(x, y, text, c, px, outline, bold);
    };

    for (const auto& line : kRoll) {
        int lineH = 0;
        switch (line.kind) {
            case LineKind::Heading:
                lineH = 34;
                break;
            case LineKind::Name:
                lineH = 32;
                break;
            case LineKind::Text:
                lineH = 24;
                break;
            case LineKind::Small:
                lineH = 20;
                break;
            case LineKind::Finale:
                lineH = 44;
                break;
            case LineKind::Badge:
                lineH = 50;
                break;
            case LineKind::Gap:
                lineH = 34;
                break;
        }

        float a = fadeAt(y, lineH);
        if (a > 0.0f && line.text) {
            switch (line.kind) {
                case LineKind::Heading:
                {
                    const int px = 14;
                    int tw = renderer.textWidthPx(line.text, px, true);
                    int cx = w / 2;
                    int ly = y + px / 2 + 2;
                    // Accent rules either side of the heading
                    renderer.fillRoundedGradient(
                        { cx - tw / 2 - 58, ly, 44, 3 }, 1, withAlpha(kPink, 0.0f), withAlpha(kPink, a));
                    renderer.fillRoundedGradient(
                        { cx + tw / 2 + 14, ly, 44, 3 }, 1, withAlpha(kPink, a), withAlpha(kPink, 0.0f));
                    centered(line.text, px, true, withAlpha(kGold, a));
                    break;
                }
                case LineKind::Name:
                    centered(line.text, 22, true, withAlpha(kWhite, a));
                    break;
                case LineKind::Text:
                    centered(line.text, 15, false, withAlpha({ 220, 210, 250, 255 }, a));
                    break;
                case LineKind::Small:
                    centered(line.text, 11, false, withAlpha({ 170, 150, 210, 255 }, a));
                    break;
                case LineKind::Finale:
                {
                    float pulse = 0.5f + 0.5f * std::sin(m_animTimer * 3.0f);
                    centered(line.text, 30, true, withAlpha(kPink, a), 3);
                    centered(line.text, 30, true, withAlpha(kGold, a * (0.85f + 0.15f * pulse)));
                    break;
                }
                case LineKind::Badge:
                {
                    const int px = 26;
                    int bw = renderer.textWidthPx(line.text, px, true) + 22;
                    int bh = px + 10;
                    SDL_Rect badge = { (w - bw) / 2, y, bw, bh };
                    renderer.fillRoundedGradient(badge, bh / 2, withAlpha(kPink, a), withAlpha(kOrange, a));
                    renderer.drawRoundedRect(badge, bh / 2, withAlpha(kWhite, a * 0.9f), 2);
                    renderer.drawTextPx(badge.x + 11, badge.y + 3, line.text, withAlpha(kWhite, a), px, 0, true);
                    break;
                }
                case LineKind::Gap:
                    break;
            }
        }
        y += lineH;
    }
    return y - top;
}

void CreditsState::draw(Renderer& renderer) {
    int w = renderer.getWidth();
    int h = renderer.getHeight();

    m_background.draw(renderer, w, h);

    const int viewTop = 130;
    const int viewBottom = h - 64;
    m_viewHeight = viewBottom - viewTop;

    // The roll starts just below the viewport and scrolls upwards.
    int top = viewBottom - static_cast<int>(m_scroll);
    m_rollHeight = drawRoll(renderer, w, top, viewTop, viewBottom);

    drawHeader(renderer, w);
    drawKeyHints(renderer, w, h, { { "UP/DOWN", "Scroll" }, { "BKSP", "Back" } });

    float fade = 1.0f - std::clamp(m_animTimer / 0.4f, 0.0f, 1.0f);
    if (fade > 0.0f) {
        renderer.drawRect({ 0, 0, w, h }, withAlpha({ 0, 0, 0, 255 }, fade), true);
    }
}

void CreditsState::handleInput(const InputState& input) {
    if (input.menu_down) {
        m_push += kPushImpulse;
    }
    if (input.menu_up) {
        m_push -= kPushImpulse + kAutoScrollSpeed;
    }
    if (input.menu_cancel || input.menu_confirm) {
        m_game->popState(); // destroys this state; nothing may touch members afterwards
    }
}

} // namespace rr99
