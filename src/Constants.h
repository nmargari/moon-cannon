// Constants.h
//
// Every tunable knob for the game lives here, grouped by what it affects.
// See README.md ("Tuning") for a guided tour of which ones to turn first.
//
// Units are "game units" (u), not real-world SI -- they're picked purely so
// the trajectories are stable to integrate and readable on screen, per the
// brief. 1 world unit = VIEW_SCALE pixels on screen.
#pragma once
#include "raylib.h"

namespace C
{

// ---------------- Window & camera ----------------
constexpr int SCREEN_W = 1280;
constexpr int SCREEN_H = 900;
// The Earth sits at the world origin (0,0); this is where that maps to on
// screen. Everything else (Moon, projectile, trail) is drawn relative to it.
constexpr Vector2 EARTH_SCREEN_CENTER = {640.0f, 470.0f};
constexpr float VIEW_SCALE = 6.0f; // pixels per world unit

// ---------------- Bodies ----------------
constexpr float EARTH_RADIUS = 6.0f;
constexpr float MOON_RADIUS = 1.8f;
constexpr float MOON_ORBIT_RADIUS = 60.0f; // Moon-center distance from Earth-center
constexpr float MOON_ORBIT_PERIOD = 90.0f; // seconds for one full revolution

// ---------------- Gravity ----------------
// We store G*mass directly as the "standard gravitational parameter" (mu)
// for each body instead of G and mass separately -- Newtonian gravity only
// ever needs the product (accel = mu / r^2), so there's no reason to invent
// a G and two masses when one number per body does the same job.
constexpr float MU_EARTH = 2000.0f;
constexpr float MU_MOON = 40.0f;
// With these numbers, Earth's surface escape velocity is
// sqrt(2*MU_EARTH/EARTH_RADIUS) =~ 25.8 u/s -- that's the rough ceiling
// for a shot that's going anywhere at all. See MAX_CHARGE below.

// ---------------- Integration ----------------
constexpr float PHYSICS_DT = 1.0f / 240.0f; // fixed physics substep, seconds
constexpr int MAX_SUBSTEPS_PER_FRAME = 240;  // safety clamp (e.g. after alt-tab)

// ---------------- Cannon / aiming ----------------
// Angle is measured from "straight up" out of the Columbiad's mouth at the
// top of the Earth; positive leans the shot in the +x (rightward) direction.
constexpr float MIN_ANGLE_DEG = -80.0f;
constexpr float MAX_ANGLE_DEG = 80.0f;
constexpr float MIN_CHARGE = 6.0f;
constexpr float MAX_CHARGE = 30.0f;
constexpr float AIM_ANGLE_RATE = 30.0f; // degrees/sec while a key is held
constexpr float AIM_CHARGE_RATE = 6.0f; // charge units/sec while a key is held

// ---------------- Outcome thresholds ----------------
// A hand-tuned trajectory can just barely bring relative speed at impact
// under ~5.5 u/s (the Moon's own gravity well guarantees SOME impact speed,
// like a real lunar lander needs retrorockets to avoid). 7.0 leaves a small
// margin for a very good, not-quite-perfect shot to still count as gentle.
constexpr float GENTLE_LANDING_MAX_REL_SPEED = 7.0f;
// How close counts as "the Moon was actually threatened this shot" -- used
// to tell a FREE_RETURN (reached the Moon, swung back) apart from a shot
// that just never got anywhere near it (FELL_BACK).
constexpr float MOON_ENCOUNTER_RADIUS = 20.0f;
// Inside this radius, and moving slower than the Moon's own escape speed
// relative to it, the projectile is treated as gravitationally bound to the
// Moon rather than merely passing through its neighborhood.
constexpr float CAPTURE_RADIUS = 15.0f;
constexpr float CAPTURE_SUSTAIN_TIME = 12.0f; // seconds bound before it counts as a real orbit
constexpr float FREE_RETURN_EARTH_THRESHOLD = 30.0f; // back within this of Earth, after an encounter, = free return
constexpr float PLAY_BOUNDARY = MOON_ORBIT_RADIUS * 3.0f; // past this, it's gone for good
constexpr float MAX_FLIGHT_TIME = 240.0f; // simulated seconds; safety valve for odd stable orbits

// ---------------- Pacing / stakes ----------------
// Between launch windows, the Gun Club spends a "day" re-arming the
// Columbiad -- the Moon doesn't wait, so its orbital clock jumps forward by
// a random amount in this range.
constexpr float DAY_JUMP_MIN = 14.0f;
constexpr float DAY_JUMP_MAX = 38.0f;
constexpr int START_BUDGET = 1200;       // francs in the war chest
constexpr int CHARGE_COST_PER_UNIT = 30; // francs spent per unit of charge

// ---------------- Input scatter ----------------
// The actual charge used for a shot is randomly perturbed by up to this
// fraction -- powder never burns exactly the same way twice. The player
// only ever sees the CHARGE they set, never the perturbed value, so the
// skill is leaving margin, not memorizing a single number.
constexpr float SCATTER_FRACTION = 0.035f; // +/- 3.5%

// ---------------- Trail ----------------
constexpr float TRAIL_POINT_INTERVAL = 0.05f; // seconds between recorded trail points
constexpr float TRAIL_LIFETIME = 6.0f;        // seconds for a trail point to fully fade

// ---------------- Fast-forward ----------------
// Held during flight to skip through a long, uneventful coast.
constexpr float FAST_FORWARD_MULTIPLIER = 8.0f;

} // namespace C
