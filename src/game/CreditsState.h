#ifndef RR99_GAME_CREDITSSTATE_H
#define RR99_GAME_CREDITSSTATE_H

#include "core/GameState.h"
#include "render/ui/MenuTheme.h"

namespace rr99 {

class Game;

// Auto-scrolling credits roll. UP/DOWN nudges the scroll, ENTER/BKSP returns to the menu.
class CreditsState : public GameState {
public:
    explicit CreditsState(Game& game);
    ~CreditsState() override = default;

    void enter() override;
    void exit() override;
    void tick(float dt) override;
    void draw(Renderer& renderer) override;
    void handleInput(const InputState& input) override;

private:
    void drawHeader(Renderer& renderer, int w);
    // Draws the roll starting at `top` (may be off-screen); returns its total height.
    int drawRoll(Renderer& renderer, int w, int top, int viewTop, int viewBottom);

    Game* m_game;
    MenuBackground m_background;
    float m_animTimer = 0.0f;
    float m_scroll = 0.0f;
    float m_push = 0.0f;
    int m_rollHeight = 0;
    int m_viewHeight = 0;
};

} // namespace rr99

#endif // RR99_GAME_CREDITSSTATE_H
