# THE LAST TRAIN
**CS-1002: Programming Fundamentals (AI & DS) — Semester Project**  
**Team Members:** `i262563` & `i262552`

---

## 1. Overview
**THE LAST TRAIN** is a deterministic, procedural C++17 rescue simulation and building exploration engine. Set inside a 5-floor, 20-room facility (`F1-R1` through `F5-R4`), the simulation models resource-constrained movement, puzzle solving, item collection, vertical transit restoration, and rescue objectives—implemented without OOP classes or structs.

---

## 2. Repository Structure
```text
PF-Project-TheLastTrain-i262563-i262552/
├── include/               # Modular C++ header declarations (config.h, state.h, level.h, etc.)
├── src/core/              # Core simulation & console interface source files (*.cpp)
├── data/                  # Static map (building.txt), initial-state.txt, and deterministic input scripts
├── out/                   # Runtime outputs: savegame.txt and game_summary.txt
├── docs/                  # Architecture diagrams (Project_Diagram.png, Flowchart.png, ConsoleUI.png)
└── README.md              # Build, execution, and determinism verification guide
```

---

## 3. Build Instructions
Compile the project cleanly with zero warnings using `g++` (C++17 standard or newer) from the repository root directory:

### Linux / macOS
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train
```

### Windows (MinGW / PowerShell / CMD)
```bash
g++ -std=c++17 -Wall -Wextra -Iinclude src/core/*.cpp -o last_train.exe
```

---

## 4. Running the Simulation

### Interactive Mode
Ensure you execute the binary from the repository root so relative paths (`./data/...` and `./out/...`) resolve properly:
```bash
./last_train
```
*(On Windows, run `.\last_train.exe`)*

### Input & Output Files
* **`./data/building.txt`**: Read-only ASCII facility map and entity layout (never modified at runtime).
* **`./data/initial-state.txt`**: Starting metrics (`Energy = 100`, `Time = 50`, `Score = 0`, empty inventory, all objective flags `false`).
* **`./out/savegame.txt`**: Serialized session snapshot written when saving/pausing to resume later.
* **`./out/game_summary.txt`**: Final session audit log recording score breakdown (up to **520 points**), remaining resources, and completed objectives.

---

## 5. Verifying Deterministic Execution
Because the simulation uses zero random number generation and zero clock dependencies, feeding the exact same command sequence into the program produces byte-identical resource states and output logs every run.

1. Prepare or select a deterministic command file in `./data/` (e.g., `./data/test_win.txt`).
2. Execute Run 1 and back up the generated outputs:
   ```bash
   ./last_train < data/test_win.txt
   cp out/game_summary.txt out/summary_run1.txt
   cp out/savegame.txt out/save_run1.txt
   ```
3. Execute Run 2 with the exact same input file:
   ```bash
   ./last_train < data/test_win.txt
   ```
4. Compare both runs to confirm 100% identical state transitions and final metrics:
   ```bash
   diff -u out/summary_run1.txt out/game_summary.txt
   diff -u out/save_run1.txt out/savegame.txt
   ```
   *(No output from `diff` confirms exact determinism.)*