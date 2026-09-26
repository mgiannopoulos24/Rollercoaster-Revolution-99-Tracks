#include "MenuState.h"

#include "CareerState.h"
#include "CreditsState.h"
#include "GhostRaceState.h"
#include "HotSeatState.h"
#include "SurvivalState.h"
#include "core/Game.h"
#include "input/InputState.h"
#include "render/Renderer.h"
#include "render/ui/MenuTheme.h"
#include "version.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace rr99 {

using namespace menu_theme;

namespace {

struct MenuEntry {
    const char* label;
    const char* subtitle;
};

constexpr MenuEntry kEntries[] = {
    { "CAREER", "Conquer all 99 levels" },
    { "SURVIVAL", "Endless ride. How far can you go?" },
    { "HOT SEAT", "Two players, one keyboard" },
    { "GHOST RACE", "Chase your best run" },
    { "OPTIONS", "Controls, audio & video" },
    { "CREDITS", "The crew behind the ride" },
};

// Height of the decorative coaster rail at horizontal position x.
float trackY(float x, float w, float t) {
    float u = x / w;
    return std::sin(u * kPi * 2.2f + 0.6f) * 38.0f + std::sin(u * kPi * 5.0f + t * 0.3f) * 8.0f;
}

} // namespace

MenuState::MenuState(Game& game)
    : m_game(&game) {
}

void MenuState::enter() {
    m_selectedOption = 0;
    m_animTimer = 0.0f;
    m_highlightPos = 0.0f;
    m_hover.fill(0.0f);
    m_hover[0] = 1.0f;

    m_background.load(m_game->getRenderer());
}

void MenuState::exit() {
    m_background.unload(m_game->getRenderer());
}

void MenuState::tick(float dt) {
    m_animTimer += dt;

    float k = 1.0f - std::exp(-dt * 14.0f);
    m_highlightPos += (static_cast<float>(m_selectedOption) - m_highlightPos) * k;
    for (int i = 0; i < COUNT; ++i) {
        float target = (i == m_selectedOption) ? 1.0f : 0.0f;
        m_hover[i] += (target - m_hover[i]) * k;
    }

    m_background.tick(dt);
}

void MenuState::drawCoaster(Renderer& renderer, int w, float baseY) {
    const float fw = static_cast<float>(w);
    const int steps = 60;

    // Support pillars
    for (int i = 1; i < 12; ++i) {
        float x = fw * i / 12.0f;
        float y = baseY + trackY(x, fw, m_animTimer);
        renderer.drawThickLine(x, y + 4, x, baseY + 90, 2.0f, { 70, 40, 120, 160 });
    }

    // Rails (glow pass then crisp pass) with cross ties
    for (int pass = 0; pass < 2; ++pass) {
        float thick = pass == 0 ? 7.0f : 2.5f;
        SDL_Color col = pass == 0 ? withAlpha(kCyan, 0.18f) : kCyan;
        for (int i = 0; i < steps; ++i) {
            float x0 = fw * i / steps - 10;
            float x1 = fw * (i + 1) / steps - 10;
            float y0 = baseY + trackY(x0, fw, m_animTimer);
            float y1 = baseY + trackY(x1, fw, m_animTimer);
            renderer.drawThickLine(x0, y0, x1 + 1, y1, thick, col);
            renderer.drawThickLine(x0, y0 + 6, x1 + 1, y1 + 6, thick * 0.8f, col);
        }
    }
    for (int i = 0; i < steps; i += 2) {
        float x = fw * i / steps;
        float y = baseY + trackY(x, fw, m_animTimer);
        renderer.drawThickLine(x, y - 1, x, y + 7, 2.0f, { 120, 200, 255, 140 });
    }

    // Train of three cars riding the rail
    float headX = std::fmod(m_animTimer * 110.0f, fw + 160.0f) - 60.0f;
    for (int car = 0; car < 3; ++car) {
        float cx = headX - car * 24.0f;
        float cy = baseY + trackY(cx, fw, m_animTimer);
        float slope = (trackY(cx + 2, fw, m_animTimer) - trackY(cx - 2, fw, m_animTimer)) / 4.0f;
        float ang = std::atan(slope);
        float ca = std::cos(ang);
        float sa = std::sin(ang);

        // Car body: rotated quad sitting on the rail
        auto pt = [&](float lx, float ly) { return SDL_FPoint{ cx + lx * ca - ly * sa, cy + lx * sa + ly * ca }; };
        SDL_FPoint p[4] = { pt(-10, -12), pt(10, -12), pt(10, -1), pt(-10, -1) };
        SDL_Color body = car == 0 ? kPink : kOrange;
        renderer.drawThickLine(p[0].x, (p[0].y + p[3].y) / 2, p[1].x, (p[1].y + p[2].y) / 2, 11.0f, body);
        renderer.drawThickLine(p[0].x, p[0].y, p[1].x, p[1].y, 2.0f, kGold);
        renderer.fillCircle(pt(-6, 0).x, pt(-6, 0).y, 2.5f, kInk);
        renderer.fillCircle(pt(6, 0).x, pt(6, 0).y, 2.5f, kInk);
        // Rider
        renderer.fillCircle(pt(0, -16).x, pt(0, -16).y, 3.5f, { 255, 225, 190, 255 });
    }
}

void MenuState::drawTitle(Renderer& renderer, int w, int y) {
    float intro = easeOutBack(m_animTimer / 0.8f);
    float bob = std::sin(m_animTimer * 1.8f) * 3.0f;
    int ty = y + static_cast<int>((1.0f - intro) * -80.0f + bob);
    float alpha = std::clamp(m_animTimer / 0.5f, 0.0f, 1.0f);

    const std::string top = "ROLLERCOASTER";
    const std::string bottom = "REVOLUTION";
    int topPx = std::max(24, w / 11);
    int botPx = std::max(28, w / 9);

    int topW = renderer.textWidthPx(top, topPx, true);
    int tx = (w - topW) / 2;
    renderer.drawTextPx(tx + 3, ty + 4, top, withAlpha(kInk, alpha * 0.6f), topPx, 0, true);
    renderer.drawTextPx(tx, ty, top, withAlpha(kInk, alpha), topPx, 3, true);
    renderer.drawTextPx(tx, ty, top, withAlpha({ 255, 255, 255, 255 }, alpha), topPx, 0, true);

    int by = ty + topPx + 2;
    int botW = renderer.textWidthPx(bottom, botPx, true);
    int bx = (w - botW) / 2;
    renderer.drawTextPx(bx + 3, by + 5, bottom, withAlpha(kInk, alpha * 0.6f), botPx, 0, true);
    renderer.drawTextPx(bx, by, bottom, withAlpha(kPink, alpha), botPx, 4, true);
    renderer.drawTextPx(bx, by, bottom, withAlpha(kGold, alpha), botPx, 0, true);

    // "99" badge, slightly pulsing
    float pulse = 1.0f + 0.06f * std::sin(m_animTimer * 4.0f);
    int badgePx = static_cast<int>(botPx * 0.8f * pulse);
    int badgeTextW = renderer.textWidthPx("99", badgePx, true);
    int bw = badgeTextW + 22;
    int bh = badgePx + 10;
    SDL_Rect badge = { (w - bw) / 2, by + botPx + 8, bw, bh };
    renderer.fillRoundedRect({ badge.x + 3, badge.y + 4, badge.w, badge.h }, bh / 2, withAlpha(kInk, alpha * 0.6f));
    renderer.fillRoundedGradient(badge, bh / 2, withAlpha(kPink, alpha), withAlpha(kOrange, alpha));
    renderer.drawRoundedRect(badge, bh / 2, withAlpha({ 255, 255, 255, 255 }, alpha * 0.9f), 2);
    renderer.drawTextPx(badge.x + 11, badge.y + 3, "99", withAlpha({ 255, 255, 255, 255 }, alpha), badgePx, 0, true);
}

void MenuState::drawButtons(Renderer& renderer, int w, int startY, int btnH, int gap) {
    const int btnW = std::min(w - 48, 340);
    const int baseX = (w - btnW) / 2;

    // Sliding highlight glow that eases between entries
    int hy = startY + static_cast<int>(m_highlightPos * (btnH + gap));
    renderer.fillRoundedRect({ baseX - 6, hy - 6, btnW + 12, btnH + 12 }, (btnH + 12) / 2, withAlpha(kPink, 0.18f));

    for (int i = 0; i < COUNT; ++i) {
        // Staggered slide-in on enter
        float appear = easeOutBack((m_animTimer - 0.25f - i * 0.07f) / 0.5f);
        if (appear <= 0.0f)
            continue;
        float h01 = m_hover[i];
        int slide = static_cast<int>((1.0f - appear) * w);
        int grow = static_cast<int>(h01 * 8.0f);

        SDL_Rect r = { baseX + slide - grow / 2, startY + i * (btnH + gap), btnW + grow, btnH };
        int radius = btnH / 2;

        renderer.fillRoundedRect({ r.x + 2, r.y + 4, r.w, r.h }, radius, { 0, 0, 0, 90 });
        if (h01 > 0.02f) {
            renderer.fillRoundedGradient(r, radius, withAlpha(kPink, h01), withAlpha(kOrange, h01));
        }
        renderer.fillRoundedRect(r, radius, withAlpha({ 30, 18, 60, 255 }, 0.72f * (1.0f - h01)));
        renderer.drawRoundedRect(
            r, radius, h01 > 0.5f ? SDL_Color{ 255, 255, 255, 230 } : SDL_Color{ 140, 110, 220, 150 }, 2);

        // Accent pip on the left
        float pipR = 5.0f + h01 * 2.0f;
        renderer.fillCircle(r.x + 24.0f, r.y + btnH / 2.0f, pipR, h01 > 0.5f ? SDL_Color{ 255, 255, 255, 255 } : kCyan);

        const MenuEntry& e = kEntries[i];
        bool selected = (i == m_selectedOption);
        int labelPx = 20;
        int textX = r.x + 44;
        if (selected) {
            renderer.drawTextPx(textX, r.y + btnH / 2 - 20, e.label, { 255, 255, 255, 255 }, labelPx, 0, true);
            renderer.drawTextPx(textX, r.y + btnH / 2 + 4, e.subtitle, { 255, 240, 220, 230 }, 12);
        } else {
            renderer.drawTextPx(textX, r.y + (btnH - labelPx) / 2 - 3, e.label, { 210, 200, 240, 255 }, labelPx, 0, true);
        }

        // Chevron that nudges forward on the selected entry
        if (h01 > 0.05f) {
            float nudge = std::sin(m_animTimer * 6.0f) * 3.0f * h01;
            float ax = r.x + r.w - 30.0f + nudge;
            float ay = r.y + btnH / 2.0f;
            SDL_Color c = withAlpha({ 255, 255, 255, 255 }, h01);
            renderer.drawThickLine(ax - 5, ay - 7, ax + 3, ay, 3.0f, c);
            renderer.drawThickLine(ax + 3, ay, ax - 5, ay + 7, 3.0f, c);
        }
    }
}

void MenuState::drawFooter(Renderer& renderer, int w, int h) {
    drawKeyHints(renderer, w, h, { { "UP/DOWN", "Move" }, { "ENTER", "Select" }, { "BKSP", "Quit" } });

    std::string ver = std::string("v") + RR99_VERSION_STRING;
    renderer.drawTextPx(w - renderer.textWidthPx(ver, 10) - 10, h - 16, ver, { 160, 140, 200, 160 }, 10);
}

void MenuState::draw(Renderer& renderer) {
    int w = renderer.getWidth();
    int h = renderer.getHeight();

    m_background.draw(renderer, w, h);

    // Layout: title at the top, buttons anchored above the footer, coaster in the gap.
    // Buttons shrink on short windows so nothing overlaps.
    const int gap = 12;
    const int footerTop = h - 56;
    const int titleY = std::max(20, static_cast<int>(h * 0.05f));
    const int botPx = std::max(28, w / 9);
    const int titleBottom = titleY + std::max(24, w / 11) + botPx * 2 + 30;
    const int btnH = std::clamp((footerTop - titleBottom - 100) / COUNT - gap, 34, 50);
    const int buttonsY = footerTop - (COUNT * (btnH + gap) - gap) - 8;

    if (buttonsY - titleBottom > 90) {
        drawCoaster(renderer, w, (titleBottom + buttonsY) / 2.0f + 10.0f);
    }
    drawTitle(renderer, w, titleY);
    drawButtons(renderer, w, buttonsY, btnH, gap);
    drawFooter(renderer, w, h);

    // Fade in from black
    float fade = 1.0f - std::clamp(m_animTimer / 0.6f, 0.0f, 1.0f);
    if (fade > 0.0f) {
        renderer.drawRect({ 0, 0, w, h }, withAlpha({ 0, 0, 0, 255 }, fade), true);
    }
}

void MenuState::handleInput(const InputState& input) {
    if (input.menu_up) {
        m_selectedOption = (m_selectedOption - 1 + COUNT) % COUNT;
    }
    if (input.menu_down) {
        m_selectedOption = (m_selectedOption + 1) % COUNT;
    }
    if (input.menu_confirm) {
        switch (m_selectedOption) {
            case Career:
                m_game->pushState(std::make_unique<CareerState>(*m_game));
                break;
            case Survival:
                m_game->pushState(std::make_unique<SurvivalState>(*m_game));
                break;
            case HotSeat:
                m_game->pushState(std::make_unique<HotSeatState>(*m_game));
                break;
            case GhostRace:
                m_game->pushState(std::make_unique<GhostRaceState>(*m_game));
                break;
            case Options:
                break;
            case Credits:
                m_game->pushState(std::make_unique<CreditsState>(*m_game));
                break;
        }
    }
    if (input.menu_cancel) {
        m_game->quit();
    }
}

} // namespace rr99
