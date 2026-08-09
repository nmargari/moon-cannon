// Physics.h
//
// The entire gravity simulation. Deliberately tiny: a kinematic (fixed,
// pre-programmed) circular orbit for the Moon, Newtonian point-mass gravity
// from both bodies acting on the projectile, and one fixed-timestep
// integrator step. Nothing else in the game touches physics math directly --
// Game.cpp only ever calls IntegrateStep() in a loop.
#pragma once
#include "raylib.h"

namespace Physics
{

// World position of the Moon's center at simulation time `simTime` seconds,
// moving on a fixed circular path around the Earth (which sits at the world
// origin). This is a *kinematic* orbit: the Moon's motion is prescribed by
// this formula, not simulated -- it is not itself pulled on by the
// projectile's (negligible) gravity, only Earth and Moon pull on the
// projectile. That is the "restricted three-body problem" simplification,
// and it's exactly what makes the Moon's future position something the
// player can, in principle, predict -- the whole game is that prediction.
Vector2 MoonPosition(float simTime);

// Velocity of the Moon along that same orbit, i.e. d/dt of MoonPosition.
// Used only for relative-speed checks (impact speed, orbital capture).
Vector2 MoonVelocity(float simTime);

// Newtonian gravitational acceleration on a point at `pos` from a body with
// standard gravitational parameter `mu` (= G * mass) located at `bodyPos`.
// accel = mu / r^2, directed from `pos` toward the body.
Vector2 GravityAccel(Vector2 pos, Vector2 bodyPos, float mu);

// Sum of the Earth's and Moon's pull on the projectile at `pos`, with the
// Moon's position looked up for the given `simTime`.
Vector2 TotalAccel(Vector2 pos, float simTime);

// Advances (pos, vel) by exactly one fixed step `dt` using semi-implicit
// (a.k.a. symplectic) Euler integration: velocity is updated from the
// acceleration at the CURRENT position first, and only then is position
// updated using the NEW velocity. This ordering is what makes it
// "symplectic" -- it approximately conserves orbital energy over long runs.
// Plain (explicit) Euler updates position with the OLD velocity instead,
// which leaks energy every step and makes orbits visibly spiral outward
// even at small dt. Always call this with the small, fixed C::PHYSICS_DT,
// substepping as many times as needed to cover a frame -- never with a
// frame's variable delta time, which would make the simulation both
// unstable and non-deterministic.
void IntegrateStep(Vector2 &pos, Vector2 &vel, float simTime, float dt);

} // namespace Physics
