#ifndef RR99_RENDER_UI_MENUTHEME_H
#define RR99_RENDER_UI_MENUTHEME_H

#include <SDL2/SDL.h>

#include <array>
#include <initializer_list>

namespace rr99 {

class Renderer;

// Shared look for the front-end screens (main menu, credits, ...).
namespace menu_theme {

constexpr float kPi = 3.14159265f;

constexpr SDL_Color kPink = { 255, 46, 136, 255 };
constexpr SDL_Color kOrange = { 255, 160, 40, 255 };
constexpr SDL_Color kGold = { 255, 214, 64, 255 };
constexpr SDL_Color kCyan = { 64, 224, 255, 255 };
constexpr SDL_Color kInk = { 18, 10, 40, 255 };
constexpr SDL_Color kWhite = { 255, 255, 255, 255 };

SDL_Color withAlpha(SDL_Color c, float a);
float easeOutBack(float t);

// Deterministic hash so menu decoration doesn't consume the gameplay RNG.
float hash01(unsigned int n);

struct KeyHint {
    const char* key;
    const char* action;
};

// Row of keycap-style control hints centred at the bottom of the screen.
void drawKeyHints(Renderer& renderer, int w, int h, std::initializer_list<KeyHint> hints);

} // namespace menu_theme

// Animated dusk backdrop: panning photo, tint, sunset glow, retro floor grid, sparkles.
class MenuBackground {
public:
    void load(Renderer& renderer);
    void unload(Renderer& renderer);
    void tick(float dt);
    void draw(Renderer& renderer, int w, int h) const;

private:
    struct Sparkle {
        float x, y, speed, size, phase;
    };

    SDL_Texture* m_texture = nullptr;
    int m_texW = 0;
    int m_texH = 0;
    float m_time = 0.0f;
    std::array<Sparkle, 40> m_sparkles{};
};

} // namespace rr99

#endif // RR99_RENDER_UI_MENUTHEME_H
