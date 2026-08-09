#include "Game.h"
#include "Physics.h"
#include "raymath.h"
#include <algorithm>
#include <cmath>

namespace
{

// Word-wraps `text` to fit within `maxWidth` pixels at `fontSize` and draws
// it starting at (x, y), one DrawText call per line. Small helper local to
// this file -- raylib's default font has no built-in wrapping.
void DrawWrappedText(const std::string &text, int x, int y, int maxWidth, int fontSize, Color color)
{
    std::string line;
    int lineY = y;
    size_t pos = 0;
    while (pos <= text.size())
    {
        size_t next = text.find(' ', pos);
        std::string word = text.substr(pos, next == std::string::npos ? std::string::npos : next - pos);
        std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && MeasureText(candidate.c_str(), fontSize) > maxWidth)
        {
            DrawText(line.c_str(), x, lineY, fontSize, color);
            lineY += fontSize + 6;
            line = word;
        }
        else
        {
            line = candidate;
        }
        if (next == std::string::npos)
        {
            break;
        }
        pos = next + 1;
    }
    if (!line.empty())
    {
        DrawText(line.c_str(), x, lineY, fontSize, color);
    }
}

} // namespace

Game::Game()
{
    RollNichollLine();
}

// ---------------------------------------------------------------- Update --

void Game::Update(float dt)
{
    switch (state)
    {
        case GameState::Aiming:
            UpdateAiming(dt);
            break;
        case GameState::Flight:
            UpdateFlight(dt);
            break;
        case GameState::Result:
            if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER))
            {
                StartNextWindow();
            }
            break;
        case GameState::GameOver:
            if (IsKeyPressed(KEY_R))
            {
                *this = Game();
            }
            break;
    }
}

void Game::UpdateAiming(float dt)
{
    // The Moon keeps drifting while you take aim -- that's the whole game:
    // you have to read where it's going, not where it is right now.
    simTime += dt;

    float angleStep = C::AIM_ANGLE_RATE * dt;
    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A))
    {
        angleDeg -= angleStep;
    }
    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D))
    {
        angleDeg += angleStep;
    }
    angleDeg = Clamp(angleDeg, C::MIN_ANGLE_DEG, C::MAX_ANGLE_DEG);

    float chargeStep = C::AIM_CHARGE_RATE * dt;
    if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S))
    {
        charge -= chargeStep;
    }
    if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W))
    {
        charge += chargeStep;
    }
    charge = Clamp(charge, C::MIN_CHARGE, C::MAX_CHARGE);

    if ((IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) && budget >= ShotCost(charge))
    {
        FireProjectile();
    }
}

void Game::UpdateFlight(float dt)
{
    fastForward = IsKeyDown(KEY_SPACE) || IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
    float speedMul = fastForward ? C::FAST_FORWARD_MULTIPLIER : 1.0f;

    // Fixed-timestep accumulator: bank this frame's (scaled) real time and
    // consume it in whole PHYSICS_DT chunks. This keeps the simulation
    // identical regardless of the display's frame rate -- fast-forward just
    // banks time faster, it never changes the size of a physics step.
    physicsAccum += dt * speedMul;
    int substeps = 0;
    while (physicsAccum >= C::PHYSICS_DT && substeps < C::MAX_SUBSTEPS_PER_FRAME)
    {
        StepOnce();
        physicsAccum -= C::PHYSICS_DT;
        ++substeps;
        if (state != GameState::Flight)
        {
            break; // outcome resolved mid-loop
        }
    }
}

void Game::StepOnce()
{
    Physics::IntegrateStep(projPos, projVel, simTime, C::PHYSICS_DT);
    simTime += C::PHYSICS_DT;
    flightTime += C::PHYSICS_DT;

    trailAccum += C::PHYSICS_DT;
    if (trailAccum >= C::TRAIL_POINT_INTERVAL)
    {
        trailAccum = 0.0f;
        trail.push_back({projPos, simTime});
    }
    while (!trail.empty() && simTime - trail.front().bornAt > C::TRAIL_LIFETIME)
    {
        trail.pop_front();
    }

    Vector2 moonPos = Physics::MoonPosition(simTime);
    Vector2 moonVel = Physics::MoonVelocity(simTime);
    Vector2 relVel = Vector2Subtract(projVel, moonVel);

    float dE = Vector2Length(projPos);
    float dM = Vector2Distance(projPos, moonPos);

    if (dM < C::MOON_ENCOUNTER_RADIUS)
    {
        hadMoonEncounter = true;
    }

    // Specific orbital energy of the projectile relative to the Moon ALONE
    // (ignoring Earth's pull for this one check): negative means that, if
    // the Moon were the only thing nearby, this path would be a closed
    // ellipse around it rather than a flyby. Combined with being inside
    // CAPTURE_RADIUS and sustained for a while, that's our stand-in for
    // "captured into lunar orbit".
    float energyRelMoon = 0.5f * Vector2LengthSqr(relVel) - C::MU_MOON / dM;
    if (dM < C::CAPTURE_RADIUS && energyRelMoon < 0.0f)
    {
        captureTimer += C::PHYSICS_DT;
    }
    else
    {
        captureTimer = 0.0f;
    }

    // --- terminal conditions, checked in priority order ---
    if (dM <= C::MOON_RADIUS)
    {
        float relSpeed = Vector2Length(relVel);
        EndFlight(relSpeed <= C::GENTLE_LANDING_MAX_REL_SPEED ? Outcome::GentleLanding : Outcome::Crash);
        return;
    }
    if (captureTimer >= C::CAPTURE_SUSTAIN_TIME)
    {
        EndFlight(Outcome::OrbitCapture);
        return;
    }
    // Checked before a plain Earth hit: if the Moon was already reached,
    // coming back within range of Earth is the WIN condition (free return),
    // not a crash landing -- we resolve it here rather than waiting for an
    // actual (and much more violent) surface impact.
    if (hadMoonEncounter && dE <= C::FREE_RETURN_EARTH_THRESHOLD)
    {
        EndFlight(Outcome::FreeReturn);
        return;
    }
    if (dE <= C::EARTH_RADIUS)
    {
        EndFlight(Outcome::FellBack);
        return;
    }
    if (dE >= C::PLAY_BOUNDARY)
    {
        EndFlight(Outcome::Escape);
        return;
    }
    if (flightTime >= C::MAX_FLIGHT_TIME)
    {
        // Safety valve so an odd, barely-stable orbit can't stall the game
        // forever: resolve it one way or the other based on where it is.
        EndFlight(dE > C::MOON_ORBIT_RADIUS ? Outcome::Escape : Outcome::FellBack);
        return;
    }
}

void Game::EndFlight(Outcome o)
{
    outcome = o;
    state = GameState::Result;

    switch (o)
    {
        case Outcome::GentleLanding:
            resultTitle = "GENTLE LUNAR LANDING";
            resultBody = "The Columbiad's crew steps out onto the lunar surface. Ardan doffs his hat to a crowd four hundred thousand kilometres away.";
            ++level;
            break;
        case Outcome::OrbitCapture:
            resultTitle = "CAPTURED INTO LUNAR ORBIT";
            resultBody = "The Moon's pull catches the projectile fast, and it swings on as a new and very small satellite. The travellers live to orbit another day.";
            ++level;
            break;
        case Outcome::FreeReturn:
            resultTitle = "FREE RETURN TO EARTH";
            resultBody = "The capsule loops around the Moon and falls back toward Earth. A near thing, but the Gun Club will call it a triumph regardless.";
            ++level;
            break;
        case Outcome::Crash:
            resultTitle = "CRASH -- CREW LOST";
            resultBody = "The projectile meets the Moon far too fast to survive. Captain Nicholl removes his hat and says nothing at all.";
            break;
        case Outcome::Escape:
            resultTitle = "LOST TO DEEP SPACE";
            resultBody = "Neither Earth nor Moon can call the projectile home again. It sails on, outbound, forever.";
            break;
        case Outcome::FellBack:
            resultTitle = "FELL BACK TO EARTH";
            resultBody = "The charge was never enough to trouble the Moon. The crew returns to solid ground rather sooner than planned.";
            break;
        default:
            break;
    }

    RollNichollLine();
}

void Game::FireProjectile()
{
    budget -= ShotCost(charge);

    // Hidden scatter: the player only ever sees/sets `charge`. The powder's
    // actual burn varies a little every time, so the speed that really
    // leaves the barrel is `charge` nudged by a small random fraction.
    std::uniform_real_distribution<float> scatterDist(-C::SCATTER_FRACTION, C::SCATTER_FRACTION);
    float actualCharge = charge * (1.0f + scatterDist(rng));

    projPos = CannonMouth();
    projVel = Vector2Scale(CannonDirection(), actualCharge);

    flightTime = 0.0f;
    physicsAccum = 0.0f;
    hadMoonEncounter = false;
    captureTimer = 0.0f;
    fastForward = false;
    trail.clear();
    trailAccum = 0.0f;
    outcome = Outcome::None;

    state = GameState::Flight;
}

void Game::StartNextWindow()
{
    ++day;
    // The Gun Club spends a "day" re-arming the Columbiad; the Moon doesn't
    // wait around, so its orbital clock jumps forward on its own.
    std::uniform_real_distribution<float> jumpDist(C::DAY_JUMP_MIN, C::DAY_JUMP_MAX);
    simTime += jumpDist(rng);

    if (budget < ShotCost(C::MIN_CHARGE))
    {
        state = GameState::GameOver;
        return;
    }
    state = GameState::Aiming;
    outcome = Outcome::None;
}

void Game::RollNichollLine()
{
    static const std::string lines[] = {
        "\"You will never hit so small a target,\" says Nicholl, checking his watch.",
        "Nicholl wagers another thousand dollars against your aim.",
        "\"The Moon,\" Nicholl sniffs, \"is not so easily flattered.\"",
        "Nicholl studies your angle and permits himself a small, cruel smile.",
        "\"Powder is cheap,\" says Nicholl. \"Precision is not.\"",
        "Nicholl reminds the Club that enthusiasm alone has never pierced armor plate.",
        "\"Barbicane's arithmetic,\" Nicholl mutters, \"has always struck me as optimistic.\"",
        "Nicholl bets against you again. He has not yet lost this bet.",
    };
    std::uniform_int_distribution<size_t> d(0, (sizeof(lines) / sizeof(lines[0])) - 1);
    nichollLine = lines[d(rng)];
}

// --------------------------------------------------------------- Helpers --

Vector2 Game::CannonMouth() const
{
    return {0.0f, -C::EARTH_RADIUS};
}

Vector2 Game::CannonDirection() const
{
    float rad = angleDeg * DEG2RAD;
    return {sinf(rad), -cosf(rad)};
}

Vector2 Game::WorldToScreen(Vector2 world) const
{
    return {C::EARTH_SCREEN_CENTER.x + world.x * C::VIEW_SCALE, C::EARTH_SCREEN_CENTER.y + world.y * C::VIEW_SCALE};
}

int Game::ShotCost(float chargeValue) const
{
    return static_cast<int>(chargeValue * C::CHARGE_COST_PER_UNIT);
}

// ------------------------------------------------------------------ Draw --

void Game::Draw() const
{
    BeginDrawing();
    ClearBackground(Color{8, 8, 14, 255});

    DrawStarfield();
    DrawWorldBodies();
    DrawTrail();
    if (state == GameState::Flight)
    {
        DrawProjectile();
    }

    switch (state)
    {
        case GameState::Aiming:
            DrawAimingUI();
            break;
        case GameState::Flight:
            DrawFlightUI();
            break;
        case GameState::Result:
            DrawResultBanner();
            break;
        case GameState::GameOver:
            DrawGameOverUI();
            break;
    }

    EndDrawing();
}

void Game::DrawStarfield() const
{
    // A fixed, deterministic starfield -- cheap atmosphere, no allocation or
    // per-frame randomness needed. Coordinates come from a simple hash of
    // the star's index rather than any stored state.
    for (int i = 0; i < 180; ++i)
    {
        float fx = fmodf(sinf(i * 12.9898f) * 43758.5453f, 1.0f);
        float fy = fmodf(sinf(i * 78.2330f) * 12543.1234f, 1.0f);
        int x = (int)(fabsf(fx) * C::SCREEN_W);
        int y = (int)(fabsf(fy) * C::SCREEN_H);
        int b = 60 + (i % 5) * 30;
        DrawPixel(x, y, Color{(unsigned char)b, (unsigned char)b, (unsigned char)(b + 10), 255});
    }
}

void Game::DrawWorldBodies() const
{
    Vector2 earthScreen = WorldToScreen({0, 0});

    // The Moon's full orbit, so its racetrack is visible at a glance.
    DrawCircleLines((int)earthScreen.x, (int)earthScreen.y, C::MOON_ORBIT_RADIUS * C::VIEW_SCALE, Color{50, 55, 70, 255});

    DrawCircleV(earthScreen, C::EARTH_RADIUS * C::VIEW_SCALE, Color{50, 110, 190, 255});
    DrawCircleLines((int)earthScreen.x, (int)earthScreen.y, C::EARTH_RADIUS * C::VIEW_SCALE, Color{130, 180, 230, 255});
    DrawText("EARTH", (int)earthScreen.x - 22, (int)earthScreen.y + (int)(C::EARTH_RADIUS * C::VIEW_SCALE) + 6, 14, Color{150, 190, 230, 255});

    Vector2 moonWorld = Physics::MoonPosition(simTime);
    Vector2 moonScreen = WorldToScreen(moonWorld);
    DrawCircleV(moonScreen, C::MOON_RADIUS * C::VIEW_SCALE, Color{205, 205, 210, 255});
    DrawCircleLines((int)moonScreen.x, (int)moonScreen.y, C::MOON_RADIUS * C::VIEW_SCALE, Color{240, 240, 245, 255});
    DrawText("MOON", (int)moonScreen.x - 18, (int)moonScreen.y + (int)(C::MOON_RADIUS * C::VIEW_SCALE) + 6, 14, Color{200, 200, 205, 255});

    // Cannon marker at the Columbiad's mouth.
    Vector2 mouth = WorldToScreen(CannonMouth());
    DrawCircleV(mouth, 4.0f, Color{230, 180, 60, 255});
}

void Game::DrawTrail() const
{
    for (const auto &p : trail)
    {
        float age = simTime - p.bornAt;
        float t = 1.0f - Clamp(age / C::TRAIL_LIFETIME, 0.0f, 1.0f);
        if (t <= 0.0f)
        {
            continue;
        }
        Vector2 s = WorldToScreen(p.pos);
        DrawCircleV(s, 1.2f + t * 1.3f, Color{255, 200, 110, (unsigned char)(t * 230)});
    }
}

void Game::DrawProjectile() const
{
    Vector2 s = WorldToScreen(projPos);
    DrawCircleV(s, 3.5f, RAYWHITE);
    DrawCircleLines((int)s.x, (int)s.y, 5.0f, Color{255, 230, 180, 180});
}

void Game::DrawAimingUI() const
{
    // Predicted aim indicator: ONLY the initial velocity vector, not a
    // predicted path -- the player has to do the extrapolation themselves.
    Vector2 mouth = CannonMouth();
    Vector2 tip = Vector2Add(mouth, Vector2Scale(CannonDirection(), charge));
    Vector2 s0 = WorldToScreen(mouth);
    Vector2 s1 = WorldToScreen(tip);
    DrawLineEx(s0, s1, 2.5f, Color{255, 120, 60, 255});
    DrawCircleV(s1, 4.0f, Color{255, 160, 90, 255});

    int panelW = 400, panelH = 216;
    DrawRectangle(20, 20, panelW, panelH, Fade(BLACK, 0.6f));
    DrawRectangleLinesEx(Rectangle{20, 20, (float)panelW, (float)panelH}, 1.5f, Color{100, 100, 115, 255});
    DrawText("BALTIMORE GUN CLUB -- FIRING SOLUTION", 34, 32, 16, Color{230, 230, 235, 255});
    DrawText(TextFormat("Angle:  %6.1f deg   [A/D or Left/Right]", angleDeg), 34, 62, 16, RAYWHITE);
    DrawText(TextFormat("Charge: %6.1f u     [S/W or Down/Up]", charge), 34, 86, 16, RAYWHITE);

    int cost = ShotCost(charge);
    bool afford = budget >= cost;
    DrawText(TextFormat("Cost:   %d francs", cost), 34, 112, 16, Color{225, 200, 120, 255});
    DrawText(TextFormat("Budget: %d francs", budget), 34, 136, 16, afford ? RAYWHITE : Color{230, 90, 90, 255});
    DrawText(TextFormat("Day %d   -   Level %d", day, level), 34, 164, 16, Color{160, 200, 255, 255});

    if (afford)
    {
        DrawText("SPACE / ENTER to FIRE", 34, 192, 16, Color{140, 220, 140, 255});
    }
    else
    {
        DrawText("NOT ENOUGH FUNDS -- lower the charge", 34, 192, 16, Color{230, 110, 110, 255});
    }

    DrawWrappedText(nichollLine, 20, C::SCREEN_H - 50, 640, 18, Color{225, 205, 175, 255});
}

void Game::DrawFlightUI() const
{
    DrawRectangle(20, 20, 340, 70, Fade(BLACK, 0.55f));
    DrawText(TextFormat("Flight time: %.1f s", flightTime), 34, 32, 18, RAYWHITE);
    DrawText(fastForward ? "FAST-FORWARD (hold SPACE / SHIFT)" : "hold SPACE / SHIFT to fast-forward", 34, 58, 14, Color{170, 170, 185, 255});
}

void Game::DrawResultBanner() const
{
    DrawRectangle(0, 0, C::SCREEN_W, C::SCREEN_H, Fade(BLACK, 0.55f));

    bool win = (outcome == Outcome::GentleLanding || outcome == Outcome::OrbitCapture || outcome == Outcome::FreeReturn);
    Color edge = win ? Color{110, 200, 120, 255} : Color{205, 90, 90, 255};

    int boxW = 760, boxH = 260;
    int bx = (C::SCREEN_W - boxW) / 2, by = (C::SCREEN_H - boxH) / 2;
    DrawRectangle(bx, by, boxW, boxH, Color{18, 18, 24, 235});
    DrawRectangleLinesEx(Rectangle{(float)bx, (float)by, (float)boxW, (float)boxH}, 3.0f, edge);

    int titleW = MeasureText(resultTitle.c_str(), 30);
    DrawText(resultTitle.c_str(), bx + (boxW - titleW) / 2, by + 26, 30, edge);

    DrawWrappedText(resultBody, bx + 34, by + 76, boxW - 68, 18, RAYWHITE);
    DrawWrappedText(nichollLine, bx + 34, by + boxH - 76, boxW - 68, 16, Color{210, 190, 160, 255});
    DrawText("SPACE / ENTER for the next launch window", bx + 34, by + boxH - 32, 16, Color{170, 210, 170, 255});
}

void Game::DrawGameOverUI() const
{
    DrawRectangle(0, 0, C::SCREEN_W, C::SCREEN_H, Fade(BLACK, 0.7f));
    const char *title = "THE GUN CLUB'S WAR CHEST IS EMPTY";
    int w = MeasureText(title, 34);
    DrawText(title, (C::SCREEN_W - w) / 2, C::SCREEN_H / 2 - 60, 34, Color{225, 130, 100, 255});

    const char *sub = TextFormat("You reached Day %d, Level %d.", day, level);
    int sw = MeasureText(sub, 20);
    DrawText(sub, (C::SCREEN_W - sw) / 2, C::SCREEN_H / 2, 20, RAYWHITE);

    const char *hint = "Press R to raise a new fund and try again";
    int hw = MeasureText(hint, 18);
    DrawText(hint, (C::SCREEN_W - hw) / 2, C::SCREEN_H / 2 + 34, 18, Color{170, 210, 170, 255});
}
