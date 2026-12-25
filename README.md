# Minesweeper

A graphical version of the classic Minesweeper game, written in C++ with [SFML 3](https://www.sfml-dev.org/).

The player faces a grid of hidden squares, some of which contain mines. Clicking a square reveals it: a mine ends the game, while a safe square shows how many mines are in the squares next to it. The player wins by revealing every safe square without clicking a mine, using flags to mark the squares they think are mines.

Semester project for Programming Fundamentals at FAST-NUCES.

## 🎮 Download & Play

Want to try the game?

<a href="https://under-mog.itch.io/minesweeper" target="_blank" rel="noopener noreferrer">
  <strong>🎮 Download and Play the Game on itch.io</strong>
</a>

Download the latest version, and run the executable to start playing.

Enjoy the game! 🚀


## Features

- Three difficulty levels
- The first click is always safe, and it opens up some space
- Empty areas open automatically
- Flags, with a mines-left counter
- Timer, plus win and lose messages
- Restart at any time

## Controls

| Input | Action |
|---|---|
| Left click | Reveal a square |
| Right click | Place or remove a flag |
| `1` / `2` / `3` | New game: Beginner / Intermediate / Expert |
| `R` | Restart with the same difficulty |
|`M/Esc`| Back to the main menu |

## Difficulty levels

| Level | Grid | Mines |
|---|---|---|
| Beginner | 9 x 9 | 10 |
| Intermediate | 16 x 16 | 40 |
| Expert | 16 x 30 | 99 |

## Requirements

- SFML 3.0
- A C++17 compiler (developed with Visual Studio 2022)
- A font file: the game looks for Arial at `C:/Windows/Fonts/arial.ttf`, then common macOS and Linux locations

## How to run (Visual Studio 2022)

1. Download SFML 3.0 for **Visual C++ 17 (2022), 64-bit** from the [SFML website](https://www.sfml-dev.org/download/) and extract it.
2. Create an empty C++ project and add `main.cpp`. Set the platform to **x64**.
3. Download the title.png and howto.png from the repo for better visuals. Put both next to the program's working directory, in Visual Studio that is the project folder, where the .vcxproj is, not the Debug folder. For release builds, copy them next to the .exe.
4. In the project properties:
   - **C/C++ > Language > C++ Language Standard:** ISO C++17 or newer
   - **C/C++ > General > Additional Include Directories:** the SFML `include` folder
   - **Linker > General > Additional Library Directories:** the SFML `lib` folder
   - **Linker > Input > Additional Dependencies:**
     - Debug: `sfml-graphics-d.lib; sfml-window-d.lib; sfml-system-d.lib`
     - Release: `sfml-graphics.lib; sfml-window.lib; sfml-system.lib`
5. Copy the matching SFML DLLs from the SFML `bin` folder next to the built `.exe`, using the `-d` versions for Debug.
6. Build and run.

If the game prints "Could not load a font", put a `.ttf` file next to the program and change `fontPaths[0]` in `main.cpp` to its name.

## How it works

The whole game is a single file, `main.cpp`, written with global arrays and functions (no classes).

**Board data.** Four 2D arrays, indexed `[row][col]`, hold the state of every square: `isMine`, `isRevealed`, `isFlagged` and `neighbourCount` (adjacent mines, 0 to 8). They are sized for the largest board, and smaller difficulties use the top-left part.

**Mine placement.** Mines are placed on the first click, never on the clicked square or its neighbours, so the first move is always safe. The neighbour counts are updated at the same time, by adding one to the squares around each new mine.

**Revealing squares.** Clicking an empty square (no adjacent mines) opens the squares around it. This is done with a loop that repeats until a full pass opens nothing new, so no recursion is used. Numbered squares stop the spread, which is why empty areas are bordered by numbers.

**Click handling.** A mouse position in pixels is converted to a grid cell by subtracting the grid offset and dividing by the square size. `isInsideBoard()` is checked before any array access.

**Structure.** The game logic (`startNewGame`, `placeMines`, `revealSquare`, `checkWin`, `handleLeftClick`, `handleRightClick`) does no drawing. Drawing is handled separately by `drawText`, `drawTopBar` and `drawBoard`, and `main` runs the window loop.

## Group members

| Name | Roll number |
|---|---|
| M.Awais Bakhtiar | L26-3127 |
| Ali Asif | L26-3104 |
| Abdul Munim | L26-3159 |

Programming Fundamentals, BSE-1C
