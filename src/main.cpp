// From the Earth to the Moon -- a one-shot ballistics game.
//
// Set an angle and a powder charge, fire the Columbiad, then watch. There is
// no steering once the projectile leaves the barrel: the whole game is
// deciding, beforehand, whether you read the shot right.
#include "Game.h"
#include "Constants.h"
#include "raylib.h"

int main()
{
    InitWindow(C::SCREEN_W, C::SCREEN_H, "From the Earth to the Moon");
    SetTargetFPS(60);

    Game game;

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();
        if (dt > 0.05f)
        {
            dt = 0.05f; // avoid a huge substep burst after e.g. a window drag stall
        }

        game.Update(dt);
        game.Draw();
    }

    CloseWindow();
    return 0;
}
