# From the Earth to the Moon

A tiny 2D ballistics game in C++17 + [raylib](https://www.raylib.com/), based
on Jules Verne's 1865 novel *From the Earth to the Moon*. The Baltimore Gun
Club has built the Columbiad; you set its elevation and powder charge, fire,
and watch. There is **no steering once the shot leaves the barrel** — the
whole game is deciding, beforehand, whether you read it right.

All art is raylib primitives (circles, lines, text) — no external assets,
and nothing borrowed from any later film/comic adaptation. Story bits
(Nicholl, Ardan) are drawn only from the public-domain novel.

## Building

### CMake (preferred)

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/moon_cannon
```

This looks for raylib first via `find_package(raylib)`, then falls back to
`pkg-config`. If neither finds it, install raylib (your package manager's
`raylib`/`libraylib-dev`, or build from
[github.com/raysan5/raylib](https://github.com/raysan5/raylib) and
`make install`) and re-run cmake.

### Raw compiler command

```sh
g++ -std=c++17 -O2 src/*.cpp -o moon_cannon $(pkg-config --cflags --libs raylib)
```

(swap `g++` for `clang++` if you prefer; both were used to sanity-check this
during development). On macOS without pkg-config, link manually instead:

```sh
clang++ -std=c++17 -O2 src/*.cpp -o moon_cannon -lraylib -framework IOKit -framework Cocoa -framework OpenGL
```

## Controls

| Action | Keys |
|---|---|
| Adjust launch angle | `A` / `D` or `Left` / `Right` |
| Adjust powder charge | `W` / `S` or `Up` / `Down` |
| Fire | `Space` or `Enter` |
| Fast-forward an in-flight shot | hold `Space` or `Shift` |
| Continue after a result | `Space` or `Enter` |
| Start a new run after going broke | `R` |

The orange line during aiming is the shot's **initial velocity vector only**
— not a predicted path. The Moon keeps moving while you aim, so you're
always aiming at where it's *going to be*, not where it is.

## What each outcome means

The projectile carries a crew (Michel Ardan), so a fast impact is a failure,
not a win — a spectrum of outcomes is graded when the flight ends:

| Outcome | Verdict | What happened |
|---|---|---|
| **Gentle Lunar Landing** | Best win | Reached the Moon's surface slowly enough to survive |
| **Captured Into Lunar Orbit** | Win | Caught by the Moon's gravity into a stable loop around it — the novel's actual ending |
| **Free Return to Earth** | Win | Swung past the Moon and is heading back toward Earth |
| **Crash — Crew Lost** | Failure | Hit the Moon too fast |
| **Lost to Deep Space** | Failure | Escaped the play area for good |
| **Fell Back to Earth** | Failure | Never seriously threatened the Moon at all |

## The stakes

- **One shot per launch window.** Once you fire, the Moon has moved on by
  the time the Gun Club re-arms the cannon — each window is a fresh problem,
  not something to brute-force by retrying.
- **A war chest.** Every shot costs francs proportional to its charge; run
  the chest to zero and the run ends (`R` to start over).
- **Hidden scatter.** The powder charge you set is nudged by a small random
  amount (±3.5%) at the moment of firing, invisibly. Aim for the *center* of
  a safe band, not one exact number.
- **Captain Nicholl** needles you with a line before every shot and after
  every result; each win nudges the "level" up as a light difficulty/flavor
  counter.

## How the physics works

Everything lives in `src/Physics.h/.cpp` and is deliberately small:

- The **Earth** is fixed at the world origin. The **Moon** moves on a fixed
  circular path around it (`Physics::MoonPosition`) — a "restricted
  three-body" simplification: the Moon pulls on the projectile, but the
  (negligible) projectile doesn't pull back on the Moon. That's what makes
  the Moon's future position something you can, in principle, predict.
- The projectile feels **Newtonian gravity from both bodies**, summed
  (`Physics::TotalAccel`): `accel = mu / r^2` toward each body, where `mu`
  is that body's `G * mass` (stored directly — there's no reason to invent a
  separate `G` and mass when only their product ever matters).
- Integration is **fixed-timestep semi-implicit (symplectic) Euler**
  (`Physics::IntegrateStep`), substepped as needed to cover a frame
  (`Game::UpdateFlight`). Velocity updates from the *current* position's
  acceleration, then position updates from the *new* velocity — that
  ordering approximately conserves orbital energy over long runs, unlike
  plain Euler, which visibly leaks energy and spirals orbits outward.
- Outcome classification (`Game::StepOnce`, bottom half) runs every physics
  substep and checks, in priority order: Moon impact (gentle vs. crash) →
  sustained negative orbital energy relative to the Moon within a capture
  radius (orbit capture) → back within range of Earth after having reached
  the Moon (free return) → Earth impact without ever reaching the Moon
  (fell back) → past the outer play boundary (escape) → a simulated-time
  safety valve, in case a shot finds an oddly stable orbit and never
  resolves on its own.

## Tuning game-feel

All of the following live in `src/Constants.h`, grouped and commented:

- **`MU_EARTH` / `MU_MOON`** — gravitational strength of each body. Bigger
  `MU_EARTH` means a steeper drop-off and a higher escape velocity (currently
  ≈25.8 u/s from the surface, i.e. close to `MAX_CHARGE`). Bigger `MU_MOON`
  makes lunar encounters more dramatic (easier capture, but also a higher
  minimum impact speed — see below).
- **`MOON_ORBIT_RADIUS` / `MOON_ORBIT_PERIOD`** — how far out and how fast
  the Moon orbits. A shorter period means the Moon visibly moves more during
  a single flight, which raises the difficulty of leading the shot.
- **`GENTLE_LANDING_MAX_REL_SPEED`** — the cutoff between a soft landing and
  a crash. Note there's a hard physical floor here: because there's no
  braking burn, hitting the Moon at all always means picking up at least
  roughly its own local escape velocity (`sqrt(2*MU_MOON/MOON_RADIUS)`) by
  energy conservation — the same reason real lunar landers need retrorockets.
  If you push `MU_MOON` up, raise this threshold to match, or "gentle" may
  become unreachable.
- **`CAPTURE_RADIUS` / `CAPTURE_SUSTAIN_TIME`** — how close and how long a
  bound pass around the Moon has to last before it counts as a captured
  orbit rather than a flyby.
- **`DAY_JUMP_MIN` / `DAY_JUMP_MAX`** — how far the Moon's clock jumps
  between launch windows.
- **`START_BUDGET` / `CHARGE_COST_PER_UNIT`** — total war chest and cost per
  unit of charge. Their ratio sets roughly how many shots a run allows.
- **`SCATTER_FRACTION`** — the hidden charge-scatter amount.
- **`VIEW_SCALE`** — pixels per world unit, purely cosmetic (zoom).

## Project layout

```
CMakeLists.txt
src/
  Constants.h   -- every tunable number, grouped and commented
  Physics.h/.cpp -- gravity, the Moon's orbit, the integrator (no game logic)
  Game.h/.cpp   -- state machine, input, outcome classification, drawing
  main.cpp      -- window setup and the main loop
```

## License

MIT — see [LICENSE](LICENSE).
