#ifndef RR99_GAME_MENUSTATE_H
#define RR99_GAME_MENUSTATE_H

#include "core/GameState.h"
#include "render/ui/MenuTheme.h"

#include <array>

namespace rr99 {

class Game;

class MenuState : public GameState {
public:
    explicit MenuState(Game& game);
    ~MenuState() override = default;

    void enter() override;
    void exit() override;
    void tick(float dt) override;
    void draw(Renderer& renderer) override;
    void handleInput(const InputState& input) override;

private:
    enum MenuOption { Career, Survival, HotSeat, GhostRace, Options, Credits, COUNT };

    void drawCoaster(Renderer& renderer, int w, float baseY);
    void drawTitle(Renderer& renderer, int w, int y);
    void drawButtons(Renderer& renderer, int w, int startY, int btnH, int gap);
    void drawFooter(Renderer& renderer, int w, int h);

    Game* m_game;
    int m_selectedOption = 0;
    float m_animTimer = 0.0f;
    float m_highlightPos = 0.0f; // eased towards m_selectedOption
    std::array<float, COUNT> m_hover{};
    MenuBackground m_background;
};

} // namespace rr99

#endif // RR99_GAME_MENUSTATE_H
