#include "MenuTheme.h"

#include "render/Renderer.h"

#include <algorithm>
#include <cmath>

namespace rr99 {

namespace menu_theme {

SDL_Color withAlpha(SDL_Color c, float a) {
    return { c.r, c.g, c.b, static_cast<Uint8>(std::clamp(a, 0.0f, 1.0f) * 255.0f) };
}

float easeOutBack(float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
}

float hash01(unsigned int n) {
    n = (n << 13U) ^ n;
    n = n * (n * n * 15731U + 789221U) + 1376312589U;
    return static_cast<float>(n & 0x7fffffffU) / static_cast<float>(0x7fffffff);
}

void drawKeyHints(Renderer& renderer, int w, int h, std::initializer_list<KeyHint> hints) {
    const int px = 11;
    const int pad = 6;
    const int spacing = 14;
    int total = 0;
    for (const auto& hnt : hints) {
        total += renderer.textWidthPx(hnt.key, px, true) + pad * 2 + 6 + renderer.textWidthPx(hnt.action, px) + spacing;
    }
    total -= spacing;

    int x = (w - total) / 2;
    int y = h - 44;
    for (const auto& hnt : hints) {
        int kw = renderer.textWidthPx(hnt.key, px, true) + pad * 2;
        SDL_Rect cap = { x, y, kw, px + 10 };
        renderer.fillRoundedRect({ cap.x, cap.y + 2, cap.w, cap.h }, 5, { 0, 0, 0, 120 });
        renderer.fillRoundedRect(cap, 5, { 240, 235, 255, 230 });
        renderer.drawTextPx(x + pad, y + 3, hnt.key, kInk, px, 0, true);
        x += kw + 6;
        renderer.drawTextPx(x, y + 3, hnt.action, { 220, 210, 250, 220 }, px);
        x += renderer.textWidthPx(hnt.action, px) + spacing;
    }
}

} // namespace menu_theme

using namespace menu_theme;

void MenuBackground::load(Renderer& renderer) {
    m_time = 0.0f;
    for (size_t i = 0; i < m_sparkles.size(); ++i) {
        auto n = static_cast<unsigned int>(i * 4);
        m_sparkles[i] = { hash01(n), hash01(n + 1), 0.02f + hash01(n + 2) * 0.05f, 1.0f + hash01(n + 3) * 2.0f,
                          hash01(n + 5) * kPi * 2.0f };
    }

    m_texture = renderer.loadTexture("resources/menu.jpg");
    if (m_texture) {
        SDL_QueryTexture(m_texture, nullptr, nullptr, &m_texW, &m_texH);
    }
}

void MenuBackground::unload(Renderer& renderer) {
    if (m_texture) {
        renderer.unloadTexture(m_texture);
        m_texture = nullptr;
    }
}

void MenuBackground::tick(float dt) {
    m_time += dt;
    for (auto& s : m_sparkles) {
        s.y -= s.speed * dt;
        if (s.y < -0.05f)
            s.y += 1.1f;
    }
}

void MenuBackground::draw(Renderer& renderer, int w, int h) const {
    if (m_texture && m_texW > 0 && m_texH > 0) {
        // "Cover" fit with a slow pan so the landscape image fills a portrait window without stretching.
        float scale = std::max(static_cast<float>(w) / m_texW, static_cast<float>(h) / m_texH) * 1.08f;
        int dw = static_cast<int>(m_texW * scale);
        int dh = static_cast<int>(m_texH * scale);
        float pan = 0.5f + 0.5f * std::sin(m_time * 0.05f);
        SDL_Rect dst = { static_cast<int>(-(dw - w) * pan), (h - dh) / 2, dw, dh };
        renderer.drawSprite(m_texture, nullptr, &dst);
    }

    // Tint the photo into a dusk palette so text reads cleanly on top of it.
    renderer.fillGradientRect({ 0, 0, w, h }, { 40, 12, 90, 215 }, { 8, 4, 24, 245 });
    renderer.fillGradientRect({ 0, 0, w, h / 3 }, { 255, 46, 136, 50 }, { 255, 46, 136, 0 });

    // Sunset glow behind the title
    float glowY = h * 0.2f;
    for (int i = 6; i >= 1; --i) {
        renderer.fillCircle(w * 0.5f, glowY, w * 0.12f * i, { 255, 120, 80, 10 });
    }

    // Retro perspective grid on the floor
    int horizon = static_cast<int>(h * 0.78f);
    renderer.fillGradientRect({ 0, horizon, w, h - horizon }, { 255, 46, 136, 0 }, { 255, 46, 136, 40 });
    float scroll = std::fmod(m_time * 0.6f, 1.0f);
    for (int i = 0; i < 10; ++i) {
        float t = (static_cast<float>(i) + scroll) / 10.0f;
        float y = horizon + (h - horizon) * t * t;
        renderer.drawThickLine(0, y, static_cast<float>(w), y, 1.0f, withAlpha(kPink, 0.15f + 0.45f * t));
    }
    for (int i = -8; i <= 8; ++i) {
        float xTop = w * 0.5f + i * (w / 16.0f);
        float xBot = w * 0.5f + i * (w / 3.0f);
        renderer.drawThickLine(
            xTop, static_cast<float>(horizon), xBot, static_cast<float>(h), 1.0f, withAlpha(kPink, 0.35f));
    }

    for (const auto& s : m_sparkles) {
        float twinkle = 0.5f + 0.5f * std::sin(m_time * 3.0f + s.phase);
        renderer.fillCircle(s.x * w, s.y * h, s.size, withAlpha({ 255, 230, 200, 255 }, 0.2f + 0.6f * twinkle));
    }
}

} // namespace rr99
