// Game.h
//
// Everything that isn't pure physics: game state, input, the trail, outcome
// classification, budget/day progression, and all drawing.
#pragma once
#include "raylib.h"
#include "Constants.h"
#include <deque>
#include <random>
#include <string>

enum class GameState
{
    Aiming, // player is setting angle/charge
    Flight, // projectile is in the air, sim is running
    Result, // showing the outcome banner for the last shot
    GameOver, // out of budget
};

enum class Outcome
{
    None,
    GentleLanding, // best win: low relative speed at the Moon's surface
    OrbitCapture,  // win: gravitationally captured around the Moon
    FreeReturn,    // win: swung past the Moon and is heading back to Earth
    Crash,         // failure: hit the Moon too fast
    Escape,        // failure: left the play area for good
    FellBack,      // failure: never seriously threatened the Moon at all
};

struct TrailPoint
{
    Vector2 pos;
    float bornAt; // simTime at which this point was recorded, for fading
};

class Game
{
public:
    Game();

    void Update(float dt);
    void Draw() const;

private:
    // --- persistent run state ---
    GameState state = GameState::Aiming;
    Outcome outcome = Outcome::None;
    float simTime = 0.0f; // the one clock that everything (Moon's orbit) runs on
    int day = 1;
    int level = 1;
    int budget = C::START_BUDGET;

    // --- aim inputs, locked once fired ---
    float angleDeg = 0.0f;
    float charge = 18.0f;

    // --- active flight ---
    Vector2 projPos{};
    Vector2 projVel{};
    float flightTime = 0.0f;    // seconds of simulated flight, this shot
    float physicsAccum = 0.0f;  // leftover real time not yet consumed by a physics substep
    bool hadMoonEncounter = false;
    float captureTimer = 0.0f;
    bool fastForward = false;
    std::deque<TrailPoint> trail;
    float trailAccum = 0.0f;

    // --- rng: day-jump size and charge scatter ---
    std::mt19937 rng{std::random_device{}()};

    // --- flavor text, re-rolled on state transitions ---
    std::string resultTitle;
    std::string resultBody;
    std::string nichollLine;

    // update helpers
    void UpdateAiming(float dt);
    void UpdateFlight(float dt);
    void StepOnce(); // exactly one C::PHYSICS_DT of simulation + outcome checks
    void EndFlight(Outcome o);
    void FireProjectile();
    void StartNextWindow();
    void RollNichollLine();

    // geometry / misc helpers
    Vector2 CannonMouth() const;
    Vector2 CannonDirection() const;
    Vector2 WorldToScreen(Vector2 world) const;
    int ShotCost(float chargeValue) const;

    // draw helpers
    void DrawStarfield() const;
    void DrawWorldBodies() const;
    void DrawTrail() const;
    void DrawProjectile() const;
    void DrawAimingUI() const;
    void DrawFlightUI() const;
    void DrawResultBanner() const;
    void DrawGameOverUI() const;
};
