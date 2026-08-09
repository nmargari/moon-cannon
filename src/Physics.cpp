#include "Physics.h"
#include "Constants.h"
#include "raymath.h"
#include <cmath>

namespace Physics
{

Vector2 MoonPosition(float simTime)
{
    float omega = 2.0f * PI / C::MOON_ORBIT_PERIOD; // angular speed, rad/s
    float theta = omega * simTime;
    return {C::MOON_ORBIT_RADIUS * cosf(theta), C::MOON_ORBIT_RADIUS * sinf(theta)};
}

Vector2 MoonVelocity(float simTime)
{
    float omega = 2.0f * PI / C::MOON_ORBIT_PERIOD;
    float theta = omega * simTime;
    // d/dt of (R cos(wt), R sin(wt)) = (-R w sin(wt), R w cos(wt))
    return {-C::MOON_ORBIT_RADIUS * omega * sinf(theta), C::MOON_ORBIT_RADIUS * omega * cosf(theta)};
}

Vector2 GravityAccel(Vector2 pos, Vector2 bodyPos, float mu)
{
    Vector2 toBody = Vector2Subtract(bodyPos, pos);
    float r = Vector2Length(toBody);
    // A flight always ends the instant the projectile reaches a body's
    // surface radius (see Game::StepOnce), so r should never get close to
    // zero in practice. This guard just keeps the function well-defined if
    // it's ever called with a degenerate position.
    if (r < 0.001f)
    {
        r = 0.001f;
    }
    float invR3 = 1.0f / (r * r * r);
    return Vector2Scale(toBody, mu * invR3);
}

Vector2 TotalAccel(Vector2 pos, float simTime)
{
    Vector2 moonPos = MoonPosition(simTime);
    Vector2 aEarth = GravityAccel(pos, {0.0f, 0.0f}, C::MU_EARTH);
    Vector2 aMoon = GravityAccel(pos, moonPos, C::MU_MOON);
    return Vector2Add(aEarth, aMoon);
}

void IntegrateStep(Vector2 &pos, Vector2 &vel, float simTime, float dt)
{
    Vector2 acc = TotalAccel(pos, simTime);
    vel = Vector2Add(vel, Vector2Scale(acc, dt)); // velocity uses the OLD position's accel
    pos = Vector2Add(pos, Vector2Scale(vel, dt)); // position uses the NEW velocity
}

} // namespace Physics
