#ifndef RR99_RENDER_RENDERER_H
#define RR99_RENDER_RENDERER_H

#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace rr99 {

class Sprite;

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool initialize(const std::string& title, int width, int height, bool fullscreen);
    void beginFrame();
    void endFrame();

    SDL_Renderer* getSDLRenderer() const {
        return m_renderer;
    }
    SDL_Window* getWindow() const {
        return m_window;
    }

    int getWidth() const {
        return m_width;
    }
    int getHeight() const {
        return m_height;
    }

    void setLogicalSize(int w, int h);
    void resize(int w, int h);

    // Texture management
    SDL_Texture* loadTexture(const std::string& path);
    void unloadTexture(SDL_Texture* texture);

    // Sprite batching support (primitive)
    void drawSprite(
        SDL_Texture* texture, const SDL_Rect* src, const SDL_Rect* dst, double angle = 0.0, const SDL_Point* center = nullptr,
        SDL_RendererFlip flip = SDL_FLIP_NONE);

    void drawRect(const SDL_Rect* rect, SDL_Color color, bool filled = false);
    void drawRect(const SDL_Rect& rect, SDL_Color color, bool filled = false);

    // Text rendering (SDL_ttf)
    bool loadFont(const std::string& path, int size = 16);
    void drawText(int x, int y, const std::string& text, SDL_Color color, int size = 16);
    void drawTextCentered(int y, const std::string& text, SDL_Color color, int size = 16);
    int textWidth(const std::string& text, int size = 16);

    // Exact pixel-size text with optional outline and alpha (fonts cached per size/outline)
    void drawTextPx(
        int x, int y, const std::string& text, SDL_Color color, int px, int outline = 0, bool bold = false);
    int textWidthPx(const std::string& text, int px, bool bold = false);

    // Shapes (alpha blended)
    void fillGradientRect(const SDL_Rect& rect, SDL_Color from, SDL_Color to, bool horizontal = false);
    void fillRoundedRect(const SDL_Rect& rect, int radius, SDL_Color color);
    void fillRoundedGradient(const SDL_Rect& rect, int radius, SDL_Color from, SDL_Color to);
    void drawRoundedRect(const SDL_Rect& rect, int radius, SDL_Color color, int thickness = 1);
    void drawThickLine(float x1, float y1, float x2, float y2, float thickness, SDL_Color color);
    void fillCircle(float cx, float cy, float radius, SDL_Color color);

private:
    TTF_Font* fontFor(int px, int outline, bool bold);
    void fillRoundedImpl(const SDL_Rect& rect, int radius, SDL_Color from, SDL_Color to);

    std::string m_fontPath;
    std::map<std::pair<int, int>, TTF_Font*> m_fontCache;

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    TTF_Font* m_font = nullptr;
    TTF_Font* m_fontSmall = nullptr;
    TTF_Font* m_fontLarge = nullptr;
    int m_width = 0;
    int m_height = 0;
    bool m_initialized = false;
};

} // namespace rr99

#endif // RR99_RENDER_RENDERER_H
