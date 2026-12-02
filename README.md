# WarehouseBot

WarehouseBot is a C++17 command-line simulator of a robot exploring warehouse aisles. It uses an explicit **stack of exploration frames** to perform depth-first search (DFS), discover open locations, and backtrack from dead ends.

## Why the stack matters

Each stack frame stores a location and which direction the robot should inspect next. The robot pushes a frame when it enters a new aisle. When it has checked north, east, south, and west without finding a new aisle, it pops that frame and returns to the previous location. The top frame is always the robot's current position.

The stack is the heart of the exploration algorithm, rather than an extra history feature. A visited grid prevents loops. DFS finds a route if one exists, but it does **not** guarantee the shortest route.

## Build and run

You need a C++17 compiler such as `g++` or `clang++` and `make`.

```sh
make
./warehousebot
```

Load the included map explicitly:

```sh
./warehousebot --map maps/warehouse.map
```

Or compile directly:

```sh
g++ -std=c++17 -Wall -Wextra -Wpedantic -O2 main.cpp -o warehousebot
```

## Visual walkthrough

The browser companion in `public/` shows the warehouse map, robot, active route, stack frames, and live counters. Its step and run controls make each push and backtrack visible. The native C++ implementation remains in `main.cpp`; the standalone page mirrors the same frame-based DFS so it can run in any modern browser without extra libraries.

Start a local web server from the `public` folder:

```sh
cd public
python3 -m http.server 8000
```

Then open [http://localhost:8000](http://localhost:8000) in a browser. Press **Step** to follow one decision at a time, or **Run exploration** to see the complete search. The speed control changes the animation pace.

## Demo commands

At the `warehousebot>` prompt:

| Command | What it shows |
| --- | --- |
| `step` | One direction check, move, or backtrack, followed by the map |
| `run` | Full exploration trace, final map, and statistics |
| `run 20` | Explore for at most 20 decisions, then pause |
| `stack` | Active stack frames from top to bottom |
| `path` | Current route from the start to the robot |
| `stats` | Explored locations, backtracks, and maximum stack depth |
| `reset` | Restart with the current warehouse map |
| `load <file>` | Load another map from disk |
| `help` / `quit` | Show commands / exit |

For a presentation, try `stack`, then `step` several times. Point out that the top frame changes as the robot explores. Continue until it reaches a dead end and show that the frame is popped. Finally, run `reset` followed by `run` to see a complete route search.

## Map format

Maps are rectangular text files using:

- `#` for a shelf or wall
- `.` for an open aisle
- `S` for the robot's start
- `G` for the destination

There must be exactly one `S` and one `G`, and every row must have the same width. Coordinates displayed by the program are one-based `(row,column)` values.

## Complexity

For a map with `R` rows and `C` columns, each open location is entered at most once and at most four directions are checked from each location. Exploration takes **O(R × C)** time and the visited grid plus stack use **O(R × C)** space in the worst case. Stack push and pop are **O(1)**.
