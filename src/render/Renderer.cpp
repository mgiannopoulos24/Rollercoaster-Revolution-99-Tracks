#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace rr99 {

Renderer::Renderer() = default;

Renderer::~Renderer() {
    if (m_font)
        TTF_CloseFont(m_font);
    if (m_fontSmall)
        TTF_CloseFont(m_fontSmall);
    if (m_fontLarge)
        TTF_CloseFont(m_fontLarge);
    for (auto& entry : m_fontCache) {
        if (entry.second)
            TTF_CloseFont(entry.second);
    }
    if (m_renderer)
        SDL_DestroyRenderer(m_renderer);
    if (m_window)
        SDL_DestroyWindow(m_window);
    TTF_Quit();
    IMG_Quit();
}

bool Renderer::initialize(const std::string& title, int width, int height, bool fullscreen) {
    m_width = width;
    m_height = height;

    Uint32 flags = SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE;
    if (fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;
    }

    m_window = SDL_CreateWindow(title.c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, flags);

    if (!m_window) {
        std::cerr << "Failed to create window: " << SDL_GetError() << std::endl;
        return false;
    }

    Uint32 renderFlags = SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC;
    m_renderer = SDL_CreateRenderer(m_window, -1, renderFlags);
    if (!m_renderer) {
        std::cerr << "Failed to create renderer: " << SDL_GetError() << std::endl;
        return false;
    }
    SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);

    int imgFlags = IMG_INIT_PNG;
    if (!(IMG_Init(imgFlags) & imgFlags)) {
        std::cerr << "SDL_image initialization failed: " << IMG_GetError() << std::endl;
        return false;
    }

    if (TTF_Init() < 0) {
        std::cerr << "SDL_ttf initialization failed: " << TTF_GetError() << std::endl;
        return false;
    }

    m_initialized = true;
    return true;
}

void Renderer::beginFrame() {
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, 255);
    SDL_RenderClear(m_renderer);
}

void Renderer::endFrame() {
    SDL_RenderPresent(m_renderer);
}

void Renderer::setLogicalSize(int w, int h) {
    SDL_RenderSetLogicalSize(m_renderer, w, h);
}

void Renderer::resize(int w, int h) {
    m_width = w;
    m_height = h;
}

SDL_Texture* Renderer::loadTexture(const std::string& path) {
    SDL_Texture* texture = IMG_LoadTexture(m_renderer, path.c_str());
    if (!texture) {
        std::cerr << "Failed to load texture: " << path << " - " << IMG_GetError() << std::endl;
    }
    return texture;
}

void Renderer::unloadTexture(SDL_Texture* texture) {
    if (texture) {
        SDL_DestroyTexture(texture);
    }
}

void Renderer::drawSprite(
    SDL_Texture* texture, const SDL_Rect* src, const SDL_Rect* dst, double angle, const SDL_Point* center,
    SDL_RendererFlip flip) {
    SDL_RenderCopyEx(m_renderer, texture, src, dst, angle, center, flip);
}

void Renderer::drawRect(const SDL_Rect* rect, SDL_Color color, bool filled) {
    if (!rect)
        return;
    SDL_SetRenderDrawColor(m_renderer, color.r, color.g, color.b, color.a);
    if (filled) {
        SDL_RenderFillRect(m_renderer, rect);
    } else {
        SDL_RenderDrawRect(m_renderer, rect);
    }
}

void Renderer::drawRect(const SDL_Rect& rect, SDL_Color color, bool filled) {
    drawRect(&rect, color, filled);
}

bool Renderer::loadFont(const std::string& path, int size) {
    if (m_font)
        TTF_CloseFont(m_font);
    m_fontPath = path;
    m_font = TTF_OpenFont(path.c_str(), size);
    if (!m_font) {
        std::cerr << "Failed to load font: " << path << " - " << TTF_GetError() << std::endl;
        return false;
    }

    if (!m_fontSmall) {
        m_fontSmall = TTF_OpenFont(path.c_str(), 12);
    }
    if (!m_fontLarge) {
        m_fontLarge = TTF_OpenFont(path.c_str(), 24);
    }
    return true;
}

void Renderer::drawText(int x, int y, const std::string& text, SDL_Color color, int size) {
    TTF_Font* font = m_font;
    if (size <= 12 && m_fontSmall)
        font = m_fontSmall;
    else if (size >= 24 && m_fontLarge)
        font = m_fontLarge;

    if (!font)
        return;

    SDL_Surface* surface = TTF_RenderText_Blended(font, text.c_str(), color);
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, surface);
    if (!texture) {
        SDL_FreeSurface(surface);
        return;
    }

    SDL_Rect dst = { x, y, surface->w, surface->h };
    SDL_RenderCopy(m_renderer, texture, nullptr, &dst);

    SDL_DestroyTexture(texture);
    SDL_FreeSurface(surface);
}

void Renderer::drawTextCentered(int y, const std::string& text, SDL_Color color, int size) {
    TTF_Font* font = m_font;
    if (size <= 12 && m_fontSmall)
        font = m_fontSmall;
    else if (size >= 24 && m_fontLarge)
        font = m_fontLarge;

    if (!font)
        return;

    int textWidth;
    TTF_SizeText(font, text.c_str(), &textWidth, nullptr);
    int x = (m_width - textWidth) / 2;

    drawText(x, y, text, color, size);
}

int Renderer::textWidth(const std::string& text, int size) {
    TTF_Font* font = m_font;
    if (size <= 12 && m_fontSmall)
        font = m_fontSmall;
    else if (size >= 24 && m_fontLarge)
        font = m_fontLarge;

    if (!font)
        return 0;

    int w;
    TTF_SizeText(font, text.c_str(), &w, nullptr);
    return w;
}

TTF_Font* Renderer::fontFor(int px, int outline, bool bold) {
    if (m_fontPath.empty())
        return nullptr;
    // Pack bold into the outline key so each style gets its own font object.
    auto key = std::make_pair(px, outline * 2 + (bold ? 1 : 0));
    auto it = m_fontCache.find(key);
    if (it != m_fontCache.end())
        return it->second;

    TTF_Font* font = TTF_OpenFont(m_fontPath.c_str(), px);
    if (font) {
        if (outline > 0)
            TTF_SetFontOutline(font, outline);
        if (bold)
            TTF_SetFontStyle(font, TTF_STYLE_BOLD);
    }
    m_fontCache[key] = font;
    return font;
}

void Renderer::drawTextPx(int x, int y, const std::string& text, SDL_Color color, int px, int outline, bool bold) {
    TTF_Font* font = fontFor(px, outline, bold);
    if (!font || text.empty())
        return;

    SDL_Color opaque = { color.r, color.g, color.b, 255 };
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), opaque);
    if (!surface)
        return;

    SDL_Texture* texture = SDL_CreateTextureFromSurface(m_renderer, surface);
    if (texture) {
        SDL_SetTextureAlphaMod(texture, color.a);
        // Outlined glyphs grow by `outline` on each side; shift back so fills and outlines line up.
        SDL_Rect dst = { x - outline, y - outline, surface->w, surface->h };
        SDL_RenderCopy(m_renderer, texture, nullptr, &dst);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

int Renderer::textWidthPx(const std::string& text, int px, bool bold) {
    TTF_Font* font = fontFor(px, 0, bold);
    if (!font)
        return 0;
    int w = 0;
    TTF_SizeUTF8(font, text.c_str(), &w, nullptr);
    return w;
}

void Renderer::fillGradientRect(const SDL_Rect& rect, SDL_Color from, SDL_Color to, bool horizontal) {
    float x0 = static_cast<float>(rect.x);
    float y0 = static_cast<float>(rect.y);
    float x1 = x0 + static_cast<float>(rect.w);
    float y1 = y0 + static_cast<float>(rect.h);

    SDL_Color tl = from;
    SDL_Color tr = horizontal ? to : from;
    SDL_Color bl = horizontal ? from : to;
    SDL_Color br = to;

    SDL_Vertex v[4] = {
        { { x0, y0 }, tl, { 0, 0 } },
        { { x1, y0 }, tr, { 0, 0 } },
        { { x1, y1 }, br, { 0, 0 } },
        { { x0, y1 }, bl, { 0, 0 } },
    };
    const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(m_renderer, nullptr, v, 4, idx, 6);
}

void Renderer::fillRoundedImpl(const SDL_Rect& rect, int radius, SDL_Color from, SDL_Color to) {
    // Build the outline of a rounded rect and fan-triangulate it from the centre.
    // Colour is interpolated horizontally from `from` to `to`.
    radius = std::max(0, std::min(radius, std::min(rect.w, rect.h) / 2));
    const int segments = 6;
    const float pi = 3.14159265f;

    float cx = rect.x + rect.w * 0.5f;
    float cy = rect.y + rect.h * 0.5f;
    auto colorAt = [&](float x) {
        float t = rect.w > 0 ? (x - rect.x) / static_cast<float>(rect.w) : 0.0f;
        t = std::clamp(t, 0.0f, 1.0f);
        return SDL_Color{ static_cast<Uint8>(from.r + (to.r - from.r) * t),
                          static_cast<Uint8>(from.g + (to.g - from.g) * t),
                          static_cast<Uint8>(from.b + (to.b - from.b) * t),
                          static_cast<Uint8>(from.a + (to.a - from.a) * t) };
    };

    std::vector<SDL_Vertex> verts;
    verts.reserve(4 * (segments + 1) + 1);
    verts.push_back({ { cx, cy }, colorAt(cx), { 0, 0 } });

    const float corners[4][3] = {
        { static_cast<float>(rect.x + rect.w - radius), static_cast<float>(rect.y + radius), -pi / 2 },
        { static_cast<float>(rect.x + rect.w - radius), static_cast<float>(rect.y + rect.h - radius), 0 },
        { static_cast<float>(rect.x + radius), static_cast<float>(rect.y + rect.h - radius), pi / 2 },
        { static_cast<float>(rect.x + radius), static_cast<float>(rect.y + radius), pi },
    };
    for (const auto& c : corners) {
        for (int i = 0; i <= segments; ++i) {
            float a = c[2] + (pi / 2) * (static_cast<float>(i) / segments);
            float x = c[0] + std::cos(a) * radius;
            float y = c[1] + std::sin(a) * radius;
            verts.push_back({ { x, y }, colorAt(x), { 0, 0 } });
        }
    }

    int ring = static_cast<int>(verts.size()) - 1;
    std::vector<int> idx;
    idx.reserve(ring * 3);
    for (int i = 0; i < ring; ++i) {
        idx.push_back(0);
        idx.push_back(1 + i);
        idx.push_back(1 + (i + 1) % ring);
    }
    SDL_RenderGeometry(
        m_renderer, nullptr, verts.data(), static_cast<int>(verts.size()), idx.data(), static_cast<int>(idx.size()));
}

void Renderer::fillRoundedRect(const SDL_Rect& rect, int radius, SDL_Color color) {
    fillRoundedImpl(rect, radius, color, color);
}

void Renderer::fillRoundedGradient(const SDL_Rect& rect, int radius, SDL_Color from, SDL_Color to) {
    fillRoundedImpl(rect, radius, from, to);
}

void Renderer::drawRoundedRect(const SDL_Rect& rect, int radius, SDL_Color color, int thickness) {
    radius = std::max(0, std::min(radius, std::min(rect.w, rect.h) / 2));
    const int segments = 6;
    const float pi = 3.14159265f;
    const float corners[4][3] = {
        { static_cast<float>(rect.x + rect.w - radius), static_cast<float>(rect.y + radius), -pi / 2 },
        { static_cast<float>(rect.x + rect.w - radius), static_cast<float>(rect.y + rect.h - radius), 0 },
        { static_cast<float>(rect.x + radius), static_cast<float>(rect.y + rect.h - radius), pi / 2 },
        { static_cast<float>(rect.x + radius), static_cast<float>(rect.y + radius), pi },
    };
    std::vector<SDL_FPoint> pts;
    for (const auto& c : corners) {
        for (int i = 0; i <= segments; ++i) {
            float a = c[2] + (pi / 2) * (static_cast<float>(i) / segments);
            pts.push_back({ c[0] + std::cos(a) * radius, c[1] + std::sin(a) * radius });
        }
    }
    for (size_t i = 0; i < pts.size(); ++i) {
        const SDL_FPoint& a = pts[i];
        const SDL_FPoint& b = pts[(i + 1) % pts.size()];
        drawThickLine(a.x, a.y, b.x, b.y, static_cast<float>(thickness), color);
    }
}

void Renderer::drawThickLine(float x1, float y1, float x2, float y2, float thickness, SDL_Color color) {
    float dx = x2 - x1;
    float dy = y2 - y1;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len <= 0.0001f)
        return;
    float nx = -dy / len * thickness * 0.5f;
    float ny = dx / len * thickness * 0.5f;

    SDL_Vertex v[4] = {
        { { x1 + nx, y1 + ny }, color, { 0, 0 } },
        { { x2 + nx, y2 + ny }, color, { 0, 0 } },
        { { x2 - nx, y2 - ny }, color, { 0, 0 } },
        { { x1 - nx, y1 - ny }, color, { 0, 0 } },
    };
    const int idx[6] = { 0, 1, 2, 0, 2, 3 };
    SDL_RenderGeometry(m_renderer, nullptr, v, 4, idx, 6);
}

void Renderer::fillCircle(float cx, float cy, float radius, SDL_Color color) {
    const int segments = std::max(8, static_cast<int>(radius * 1.5f));
    const float pi = 3.14159265f;
    std::vector<SDL_Vertex> verts;
    verts.reserve(segments + 1);
    verts.push_back({ { cx, cy }, color, { 0, 0 } });
    for (int i = 0; i < segments; ++i) {
        float a = 2 * pi * static_cast<float>(i) / segments;
        verts.push_back({ { cx + std::cos(a) * radius, cy + std::sin(a) * radius }, color, { 0, 0 } });
    }
    std::vector<int> idx;
    idx.reserve(segments * 3);
    for (int i = 0; i < segments; ++i) {
        idx.push_back(0);
        idx.push_back(1 + i);
        idx.push_back(1 + (i + 1) % segments);
    }
    SDL_RenderGeometry(
        m_renderer, nullptr, verts.data(), static_cast<int>(verts.size()), idx.data(), static_cast<int>(idx.size()));
}

} // namespace rr99
