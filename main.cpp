// Minesweeper (SFML 3) - themed graphics edition
// Title screen, how-to-play screen, and three themed levels:
//   Beginner = Meadow, Intermediate = Ocean, Expert = Volcano.
// Game controls: left click = reveal, right click = flag, 1/2/3 = difficulty, R = restart,
//                click the smiley = restart, M or Esc = back to the main menu.
// Everything is drawn with SFML shapes, so no extra image files are needed for the game itself.

#include <SFML/Graphics.hpp>
#include <optional>            // pollEvent() returns std::optional in SFML 3
#include <string>
#include <cstdlib>             // rand, srand
#include <ctime>               // time, used to seed rand
#include <cmath>               // cos, sin, fmod
#include <cstdint>             // std::uint8_t
#include <algorithm>           // std::max, std::min
#include <iostream>

// ============================================================
// Constants and global variables
// ============================================================

// Largest board (Expert); the arrays are sized to this
const int Max_Rows = 16;
const int Max_Cols = 30;

// Size of the window on the title screen and the how-to screen
const unsigned int Window_W = 1540;
const unsigned int Window_H = 890;

// Game window layout. The window is resized to fit each difficulty level.
const int HeaderH = 100;    // space above the board: LED counters, smiley, status line
const int FooterH = 130;    // space below the board: scenery and help text
const int SideMargin = 90;  // space left and right of the board
const int MinGameW = 680;   // the Beginner window is never narrower than this

int level = 0;              // 0 = Beginner, 1 = Intermediate, 2 = Expert
int cellSize = 52;          // size of one square in pixels (depends on the level)
int boardW = 0;             // board size in pixels
int boardH = 0;
int boardX = 0;             // top-left pixel of the board
int boardY = 0;
int gameW = 0;              // size of the game window in pixels
int gameH = 0;

const char* levelNames[3] = { "BEGINNER  -  MEADOW", "INTERMEDIATE  -  OCEAN", "EXPERT  -  VOLCANO" };

// Animation clock (clouds, waves, smoke...) and mouse state shared by the drawing code
sf::Clock animClock;
float animT = 0.f;
sf::Vector2f mouseNow(0.f, 0.f);
int hoverRow = -1;
int hoverCol = -1;

// Game states
const int playing = 0;
const int won = 1;
const int lost = 2;

// Screens (which page of the program is showing)
const int screenMenu = 0;    // title screen
const int screenHowTo = 1;   // instructions
const int screenGame = 2;    // the actual game
int currentScreen = screenMenu;

// Background pictures for the title and how-to screens (loaded in main)
sf::Texture titleTexture;
sf::Texture howToTexture;
bool imagesLoaded = false;   // false -> the drawn fallback screens are used

// Board data, indexed [row][col]. Only the top-left rows x cols area is used.
bool isMine[Max_Rows][Max_Cols];         // square holds a mine
bool isRevealed[Max_Rows][Max_Cols];     // square is open
bool isFlagged[Max_Rows][Max_Cols];      // player placed a flag
int  neighbourCount[Max_Rows][Max_Cols]; // adjacent mines (0-8)

// Current difficulty
int rows = 9;
int cols = 9;
int totalMines = 10;

// Progress
int  gameState = playing;
bool firstClick = true;      // mines are placed on the first click
int  flagsPlaced = 0;
int  revealedCount = 0;      // open safe squares, used to detect a win
int  explodedRow = -1;       // clicked mine (drawn red), -1 if none
int  explodedCol = -1;

// Timer
sf::Clock timerClock;
bool timerRunning = false;   // true from the first click until the game ends
int  secondsElapsed = 0;

// Number colours, indexed by neighbour count
const sf::Color numberColors[9] = {
    sf::Color::Black,          // 0 unused
    sf::Color(0, 0, 255),      // 1 blue
    sf::Color(0, 128, 0),      // 2 green
    sf::Color(255, 0, 0),      // 3 red
    sf::Color(0, 0, 128),      // 4 dark blue
    sf::Color(128, 0, 0),      // 5 dark red
    sf::Color(0, 128, 128),    // 6 teal
    sf::Color::Black,          // 7 black
    sf::Color(100, 100, 100)   // 8 grey
};

// ============================================================
// Themes (colours for each level)
// ============================================================

struct Theme
{
    sf::Color skyTop, skyBottom;                  // background gradient
    sf::Color hidden, hiddenLight, hiddenDark;    // unopened tile and its bevel edges
    sf::Color revealed, revealedLine;             // opened tile
    sf::Color frame, frameLine;                   // border around the board
    sf::Color panel, panelLine;                   // header panel
};

Theme theme;

Theme makeTheme(int lv)
{
    Theme t;
    if (lv == 0)   // Meadow
    {
        t.skyTop = sf::Color(150, 214, 255);
        t.skyBottom = sf::Color(226, 247, 214);
        t.hidden = sf::Color(111, 191, 90);
        t.hiddenLight = sf::Color(166, 224, 142);
        t.hiddenDark = sf::Color(63, 138, 51);
        t.revealed = sf::Color(255, 248, 225);
        t.revealedLine = sf::Color(225, 214, 180);
        t.frame = sf::Color(74, 138, 60);
        t.frameLine = sf::Color(50, 100, 40);
        t.panel = sf::Color(247, 251, 245);
        t.panelLine = sf::Color(156, 211, 154);
    }
    else if (lv == 1)   // Ocean
    {
        t.skyTop = sf::Color(160, 222, 245);
        t.skyBottom = sf::Color(225, 245, 252);
        t.hidden = sf::Color(79, 179, 217);
        t.hiddenLight = sf::Color(154, 224, 245);
        t.hiddenDark = sf::Color(42, 127, 166);
        t.revealed = sf::Color(251, 241, 214);
        t.revealedLine = sf::Color(226, 210, 170);
        t.frame = sf::Color(43, 134, 173);
        t.frameLine = sf::Color(30, 100, 135);
        t.panel = sf::Color(244, 251, 254);
        t.panelLine = sf::Color(143, 203, 224);
    }
    else   // Volcano
    {
        t.skyTop = sf::Color(255, 205, 160);
        t.skyBottom = sf::Color(255, 241, 224);
        t.hidden = sf::Color(240, 136, 74);
        t.hiddenLight = sf::Color(255, 192, 154);
        t.hiddenDark = sf::Color(176, 85, 32);
        t.revealed = sf::Color(255, 244, 232);
        t.revealedLine = sf::Color(230, 205, 180);
        t.frame = sf::Color(191, 94, 38);
        t.frameLine = sf::Color(140, 64, 25);
        t.panel = sf::Color(255, 248, 240);
        t.panelLine = sf::Color(242, 185, 138);
    }
    return t;
}

// Works out the level, square size, window size and board position from rows/cols.
void setupLayout()
{
    if (cols <= 9)
    {
        level = 0;
    }
    else if (cols <= 16)
    {
        level = 1;
    }
    else
    {
        level = 2;
    }

    const int cellSizes[3] = { 52, 38, 36 };
    cellSize = cellSizes[level];

    boardW = cols * cellSize;
    boardH = rows * cellSize;
    gameW = std::max(boardW + 2 * SideMargin, MinGameW);
    gameH = HeaderH + boardH + FooterH;
    boardX = (gameW - boardW) / 2;
    boardY = HeaderH;

    theme = makeTheme(level);
}

// ============================================================
// Game logic
// ============================================================

// True if (row, col) is on the current board. Check before indexing the arrays.
bool isInsideBoard(int row, int col)
{
    return row >= 0 && row < rows && col >= 0 && col < cols;
}


// Resets the board and progress for a new game of the given size.
void startNewGame(int newRows, int newCols, int newMines)
{
    rows = newRows;
    cols = newCols;
    totalMines = newMines;

    // Clear the full arrays so nothing is left over from a larger board
    for (int r = 0; r < Max_Rows; r++)
    {
        for (int c = 0; c < Max_Cols; c++)
        {
            isMine[r][c] = false;
            isRevealed[r][c] = false;
            isFlagged[r][c] = false;
            neighbourCount[r][c] = 0;
        }
    }

    gameState = playing;
    firstClick = true;
    flagsPlaced = 0;
    revealedCount = 0;
    explodedRow = -1;
    explodedCol = -1;
    timerRunning = false;
    secondsElapsed = 0;

    setupLayout();
}


// Places mines at random, keeping the first-clicked square and its neighbours clear.
// Neighbour counts are updated as each mine is placed.
void placeMines(int safeRow, int safeCol)
{
    int placed = 0;

    while (placed < totalMines)
    {
        int r = rand() % rows;
        int c = rand() % cols;

        // Within one square of the first click
        bool nearFirstClick = (r >= safeRow - 1 && r <= safeRow + 1 &&
            c >= safeCol - 1 && c <= safeCol + 1);

        if (isMine[r][c] || nearFirstClick)
        {
            continue;
        }

        isMine[r][c] = true;
        placed++;

        // Add one to the count of every square around the new mine
        for (int dr = -1; dr <= 1; dr++)
        {
            for (int dc = -1; dc <= 1; dc++)
            {
                if (isInsideBoard(r + dr, c + dc))
                {
                    neighbourCount[r + dr][c + dc]++;
                }
            }
        }
    }
}


// Opens clicked square. If it has no adjacent mines, keeps opening the squares
// around it until no more can be opened.
void revealSquare(int row, int col)
{
    // Ignore squares that are off the board, open, flagged or mines
    if (!isInsideBoard(row, col) || isRevealed[row][col] || isFlagged[row][col] || isMine[row][col])
    {
        return;
    }

    // Squares opened by this click. Only these spread the reveal.
    bool openedNow[Max_Rows][Max_Cols] = { false };

    isRevealed[row][col] = true;
    openedNow[row][col] = true;
    revealedCount++;

    // A numbered square does not spread
    if (neighbourCount[row][col] != 0)
    {
        return;
    }

    // Repeat sweeps until one opens nothing new
    bool changed = true;
    while (changed)
    {
        changed = false;

        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                // Spread from empty squares opened by this click
                if (openedNow[r][c] && neighbourCount[r][c] == 0)
                {
                    for (int dr = -1; dr <= 1; dr++)
                    {
                        for (int dc = -1; dc <= 1; dc++)
                        {
                            int nr = r + dr;
                            int nc = c + dc;

                            // Open hidden, unflagged, non-mine neighbours
                            if (isInsideBoard(nr, nc) && !isRevealed[nr][nc] &&
                                !isFlagged[nr][nc] && !isMine[nr][nc])
                            {
                                isRevealed[nr][nc] = true;
                                openedNow[nr][nc] = true;
                                revealedCount++;
                                changed = true;
                            }
                        }
                    }
                }
            }
        }
    }
}

// Wins the game once every safe square is open.
void checkWin()
{
    if (revealedCount == rows * cols - totalMines)
    {
        gameState = won;
        timerRunning = false;

        // Flag the remaining mines
        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                if (isMine[r][c])
                {
                    isFlagged[r][c] = true;
                }
            }
        }
        flagsPlaced = totalMines;   // mines-left counter reads 0
    }
}

// Handles a left click on (row, col).
void handleLeftClick(int row, int col)
{
    // Ignore clicks once the game has ended
    if (gameState != playing)
    {
        return;
    }

    // Ignore open or flagged squares
    if (isRevealed[row][col] || isFlagged[row][col])
    {
        return;
    }

    // Place the mines on the first click so it is always safe, then start the timer
    if (firstClick)
    {
        placeMines(row, col);

        firstClick = false;

        timerRunning = true;
        timerClock.restart();
    }

    // Clicked a mine: game lost
    if (isMine[row][col])
    {
        gameState = lost;
        timerRunning = false;
        explodedRow = row;
        explodedCol = col;
        return;
    }

    // Safe square: open it (and the empty area around it)
    revealSquare(row, col);

    checkWin();
}

// Handles a right click on (row, col): toggles a flag on a hidden square.
void handleRightClick(int row, int col)
{
    if (gameState != playing)
    {
        return;
    }

    // Open squares cannot be flagged
    if (isRevealed[row][col])
    {
        return;
    }
    // Reverse placing
    isFlagged[row][col] = !isFlagged[row][col];

    // Keep the flag count in sync
    if (isFlagged[row][col])
    {
        flagsPlaced++;
    }
    else
    {
        flagsPlaced--;
    }
}

// ============================================================
// Basic drawing helpers
// ============================================================

// Draws text at (x, y): centred on that point if centered is true, otherwise top-left aligned.
void drawText(sf::RenderWindow& window, const sf::Font& font,
    const std::string& message, unsigned int size,
    sf::Color color, float x, float y, bool centered)
{
    sf::Text text(font, message, size);
    text.setFillColor(color);

    if (centered)
    {
        // Move the origin to the middle of the text
        sf::FloatRect bounds = text.getLocalBounds();
        text.setOrigin({ bounds.position.x + bounds.size.x / 2.f,
                        bounds.position.y + bounds.size.y / 2.f });
    }

    text.setPosition({ x, y });
    window.draw(text);
}

// ============================================================
// Title screen and How to Play screen
// ============================================================

// Colours used by the titles and buttons
const sf::Color GoldFill(255, 200, 40);
const sf::Color GoldOutline(80, 40, 10);

// Text with an optional outline and bold style (used for titles, buttons, labels).
void drawStyledText(sf::RenderWindow& window, const sf::Font& font,
    const std::string& message, unsigned int size,
    sf::Color fill, sf::Color outline, float thickness,
    float x, float y, bool centered, bool bold)
{
    sf::Text text(font, message, size);
    if (bold)
    {
        text.setStyle(sf::Text::Bold);
    }
    text.setFillColor(fill);
    text.setOutlineColor(outline);
    text.setOutlineThickness(thickness);

    if (centered)
    {
        sf::FloatRect bounds = text.getLocalBounds();
        text.setOrigin({ bounds.position.x + bounds.size.x / 2.f,
                        bounds.position.y + bounds.size.y / 2.f });
    }

    text.setPosition({ x, y });
    window.draw(text);
}

// Big gold title with a dark drop shadow.
void drawTitle(sf::RenderWindow& window, const sf::Font& font,
    const std::string& message, unsigned int size, float x, float y)
{
    sf::Color shadow(60, 30, 10);
    drawStyledText(window, font, message, size, shadow, shadow, 4.f, x + 4.f, y + 6.f, true, true);
    drawStyledText(window, font, message, size, GoldFill, GoldOutline, 4.f, x, y, true, true);
}

// Light grey tiled background, like the reference.
void drawBackground(sf::RenderWindow& window)
{
    window.clear(sf::Color(232, 236, 241));

    const float step = 75.f;
    sf::RectangleShape line;
    line.setFillColor(sf::Color(208, 214, 222));

    // Vertical lines
    line.setSize({ 2.f, (float)Window_H });
    for (float x = 0.f; x < (float)Window_W; x += step)
    {
        line.setPosition({ x, 0.f });
        window.draw(line);
    }

    // Horizontal lines
    line.setSize({ (float)Window_W, 2.f });
    for (float y = 0.f; y < (float)Window_H; y += step)
    {
        line.setPosition({ 0.f, y });
        window.draw(line);
    }
}

// Rounded-looking light panel with a grey border.
void drawPanel(sf::RenderWindow& window, sf::FloatRect area)
{
    sf::RectangleShape box(area.size);
    box.setPosition(area.position);
    box.setFillColor(sf::Color(238, 240, 243));
    box.setOutlineColor(sf::Color(185, 189, 196));
    box.setOutlineThickness(6.f);
    window.draw(box);
}

// A mine: circle with four spikes and a small white highlight, centred on (cx, cy).
void drawMine(sf::RenderWindow& window, float cx, float cy, float r, sf::Color color)
{
    sf::RectangleShape spike({ r * 2.7f, r * 0.35f });
    spike.setFillColor(color);
    spike.setOrigin({ r * 1.35f, r * 0.175f });
    spike.setPosition({ cx, cy });
    for (int i = 0; i < 4; i++)
    {
        spike.setRotation(sf::degrees(45.f * i));
        window.draw(spike);
    }

    sf::CircleShape body(r);
    body.setFillColor(color);
    body.setOrigin({ r, r });
    body.setPosition({ cx, cy });
    window.draw(body);

    sf::CircleShape shine(r * 0.25f);
    shine.setFillColor(sf::Color::White);
    shine.setOrigin({ r * 0.25f, r * 0.25f });
    shine.setPosition({ cx - r * 0.35f, cy - r * 0.35f });
    window.draw(shine);
}

// A red flag on a black pole, roughly s pixels tall, centred on (cx, cy).
void drawFlag(sf::RenderWindow& window, float cx, float cy, float s)
{
    sf::RectangleShape pole({ s * 0.1f, s * 0.9f });
    pole.setFillColor(sf::Color::Black);
    pole.setPosition({ cx - s * 0.05f, cy - s * 0.5f });
    window.draw(pole);

    sf::ConvexShape cloth;
    cloth.setPointCount(3);
    cloth.setPoint(0, { cx - s * 0.05f, cy - s * 0.5f });
    cloth.setPoint(1, { cx + s * 0.4f,  cy - s * 0.3f });
    cloth.setPoint(2, { cx - s * 0.05f, cy - s * 0.1f });
    cloth.setFillColor(sf::Color(220, 30, 30));
    window.draw(cloth);

    sf::RectangleShape base({ s * 0.7f, s * 0.12f });
    base.setFillColor(sf::Color::Black);
    base.setPosition({ cx - s * 0.35f, cy + s * 0.34f });
    window.draw(base);
}

// Red seven-segment style counter showing "000".
void drawLED(sf::RenderWindow& window, const sf::Font& font, float cx, float cy, float w, float h)
{
    sf::RectangleShape box({ w, h });
    box.setOrigin({ w / 2.f, h / 2.f });
    box.setPosition({ cx, cy });
    box.setFillColor(sf::Color(35, 0, 0));
    box.setOutlineColor(sf::Color(125, 129, 136));
    box.setOutlineThickness(4.f);
    window.draw(box);

    drawText(window, font, "000", (unsigned int)(h * 0.7f),
        sf::Color(230, 25, 25), cx, cy - h * 0.08f, true);
}

// Smiley with sunglasses on a grey tile.
void drawSmiley(sf::RenderWindow& window, float cx, float cy, float size)
{
    sf::RectangleShape tile({ size, size });
    tile.setOrigin({ size / 2.f, size / 2.f });
    tile.setPosition({ cx, cy });
    tile.setFillColor(sf::Color(190, 190, 190));
    tile.setOutlineColor(sf::Color(110, 110, 110));
    tile.setOutlineThickness(3.f);
    window.draw(tile);

    sf::CircleShape face(size * 0.36f);
    face.setOrigin({ size * 0.36f, size * 0.36f });
    face.setPosition({ cx, cy });
    face.setFillColor(sf::Color(255, 215, 40));
    face.setOutlineColor(sf::Color::Black);
    face.setOutlineThickness(2.f);
    window.draw(face);

    // Sunglasses
    sf::RectangleShape lens({ size * 0.22f, size * 0.14f });
    lens.setFillColor(sf::Color::Black);
    lens.setOrigin({ size * 0.11f, size * 0.07f });
    lens.setPosition({ cx - size * 0.15f, cy - size * 0.08f });
    window.draw(lens);
    lens.setPosition({ cx + size * 0.15f, cy - size * 0.08f });
    window.draw(lens);

    sf::RectangleShape bridge({ size * 0.1f, size * 0.04f });
    bridge.setFillColor(sf::Color::Black);
    bridge.setOrigin({ size * 0.05f, size * 0.02f });
    bridge.setPosition({ cx, cy - size * 0.12f });
    window.draw(bridge);

    // Mouth
    sf::RectangleShape mouth({ size * 0.3f, size * 0.05f });
    mouth.setFillColor(sf::Color::Black);
    mouth.setOrigin({ size * 0.15f, size * 0.025f });
    mouth.setPosition({ cx, cy + size * 0.17f });
    window.draw(mouth);
}

// Mines, flags, counters and the smiley around the edges of both screens.
// Positions come from the reference image (1344 x 756) scaled to the real window size.
void drawDecorations(sf::RenderWindow& window, const sf::Font& font, bool menu)
{
    float sx = Window_W / 1344.f;
    float sy = Window_H / 756.f;
    sf::Color grey(110, 110, 110);

    // Left side (same on both screens)
    drawMine(window, 170 * sx, 283 * sy, 22 * sx, sf::Color::Black);
    drawMine(window, 163 * sx, 580 * sy, 22 * sx, sf::Color::Black);
    drawMine(window, 180 * sx, 497 * sy, 12 * sx, grey);
    drawLED(window, font, 146 * sx, 365 * sy, 95 * sx, 52 * sx);
    drawSmiley(window, 108 * sx, 457 * sy, 66 * sx);
    drawFlag(window, 105 * sx, 548 * sy, 42 * sx);

    if (menu)
    {
        drawMine(window, 680 * sx, 272 * sy, 22 * sx, sf::Color::Black);
        drawMine(window, 690 * sx, 585 * sy, 22 * sx, sf::Color::Black);
        drawMine(window, 675 * sx, 357 * sy, 12 * sx, grey);
        drawMine(window, 683 * sx, 497 * sy, 12 * sx, grey);
        drawFlag(window, 740 * sx, 335 * sy, 62 * sx);
        drawFlag(window, 745 * sx, 530 * sy, 62 * sx);
        drawLED(window, font, 732 * sx, 425 * sy, 95 * sx, 52 * sx);
    }
    else
    {
        drawMine(window, 1182 * sx, 272 * sy, 22 * sx, sf::Color::Black);
        drawMine(window, 1176 * sx, 585 * sy, 22 * sx, sf::Color::Black);
        drawMine(window, 1162 * sx, 357 * sy, 12 * sx, grey);
        drawMine(window, 1162 * sx, 497 * sy, 12 * sx, grey);
        drawFlag(window, 1237 * sx, 335 * sy, 62 * sx);
        drawFlag(window, 1237 * sx, 530 * sy, 62 * sx);
        drawLED(window, font, 1197 * sx, 433 * sy, 95 * sx, 52 * sx);
    }
}

// The 4x4 sample board (1 . . 2 / . F X . / . M ? . / 3 . . 4).
// '.' blank, 'F' flag, 'M' mine, 'X' clicked mine (red), 'Q' question mark, digits are numbers.
void drawPreviewBoard(sf::RenderWindow& window, const sf::Font& font, float x, float y, float size)
{
    sf::RectangleShape frame({ size, size });
    frame.setPosition({ x, y });
    frame.setFillColor(sf::Color(205, 208, 214));
    frame.setOutlineColor(sf::Color(170, 174, 180));
    frame.setOutlineThickness(6.f);
    window.draw(frame);

    const char* layout[4] = { "1..2", ".FX.", ".MQ.", "3..4" };
    float pad = size * 0.05f;
    float cell = (size - 2.f * pad) / 4.f;

    for (int r = 0; r < 4; r++)
    {
        for (int c = 0; c < 4; c++)
        {
            char ch = layout[r][c];
            float x0 = x + pad + c * cell;
            float y0 = y + pad + r * cell;

            bool exploded = (ch == 'X');
            bool open = (ch == 'Q');

            sf::RectangleShape tile({ cell - 4.f, cell - 4.f });
            tile.setPosition({ x0 + 2.f, y0 + 2.f });
            if (exploded)
            {
                tile.setFillColor(sf::Color(230, 20, 20));
            }
            else if (open)
            {
                tile.setFillColor(sf::Color(236, 236, 236));
            }
            else
            {
                tile.setFillColor(sf::Color(192, 192, 192));
            }
            window.draw(tile);

            // Raised edge on hidden-looking tiles
            if (!exploded && !open)
            {
                sf::RectangleShape light({ cell - 4.f, 3.f });
                light.setFillColor(sf::Color(248, 248, 248));
                light.setPosition({ x0 + 2.f, y0 + 2.f });
                window.draw(light);

                sf::RectangleShape dark({ cell - 4.f, 3.f });
                dark.setFillColor(sf::Color(120, 120, 120));
                dark.setPosition({ x0 + 2.f, y0 + cell - 5.f });
                window.draw(dark);
            }

            float mx = x0 + cell / 2.f;
            float my = y0 + cell / 2.f;

            if (ch == 'X' || ch == 'M')
            {
                drawMine(window, mx, my, cell * 0.2f, sf::Color::Black);
            }
            else if (ch == 'F')
            {
                drawFlag(window, mx, my, cell * 0.6f);
            }
            else if (ch == 'Q')
            {
                drawStyledText(window, font, "?", (unsigned int)(cell * 0.6f),
                    sf::Color::Black, sf::Color::Black, 0.f, mx, my, true, true);
            }
            else if (ch >= '1' && ch <= '8')
            {
                int n = ch - '0';
                drawStyledText(window, font, std::to_string(n), (unsigned int)(cell * 0.6f),
                    numberColors[n], numberColors[n], 0.f, mx, my, true, true);
            }
        }
    }
}

// Converts a rectangle given in reference-image pixels (1344 x 756) to window pixels.
sf::FloatRect refRect(float x1, float y1, float x2, float y2)
{
    float sx = Window_W / 1344.f;
    float sy = Window_H / 756.f;
    return sf::FloatRect({ x1 * sx, y1 * sy }, { (x2 - x1) * sx, (y2 - y1) * sy });
}

// Button areas, measured on the pictures. They are used for clicking and hovering.
// index: 0 = Start Game, 1 = How To Play, 2 = Quit
sf::FloatRect menuButtonRect(int index)
{
    float tops[3] = { 275.f, 388.f, 500.f };
    return refRect(838.f, tops[index], 1186.f, tops[index] + 92.f);
}

// Back button on the how-to picture
sf::FloatRect backButtonRect()
{
    return refRect(565.f, 648.f, 778.f, 720.f);
}

// A raised grey button with gold text. arrow: 1 = green arrow pointing right, -1 = left, 0 = none.
void drawButton(sf::RenderWindow& window, const sf::Font& font, sf::FloatRect area,
    const std::string& label, bool hovered, int arrow)
{
    sf::RectangleShape box(area.size);
    box.setPosition(area.position);
    box.setFillColor(hovered ? sf::Color(222, 226, 232) : sf::Color(192, 196, 202));
    box.setOutlineColor(sf::Color(95, 100, 108));
    box.setOutlineThickness(3.f);
    window.draw(box);

    // Light top edge and dark bottom edge give the raised look
    sf::RectangleShape edge({ area.size.x, 4.f });
    edge.setFillColor(sf::Color(250, 250, 250));
    edge.setPosition(area.position);
    window.draw(edge);
    edge.setFillColor(sf::Color(130, 135, 142));
    edge.setPosition({ area.position.x, area.position.y + area.size.y - 4.f });
    window.draw(edge);

    float cx = area.position.x + area.size.x / 2.f;
    float cy = area.position.y + area.size.y / 2.f;

    if (arrow != 0)
    {
        float s = area.size.y * 0.16f;
        float ax = area.position.x + area.size.x * (arrow > 0 ? 0.09f : 0.12f);

        sf::ConvexShape tri;
        tri.setPointCount(3);
        if (arrow > 0)
        {
            tri.setPoint(0, { ax, cy - s });
            tri.setPoint(1, { ax + s * 1.6f, cy });
            tri.setPoint(2, { ax, cy + s });
        }
        else
        {
            tri.setPoint(0, { ax + s * 1.6f, cy - s });
            tri.setPoint(1, { ax, cy });
            tri.setPoint(2, { ax + s * 1.6f, cy + s });
        }
        tri.setFillColor(sf::Color(40, 170, 60));
        tri.setOutlineColor(sf::Color(10, 80, 20));
        tri.setOutlineThickness(2.f);
        window.draw(tri);

        cx += area.size.x * 0.05f;   // nudge the label to make room for the arrow
    }

    drawStyledText(window, font, label, (unsigned int)(area.size.y * 0.4f),
        GoldFill, GoldOutline, 2.5f, cx, cy - 2.f, true, true);
}

// Draws a picture stretched over the whole window.
void drawPictureBackground(sf::RenderWindow& window, const sf::Texture& texture)
{
    sf::Sprite sprite(texture);
    sprite.setScale({ Window_W / (float)texture.getSize().x,
                      Window_H / (float)texture.getSize().y });
    window.draw(sprite);
}

// The buttons are part of the picture, so hovering is shown with a soft glow on top.
void drawHoverGlow(sf::RenderWindow& window, sf::FloatRect area, sf::Vector2f mouse)
{
    if (!area.contains(mouse))
    {
        return;
    }
    sf::RectangleShape glow(area.size);
    glow.setPosition(area.position);
    glow.setFillColor(sf::Color(255, 255, 255, 70));
    glow.setOutlineColor(sf::Color(255, 200, 40));
    glow.setOutlineThickness(3.f);
    window.draw(glow);
}

// Title screen (drawn version, used only if the pictures are missing)
void drawMenuScreen(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f mouse)
{
    const float W = (float)Window_W;
    const float H = (float)Window_H;

    drawBackground(window);
    drawDecorations(window, font, true);

    drawTitle(window, font, "MINESWEEPER", (unsigned int)(H * 0.11f), W / 2.f, H * 0.13f);

    // Subtitle with a thin rule on each side
    drawStyledText(window, font, "SEMESTER PROJECT", (unsigned int)(H * 0.042f),
        GoldFill, GoldOutline, 2.5f, W / 2.f, H * 0.235f, true, true);
    sf::RectangleShape rule({ W * 0.09f, 2.f });
    rule.setFillColor(sf::Color(160, 165, 172));
    rule.setPosition({ W * 0.265f, H * 0.235f });
    window.draw(rule);
    rule.setPosition({ W * 0.645f, H * 0.235f });
    window.draw(rule);

    // Sample board on the left
    drawPreviewBoard(window, font, W * 0.168f, H * 0.307f, W * 0.3f);

    // Button panel on the right
    drawPanel(window, sf::FloatRect({ W * 0.595f, H * 0.307f }, { W * 0.314f, H * 0.533f }));

    drawButton(window, font, menuButtonRect(0), "START GAME", menuButtonRect(0).contains(mouse), 1);
    drawButton(window, font, menuButtonRect(1), "HOW TO PLAY", menuButtonRect(1).contains(mouse), 0);
    drawButton(window, font, menuButtonRect(2), "QUIT", menuButtonRect(2).contains(mouse), 0);
}

// Small icons for the instruction rows (cy is the vertical centre of the row)
void drawMouseIcon(sf::RenderWindow& window, float cx, float cy, bool leftButton)
{
    sf::RectangleShape body({ 22.f, 32.f });
    body.setOrigin({ 11.f, 16.f });
    body.setPosition({ cx, cy });
    body.setFillColor(sf::Color::White);
    body.setOutlineColor(sf::Color(90, 90, 90));
    body.setOutlineThickness(2.f);
    window.draw(body);

    sf::RectangleShape button({ 10.f, 14.f });
    button.setFillColor(leftButton ? sf::Color(60, 120, 230) : sf::Color(225, 55, 55));
    button.setPosition({ leftButton ? cx - 10.f : cx, cy - 15.f });
    window.draw(button);
}

void drawKeycap(sf::RenderWindow& window, const sf::Font& font, const std::string& label,
    float x, float cy, float w)
{
    float h = 34.f;
    sf::RectangleShape key({ w, h });
    key.setPosition({ x, cy - h / 2.f });
    key.setFillColor(sf::Color(248, 248, 248));
    key.setOutlineColor(sf::Color(120, 124, 130));
    key.setOutlineThickness(2.f);
    window.draw(key);

    drawStyledText(window, font, label, 18, sf::Color(40, 40, 40), sf::Color(40, 40, 40), 0.f,
        x + w / 2.f, cy - 2.f, true, false);
}

void drawStar(sf::RenderWindow& window, float cx, float cy, float r)
{
    sf::ConvexShape star;
    star.setPointCount(10);
    for (int i = 0; i < 10; i++)
    {
        float angle = (-90.f + i * 36.f) * 3.14159265f / 180.f;
        float radius = (i % 2 == 0) ? r : r * 0.45f;
        star.setPoint(i, { cx + radius * std::cos(angle), cy + radius * std::sin(angle) });
    }
    star.setFillColor(GoldFill);
    star.setOutlineColor(sf::Color(150, 100, 0));
    star.setOutlineThickness(1.5f);
    window.draw(star);
}

// How to Play screen
void drawHowToScreen(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f mouse)
{
    const float W = (float)Window_W;
    const float H = (float)Window_H;

    drawBackground(window);
    drawDecorations(window, font, false);

    drawTitle(window, font, "HOW TO PLAY", (unsigned int)(H * 0.11f), W / 2.f, H * 0.135f);
    drawStyledText(window, font, "MINESWEEPER INSTRUCTIONS", (unsigned int)(H * 0.042f),
        GoldFill, GoldOutline, 2.5f, W / 2.f, H * 0.235f, true, true);

    // Instruction panel
    sf::FloatRect panel({ W * 0.167f, H * 0.31f }, { W * 0.666f, H * 0.51f });
    drawPanel(window, panel);

    float left = panel.position.x + W * 0.03f;
    float top = panel.position.y;
    sf::Color ink(30, 30, 30);

    drawStyledText(window, font, "Goal: Reveal every safe square without clicking a mine.", 28,
        ink, ink, 0.6f, left, top + H * 0.03f, false, true);

    // One row per instruction: icon on the left, text on the right
    const unsigned int rowText = 25;
    float textX = left + 135.f;
    float rowH = H * 0.056f;
    float firstY = top + H * 0.115f;

    const char* lines[7] = {
        "Left click: reveal a square",
        "Right click: place or remove a flag",
        "Numbers: how many mines touch that square",
        "Your first click is always safe.",
        "R: restart",
        "1 / 2 / 3: change difficulty",
        "M or Esc: back to the main menu"
    };

    for (int i = 0; i < 7; i++)
    {
        float y = firstY + i * rowH;
        float cy = y + rowText * 0.65f;     // vertical centre of this row's text
        float ix = left + 16.f;             // icon column

        drawText(window, font, lines[i], rowText, ink, textX, y, false);

        if (i == 0)
        {
            drawMouseIcon(window, ix, cy, true);
        }
        else if (i == 1)
        {
            drawMouseIcon(window, ix, cy, false);
        }
        else if (i == 2)
        {
            drawStyledText(window, font, "1", 17, numberColors[1], numberColors[1], 0.f, ix + 4.f, cy - 9.f, true, true);
            drawStyledText(window, font, "2", 17, numberColors[2], numberColors[2], 0.f, ix - 8.f, cy + 7.f, true, true);
            drawStyledText(window, font, "3", 17, numberColors[3], numberColors[3], 0.f, ix + 4.f, cy + 7.f, true, true);
        }
        else if (i == 3)
        {
            drawStar(window, ix, cy, 14.f);
        }
        else if (i == 4)
        {
            drawKeycap(window, font, "R", left, cy, 40.f);
        }
        else if (i == 5)
        {
            drawKeycap(window, font, "1/2/3", left, cy, 84.f);
        }
        else if (i == 6)
        {
            drawKeycap(window, font, "M", left, cy, 40.f);
            drawKeycap(window, font, "Esc", left + 48.f, cy, 62.f);
        }
    }

    // Sample board on the right side of the panel
    float boardSize = W * 0.15f;
    drawPreviewBoard(window, font,
        panel.position.x + panel.size.x - W * 0.03f - boardSize,
        panel.position.y + H * 0.14f, boardSize);

    drawButton(window, font, backButtonRect(), "BACK", backButtonRect().contains(mouse), -1);
}

// ============================================================
// Game screen graphics (themed scenery, tiles, header)
// ============================================================

const float Pi = 3.14159265f;

// Colour helpers

sf::Color lerpColor(sf::Color a, sf::Color b, float t)
{
    return sf::Color((std::uint8_t)(a.r + (b.r - a.r) * t),
        (std::uint8_t)(a.g + (b.g - a.g) * t),
        (std::uint8_t)(a.b + (b.b - a.b) * t));
}

sf::Color brighten(sf::Color c, int amount)
{
    return sf::Color((std::uint8_t)std::min(255, c.r + amount),
        (std::uint8_t)std::min(255, c.g + amount),
        (std::uint8_t)std::min(255, c.b + amount));
}

// Shape helpers

void fillRect(sf::RenderWindow& window, float x, float y, float w, float h, sf::Color color)
{
    sf::RectangleShape shape({ w, h });
    shape.setPosition({ x, y });
    shape.setFillColor(color);
    window.draw(shape);
}

void fillCircle(sf::RenderWindow& window, float cx, float cy, float r, sf::Color color)
{
    sf::CircleShape shape(r, r > 40.f ? 80 : 36);
    shape.setOrigin({ r, r });
    shape.setPosition({ cx, cy });
    shape.setFillColor(color);
    window.draw(shape);
}

// Ellipse made from a stretched circle
void fillEllipse(sf::RenderWindow& window, float cx, float cy, float rx, float ry, sf::Color color)
{
    sf::CircleShape shape(1.f, 72);
    shape.setOrigin({ 1.f, 1.f });
    shape.setScale({ rx, ry });
    shape.setPosition({ cx, cy });
    shape.setFillColor(color);
    window.draw(shape);
}

void fillTriangle(sf::RenderWindow& window, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Color color)
{
    sf::ConvexShape shape(3);
    shape.setPoint(0, a);
    shape.setPoint(1, b);
    shape.setPoint(2, c);
    shape.setFillColor(color);
    window.draw(shape);
}

void fillQuad(sf::RenderWindow& window, sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, sf::Vector2f d, sf::Color color)
{
    sf::ConvexShape shape(4);
    shape.setPoint(0, a);
    shape.setPoint(1, b);
    shape.setPoint(2, c);
    shape.setPoint(3, d);
    shape.setFillColor(color);
    window.draw(shape);
}

// Vertical colour gradient made of thin bands
void drawGradient(sf::RenderWindow& window, float w, float h, sf::Color top, sf::Color bottom)
{
    const int bands = 48;
    float bandH = h / bands;
    for (int i = 0; i < bands; i++)
    {
        fillRect(window, 0.f, i * bandH, w, bandH + 1.f,
            lerpColor(top, bottom, (float)i / (bands - 1)));
    }
}

// A thin red (or any colour) X, used for wrong flags and the dead smiley
void drawCross(sf::RenderWindow& window, float cx, float cy, float size, float thick, sf::Color color)
{
    sf::RectangleShape bar({ size, thick });
    bar.setOrigin({ size / 2.f, thick / 2.f });
    bar.setPosition({ cx, cy });
    bar.setFillColor(color);
    bar.setRotation(sf::degrees(45.f));
    window.draw(bar);
    bar.setRotation(sf::degrees(-45.f));
    window.draw(bar);
}

// Dots along an arc (used for smiles and frowns)
void drawArcDots(sf::RenderWindow& window, float cx, float cy, float radius,
    float startDeg, float endDeg, float dotR, sf::Color color)
{
    const int steps = 12;
    for (int i = 0; i <= steps; i++)
    {
        float a = (startDeg + (endDeg - startDeg) * i / steps) * Pi / 180.f;
        fillCircle(window, cx + radius * std::cos(a), cy + radius * std::sin(a), dotR, color);
    }
}

// Scenery pieces

// Sun with a soft glow and slowly turning rays
void drawSun(sf::RenderWindow& window, float cx, float cy, float r, sf::Color core, sf::Color rayColor)
{
    sf::RectangleShape beam({ r * 0.7f, r * 0.12f });
    beam.setFillColor(rayColor);
    beam.setOrigin({ -r * 1.3f, r * 0.06f });
    beam.setPosition({ cx, cy });
    for (int i = 0; i < 12; i++)
    {
        beam.setRotation(sf::degrees(i * 30.f + animT * 6.f));
        window.draw(beam);
    }
    fillCircle(window, cx, cy, r * 1.2f, sf::Color(core.r, core.g, core.b, 60));
    fillCircle(window, cx, cy, r, core);
}

void drawCloud(sf::RenderWindow& window, float cx, float cy, float s, sf::Color color)
{
    fillEllipse(window, cx, cy, 46.f * s, 16.f * s, color);
    fillCircle(window, cx - 16.f * s, cy - 9.f * s, 17.f * s, color);
    fillCircle(window, cx + 10.f * s, cy - 15.f * s, 22.f * s, color);
    fillCircle(window, cx + 30.f * s, cy - 4.f * s, 14.f * s, color);
}

// Three clouds drifting slowly to the right
void drawClouds(sf::RenderWindow& window, sf::Color color)
{
    float span = (float)gameW + 240.f;
    drawCloud(window, std::fmod(animT * 14.f, span) - 120.f, 62.f, 1.0f, color);
    drawCloud(window, std::fmod(animT * 9.f + 420.f, span) - 120.f, 100.f, 0.8f, color);
    drawCloud(window, std::fmod(animT * 19.f + 800.f, span) - 120.f, 34.f, 0.6f, color);
}

void drawTree(sf::RenderWindow& window, float x, float baseY, float s)
{
    fillRect(window, x - 5.f * s, baseY - 40.f * s, 10.f * s, 40.f * s, sf::Color(120, 80, 50));
    fillCircle(window, x, baseY - 58.f * s, 26.f * s, sf::Color(70, 160, 70));
    fillCircle(window, x - 16.f * s, baseY - 46.f * s, 18.f * s, sf::Color(85, 175, 80));
    fillCircle(window, x + 16.f * s, baseY - 46.f * s, 18.f * s, sf::Color(85, 175, 80));
}

void drawFlower(sf::RenderWindow& window, float x, float y, sf::Color petal, float sway)
{
    fillRect(window, x - 1.f, y, 2.f, 16.f, sf::Color(70, 150, 60));
    float hx = x + sway;
    for (int k = 0; k < 5; k++)
    {
        float a = k * 72.f * Pi / 180.f;
        fillCircle(window, hx + 4.5f * std::cos(a), y + 4.5f * std::sin(a), 3.6f, petal);
    }
    fillCircle(window, hx, y, 3.f, sf::Color(255, 214, 60));
}

// Level 1: sunny meadow with hills, trees and flowers
void drawMeadowScene(sf::RenderWindow& window)
{
    float W = (float)gameW;
    float H = (float)gameH;

    drawGradient(window, W, H, theme.skyTop, theme.skyBottom);
    drawSun(window, 70.f, 62.f, 26.f, sf::Color(255, 214, 60), sf::Color(255, 226, 120, 200));
    drawClouds(window, sf::Color(255, 255, 255, 235));

    // Back hills
    fillEllipse(window, W * 0.22f, H + 10.f, W * 0.34f, 170.f, sf::Color(160, 220, 130));
    fillEllipse(window, W * 0.78f, H + 20.f, W * 0.36f, 160.f, sf::Color(150, 214, 122));

    // Trees in the side margins
    float treeX = boardX / 2.f;
    drawTree(window, treeX, H - 75.f, 1.0f);
    drawTree(window, W - treeX, H - 70.f, 0.9f);

    // Front hills
    fillEllipse(window, W * 0.5f, H + 55.f, W * 0.75f, 120.f, sf::Color(105, 185, 85));
    fillEllipse(window, W * 0.1f, H + 60.f, W * 0.3f, 100.f, sf::Color(120, 196, 96));
    fillEllipse(window, W * 0.92f, H + 60.f, W * 0.3f, 100.f, sf::Color(120, 196, 96));

    // Flowers along the bottom, gently swaying
    const sf::Color petals[5] = { sf::Color(255, 143, 177), sf::Color(255, 214, 60),
        sf::Color(255, 255, 255), sf::Color(255, 159, 67), sf::Color(190, 130, 230) };
    int i = 0;
    for (float x = 24.f; x < W; x += 46.f)
    {
        float y = H - 34.f + (i % 3) * 7.f;
        drawFlower(window, x, y, petals[i % 5], std::sin(animT * 1.5f + i) * 1.5f);
        i++;
    }
}

// One layer of rolling waves
void drawWaveLayer(sf::RenderWindow& window, float topY, float speed, sf::Color color)
{
    float W = (float)gameW;
    float H = (float)gameH;
    float step = 40.f;
    float shift = std::fmod(animT * speed, step);

    fillRect(window, 0.f, topY, W, H - topY + 2.f, color);
    for (float x = -step; x < W + step; x += step)
    {
        float px = x + shift;
        float bob = std::sin(animT * 1.6f + px * 0.05f) * 3.f;
        fillCircle(window, px, topY + bob, 20.f, color);
    }
}

void drawGull(sf::RenderWindow& window, float x, float y)
{
    sf::Color color(70, 80, 90);
    sf::RectangleShape wing({ 16.f, 2.5f });
    wing.setFillColor(color);

    wing.setOrigin({ 16.f, 1.25f });
    wing.setPosition({ x, y });
    wing.setRotation(sf::degrees(20.f));
    window.draw(wing);

    wing.setOrigin({ 0.f, 1.25f });
    wing.setRotation(sf::degrees(-20.f));
    window.draw(wing);
}

void drawFish(sf::RenderWindow& window, float x, float y, float s, sf::Color color, bool facingRight)
{
    float d = facingRight ? 1.f : -1.f;
    fillEllipse(window, x, y, 12.f * s, 6.5f * s, color);
    fillTriangle(window, { x - d * 10.f * s, y }, { x - d * 20.f * s, y - 7.f * s },
        { x - d * 20.f * s, y + 7.f * s }, color);
    fillCircle(window, x + d * 6.f * s, y - 1.5f * s, 1.6f * s, sf::Color(30, 30, 30));
}

// Level 2: sunny sea with waves, a sailing boat, fish and bubbles
void drawOceanScene(sf::RenderWindow& window)
{
    float W = (float)gameW;
    float H = (float)gameH;

    drawGradient(window, W, H, theme.skyTop, theme.skyBottom);
    drawSun(window, 70.f, 62.f, 26.f, sf::Color(255, 220, 90), sf::Color(255, 232, 140, 200));
    drawClouds(window, sf::Color(255, 255, 255, 235));

    // Seagulls
    float span = W + 120.f;
    drawGull(window, std::fmod(animT * 26.f, span) - 60.f, 50.f + std::sin(animT * 2.f) * 5.f);
    drawGull(window, std::fmod(animT * 20.f + 300.f, span) - 60.f, 88.f + std::sin(animT * 1.7f) * 5.f);

    // Back wave, then the sailing boat in front of it
    drawWaveLayer(window, H - 78.f, 14.f, sf::Color(156, 222, 242));

    float bx = std::fmod(animT * 16.f, W + 200.f) - 100.f;
    float by = H - 80.f + std::sin(animT * 1.8f) * 2.5f;
    fillQuad(window, { bx - 28.f, by - 12.f }, { bx + 28.f, by - 12.f }, { bx + 20.f, by }, { bx - 20.f, by },
        sf::Color(192, 57, 43));
    fillRect(window, bx - 1.f, by - 52.f, 2.f, 40.f, sf::Color(90, 70, 55));
    fillTriangle(window, { bx + 2.f, by - 52.f }, { bx + 2.f, by - 16.f }, { bx + 26.f, by - 16.f },
        sf::Color(255, 255, 255));
    fillTriangle(window, { bx - 2.f, by - 44.f }, { bx - 2.f, by - 16.f }, { bx - 18.f, by - 16.f },
        sf::Color(255, 230, 120));

    // Middle and front waves
    drawWaveLayer(window, H - 56.f, -18.f, sf::Color(110, 200, 232));
    drawWaveLayer(window, H - 34.f, 24.f, sf::Color(64, 170, 218));

    // Fish swimming in the front water
    float fx1 = W - std::fmod(animT * 34.f, W + 120.f) + 40.f;
    drawFish(window, fx1, H - 22.f, 1.0f, sf::Color(255, 159, 67), false);
    float fx2 = std::fmod(animT * 22.f + 200.f, W + 120.f) - 60.f;
    drawFish(window, fx2, H - 10.f, 0.7f, sf::Color(255, 214, 60), true);

    // Bubbles rising from the water
    for (int k = 0; k < 8; k++)
    {
        float t = std::fmod(animT * 0.25f + k * 0.13f, 1.f);
        float x = W * (0.08f + 0.12f * k) + std::sin(animT + k) * 5.f;
        float y = H - 6.f - t * 60.f;
        sf::CircleShape bubble(2.5f + (k % 3));
        bubble.setOrigin({ bubble.getRadius(), bubble.getRadius() });
        bubble.setPosition({ x, y });
        bubble.setFillColor(sf::Color(255, 255, 255, 40));
        bubble.setOutlineColor(sf::Color(255, 255, 255, (std::uint8_t)(220 * (1.f - t))));
        bubble.setOutlineThickness(1.2f);
        window.draw(bubble);
    }
}

// A volcano with a glowing crater, a lava stream, drifting smoke and rising embers.
// dir = -1 makes the smoke drift left, +1 right.
void drawVolcano(sf::RenderWindow& window, float cx, float baseY, float h, float dir)
{
    float halfBase = h * 0.95f;
    float topHalf = h * 0.17f;
    float peakY = baseY - h;

    fillQuad(window, { cx - halfBase, baseY }, { cx - topHalf, peakY }, { cx + topHalf, peakY },
        { cx + halfBase, baseY }, sf::Color(140, 84, 62));
    fillQuad(window, { cx + topHalf * 0.2f, peakY }, { cx + topHalf, peakY }, { cx + halfBase, baseY },
        { cx + halfBase * 0.3f, baseY }, sf::Color(120, 70, 52));

    // Crater and lava
    fillEllipse(window, cx, peakY, topHalf * 1.05f, h * 0.05f, sf::Color(255, 90, 54));
    fillQuad(window, { cx - 6.f, peakY }, { cx + 6.f, peakY }, { cx + 12.f, peakY + h * 0.55f },
        { cx - 4.f, peakY + h * 0.65f }, sf::Color(255, 122, 61));

    // Smoke
    for (int k = 0; k < 5; k++)
    {
        float t = std::fmod(animT * 0.35f + k * 0.2f, 1.f);
        float px = cx + dir * t * h * 0.35f + std::sin(animT + k) * 6.f;
        float py = peakY - t * h * 0.9f;
        float pr = h * (0.07f + 0.12f * t);
        fillCircle(window, px, py, pr, sf::Color(110, 100, 100, (std::uint8_t)(170 * (1.f - t))));
    }

    // Embers
    for (int k = 0; k < 6; k++)
    {
        float t = std::fmod(animT * 0.6f + k * 0.17f, 1.f);
        float px = cx + std::sin(k * 2.3f + animT) * topHalf * 1.5f + dir * t * h * 0.2f;
        float py = peakY - t * h * 0.8f;
        fillCircle(window, px, py, 2.5f, sf::Color(255, 160, 60, (std::uint8_t)(255 * (1.f - t))));
    }
}

// Level 3: sunset volcano country
void drawVolcanoScene(sf::RenderWindow& window)
{
    float W = (float)gameW;
    float H = (float)gameH;

    drawGradient(window, W, H, theme.skyTop, theme.skyBottom);
    drawSun(window, W - 70.f, 62.f, 26.f, sf::Color(255, 190, 70), sf::Color(255, 205, 110, 200));
    drawClouds(window, sf::Color(255, 238, 220, 225));

    // Back mountains
    const float peakPos[5] = { 0.12f, 0.32f, 0.52f, 0.74f, 0.92f };
    const float peakH[5] = { 150.f, 120.f, 170.f, 125.f, 155.f };
    for (int i = 0; i < 5; i++)
    {
        float cx = W * peakPos[i];
        fillTriangle(window, { cx - peakH[i] * 1.1f, H }, { cx + peakH[i] * 1.1f, H },
            { cx, H - peakH[i] }, sf::Color(240, 185, 145));
    }

    // The two volcanoes at the edges, so they stay visible beside the board
    drawVolcano(window, 60.f, H, 160.f, -1.f);
    drawVolcano(window, W - 60.f, H, 130.f, 1.f);

    // Dark rocky ridge in front
    int n = 0;
    for (float x = 0.f; x < W + 100.f; x += 100.f)
    {
        float ridgeH = 40.f + (n % 3) * 12.f;
        fillTriangle(window, { x - 70.f, H }, { x + 70.f, H }, { x, H - ridgeH }, sf::Color(122, 74, 56));
        n++;
    }
}

void drawGameScene(sf::RenderWindow& window)
{
    if (level == 0)
    {
        drawMeadowScene(window);
    }
    else if (level == 1)
    {
        drawOceanScene(window);
    }
    else
    {
        drawVolcanoScene(window);
    }
}

// Header: LED counters and the smiley

// Clickable area of the smiley button
sf::FloatRect smileyRect()
{
    float cx = boardX + boardW / 2.f;
    return sf::FloatRect({ cx - 23.f, 42.f - 23.f }, { 46.f, 46.f });
}

// Text for a 3-digit LED display (negative numbers show a minus sign)
std::string ledText(int value)
{
    bool negative = value < 0;
    if (negative)
    {
        value = -value;
        if (value > 99)
        {
            value = 99;
        }
    }
    if (value > 999)
    {
        value = 999;
    }

    std::string s = std::to_string(value);
    size_t digits = negative ? 2 : 3;
    while (s.size() < digits)
    {
        s = "0" + s;
    }
    if (negative)
    {
        s = "-" + s;
    }
    return s;
}

// Red LED counter with dim "888" ghost digits behind the value
void drawLedValue(sf::RenderWindow& window, const sf::Font& font, const std::string& value,
    float x, float y, float w, float h)
{
    sf::RectangleShape box({ w, h });
    box.setPosition({ x, y });
    box.setFillColor(sf::Color(28, 0, 0));
    box.setOutlineColor(sf::Color(120, 124, 132));
    box.setOutlineThickness(3.f);
    window.draw(box);

    unsigned int size = (unsigned int)(h * 0.78f);
    float cx = x + w / 2.f;
    float cy = y + h / 2.f - 2.f;
    drawStyledText(window, font, "888", size, sf::Color(80, 10, 10), sf::Color(80, 10, 10), 0.f, cx, cy, true, true);
    drawStyledText(window, font, value, size, sf::Color(255, 70, 50), sf::Color(255, 70, 50), 0.f, cx, cy, true, true);
}

// Smiley button. state: playing = smile, won = sunglasses, lost = dead face.
void drawFace(sf::RenderWindow& window, float cx, float cy, float size, int state, bool hovered)
{
    sf::RectangleShape tile({ size, size });
    tile.setOrigin({ size / 2.f, size / 2.f });
    tile.setPosition({ cx, cy });
    tile.setFillColor(hovered ? sf::Color(212, 212, 212) : sf::Color(192, 192, 192));
    tile.setOutlineColor(sf::Color(110, 110, 110));
    tile.setOutlineThickness(2.f);
    window.draw(tile);

    float r = size * 0.36f;
    sf::CircleShape face(r);
    face.setOrigin({ r, r });
    face.setPosition({ cx, cy });
    face.setFillColor(sf::Color(255, 214, 60));
    face.setOutlineColor(sf::Color::Black);
    face.setOutlineThickness(2.f);
    window.draw(face);

    sf::Color ink = sf::Color(30, 30, 30);

    if (state == won)
    {
        // Sunglasses and a big smile
        fillRect(window, cx - size * 0.27f, cy - size * 0.15f, size * 0.22f, size * 0.14f, ink);
        fillRect(window, cx + size * 0.05f, cy - size * 0.15f, size * 0.22f, size * 0.14f, ink);
        fillRect(window, cx - size * 0.06f, cy - size * 0.13f, size * 0.12f, size * 0.04f, ink);
        drawArcDots(window, cx, cy + size * 0.02f, size * 0.2f, 20.f, 160.f, 1.8f, ink);
    }
    else if (state == lost)
    {
        // X eyes and a frown
        drawCross(window, cx - size * 0.14f, cy - size * 0.08f, size * 0.17f, 2.2f, ink);
        drawCross(window, cx + size * 0.14f, cy - size * 0.08f, size * 0.17f, 2.2f, ink);
        drawArcDots(window, cx, cy + size * 0.28f, size * 0.17f, 205.f, 335.f, 1.8f, ink);
    }
    else
    {
        fillCircle(window, cx - size * 0.13f, cy - size * 0.08f, size * 0.045f, ink);
        fillCircle(window, cx + size * 0.13f, cy - size * 0.08f, size * 0.045f, ink);
        drawArcDots(window, cx, cy + size * 0.02f, size * 0.2f, 20.f, 160.f, 1.8f, ink);
    }
}

// Panel above the board with the mines-left counter, the smiley and the timer.
void drawHeader(sf::RenderWindow& window, const sf::Font& font)
{
    float px = (float)boardX;
    float py = 12.f;
    float pw = (float)boardW;
    float ph = 60.f;

    sf::RectangleShape panel({ pw, ph });
    panel.setPosition({ px, py });
    panel.setFillColor(theme.panel);
    panel.setOutlineColor(theme.panelLine);
    panel.setOutlineThickness(3.f);
    window.draw(panel);

    float ledW = 96.f;
    float ledH = 42.f;
    float cy = py + ph / 2.f;

    // Negative if more flags than mines are placed
    drawLedValue(window, font, ledText(totalMines - flagsPlaced), px + 14.f, cy - ledH / 2.f, ledW, ledH);
    drawLedValue(window, font, ledText(secondsElapsed), px + pw - 14.f - ledW, cy - ledH / 2.f, ledW, ledH);

    drawFace(window, px + pw / 2.f, cy, 46.f, gameState, smileyRect().contains(mouseNow));
}

// Level name while playing, win/lose message when the game ends.
void drawStatus(sf::RenderWindow& window, const sf::Font& font)
{
    float cx = gameW / 2.f;

    if (gameState == won)
    {
        drawStyledText(window, font, "YOU WIN!  Press R or click the smiley to play again", 22,
            sf::Color(20, 120, 40), sf::Color::White, 3.f, cx, 84.f, true, true);
    }
    else if (gameState == lost)
    {
        drawStyledText(window, font, "BOOM! You lost.  Press R or click the smiley to retry", 22,
            sf::Color(190, 30, 30), sf::Color::White, 3.f, cx, 84.f, true, true);
    }
    else
    {
        drawStyledText(window, font, levelNames[level], 18,
            sf::Color(60, 70, 80), sf::Color::White, 2.f, cx, 84.f, true, true);
    }
}

// The board: a framed grid of bevelled tiles.
void drawBoard(sf::RenderWindow& window, const sf::Font& font)
{
    const float cs = (float)cellSize;
    const float pad = 10.f;

    // Frame around the board
    sf::RectangleShape frame({ (float)boardW + 2.f * pad, (float)boardH + 2.f * pad });
    frame.setPosition({ boardX - pad, boardY - pad });
    frame.setFillColor(theme.frame);
    frame.setOutlineColor(theme.frameLine);
    frame.setOutlineThickness(4.f);
    window.draw(frame);

    // Open squares sit on a flat background
    fillRect(window, (float)boardX, (float)boardY, (float)boardW, (float)boardH, theme.revealed);

    const float bevel = std::max(2.f, cs * 0.08f);

    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < cols; c++)
        {
            float x = boardX + c * cs;
            float y = boardY + r * cs;

            bool exploded = (r == explodedRow && c == explodedCol);
            bool showMine = (gameState == lost && isMine[r][c] && !isFlagged[r][c]);
            bool wrongFlag = (gameState == lost && isFlagged[r][c] && !isMine[r][c]);
            bool open = isRevealed[r][c] || showMine || wrongFlag || exploded;
            bool hovered = (gameState == playing && r == hoverRow && c == hoverCol);

            if (exploded)
            {
                fillRect(window, x + 1.f, y + 1.f, cs - 2.f, cs - 2.f, sf::Color(235, 60, 50));
            }
            else if (open)
            {
                // Flat open square with a thin outline
                sf::RectangleShape tile({ cs - 2.f, cs - 2.f });
                tile.setPosition({ x + 1.f, y + 1.f });
                tile.setFillColor(theme.revealed);
                tile.setOutlineColor(theme.revealedLine);
                tile.setOutlineThickness(-1.f);
                window.draw(tile);
            }
            else
            {
                // Raised hidden square: light top/left edges, dark bottom/right edges
                sf::Color base = hovered ? brighten(theme.hidden, 22) : theme.hidden;
                sf::Color light = hovered ? brighten(theme.hiddenLight, 14) : theme.hiddenLight;
                sf::Color dark = theme.hiddenDark;

                fillRect(window, x + 1.f, y + 1.f, cs - 2.f, cs - 2.f, base);
                fillRect(window, x + 1.f, y + 1.f, cs - 2.f, bevel, light);
                fillRect(window, x + 1.f, y + 1.f, bevel, cs - 2.f, light);
                fillRect(window, x + 1.f, y + cs - 1.f - bevel, cs - 2.f, bevel, dark);
                fillRect(window, x + cs - 1.f - bevel, y + 1.f, bevel, cs - 2.f, dark);
            }

            float cx = x + cs / 2.f;
            float cy = y + cs / 2.f;

            if (exploded || showMine || wrongFlag)
            {
                drawMine(window, cx, cy, cs * 0.2f, sf::Color(30, 30, 30));
                if (wrongFlag)
                {
                    drawCross(window, cx, cy, cs * 0.8f, 3.f, sf::Color(220, 30, 30));
                }
            }
            else if (isFlagged[r][c])
            {
                drawFlag(window, cx, cy, cs * 0.62f);
            }
            else if (isRevealed[r][c] && neighbourCount[r][c] > 0)
            {
                int n = neighbourCount[r][c];
                drawStyledText(window, font, std::to_string(n), (unsigned int)(cs * 0.62f),
                    numberColors[n], numberColors[n], 0.f, cx, cy - cs * 0.04f, true, true);
            }
        }
    }
}

// Colourful pieces falling over the window after a win.
void drawConfetti(sf::RenderWindow& window)
{
    const sf::Color palette[6] = { sf::Color(255, 90, 90), sf::Color(255, 200, 40), sf::Color(80, 200, 120),
        sf::Color(70, 160, 255), sf::Color(190, 110, 240), sf::Color(255, 150, 60) };

    sf::RectangleShape piece({ 8.f, 5.f });
    piece.setOrigin({ 4.f, 2.5f });

    for (int i = 0; i < 80; i++)
    {
        float x = std::fmod(i * 89.f + std::sin(animT * 1.3f + i) * 20.f + 1000.f, (float)gameW);
        float y = std::fmod(animT * 90.f + i * 61.f, (float)gameH + 20.f) - 10.f;
        piece.setPosition({ x, y });
        piece.setRotation(sf::degrees(animT * 180.f + i * 37.f));
        piece.setFillColor(palette[i % 6]);
        window.draw(piece);
    }
}

// Help text on a soft white strip at the bottom of the window.
void drawHelpBar(sf::RenderWindow& window, const sf::Font& font)
{
    std::string message = "Left click: reveal   Right click: flag   1/2/3: level   R: restart   M/Esc: menu";

    sf::Text measure(font, message, 15);
    sf::FloatRect bounds = measure.getLocalBounds();

    float pw = bounds.size.x + 36.f;
    float ph = 28.f;
    float cx = gameW / 2.f;
    float cy = gameH - 22.f;

    sf::RectangleShape bar({ pw, ph });
    bar.setOrigin({ pw / 2.f, ph / 2.f });
    bar.setPosition({ cx, cy });
    bar.setFillColor(sf::Color(255, 255, 255, 215));
    bar.setOutlineColor(sf::Color(0, 0, 0, 40));
    bar.setOutlineThickness(1.f);
    window.draw(bar);

    drawText(window, font, message, 15, sf::Color(60, 66, 74), cx, cy - 1.f, true);
}

// Resizes the window, keeps the drawing 1:1 with pixels and centres it on the desktop.
void applyWindowSize(sf::RenderWindow& window, unsigned int w, unsigned int h)
{
    window.setSize({ w, h });
    window.setView(sf::View(sf::FloatRect({ 0.f, 0.f }, { (float)w, (float)h })));

    sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
    int x = ((int)desktop.size.x - (int)w) / 2;
    int y = ((int)desktop.size.y - (int)h) / 2 - 20;
    if (x < 0)
    {
        x = 0;
    }
    if (y < 0)
    {
        y = 0;
    }
    window.setPosition({ x, y });
}

// ============================================================
// Main
// ============================================================

int main()
{
    // Seed rand so mines differ between runs
    srand((unsigned int)time(0));

    // Titlebar + Close only: a fixed-size window keeps mouse coordinates matching the drawing
    sf::RenderWindow window(sf::VideoMode({ Window_W, Window_H }), "Minesweeper",
        sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);

    // Text needs a font file: try common locations (Windows, macOS, Linux)
    const char* fontPaths[3] = {
        "C:/Windows/Fonts/arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
    };

    sf::Font font;
    bool fontLoaded = false;
    for (int i = 0; i < 3; i++)
    {
        if (font.openFromFile(fontPaths[i]))
        {
            fontLoaded = true;
            break;
        }
    }
    if (!fontLoaded)
    {
        std::cout << "Could not load a font. Copy arial.ttf next to the program "
            "and change fontPaths[0] to \"arial.ttf\"." << std::endl;
        return 1;
    }

    // Background pictures: put title.png and howto.png in the program's working folder
    bool titleOk = titleTexture.loadFromFile("title.png");
    bool howToOk = howToTexture.loadFromFile("howto.png");
    imagesLoaded = titleOk && howToOk;
    if (!imagesLoaded)
    {
        std::cout << "title.png / howto.png not found, using the drawn screens instead." << std::endl;
    }

    // Start on Beginner (the program opens on the title screen)
    startNewGame(9, 9, 10);
    currentScreen = screenMenu;

    // Which window size is applied right now: -1 = menu size, 0/1/2 = game size of that level
    int appliedSize = -1;

    // Game loop
    while (window.isOpen())
    {
        // Event handling
        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }

            if (const auto* mouse = event->getIf<sf::Event::MouseButtonPressed>())
            {
                int mouseX = mouse->position.x;
                int mouseY = mouse->position.y;
                sf::Vector2f clickPos((float)mouseX, (float)mouseY);

                if (currentScreen == screenMenu)
                {
                    if (mouse->button == sf::Mouse::Button::Left)
                    {
                        if (menuButtonRect(0).contains(clickPos))        // Start Game
                        {
                            startNewGame(rows, cols, totalMines);
                            currentScreen = screenGame;
                        }
                        else if (menuButtonRect(1).contains(clickPos))   // How To Play
                        {
                            currentScreen = screenHowTo;
                        }
                        else if (menuButtonRect(2).contains(clickPos))   // Quit
                        {
                            window.close();
                        }
                    }
                }
                else if (currentScreen == screenHowTo)
                {
                    if (mouse->button == sf::Mouse::Button::Left &&
                        backButtonRect().contains(clickPos))
                    {
                        currentScreen = screenMenu;
                    }
                }
                else   // screenGame
                {
                    if (mouse->button == sf::Mouse::Button::Left && smileyRect().contains(clickPos))
                    {
                        // Smiley button: restart on the same difficulty
                        startNewGame(rows, cols, totalMines);
                    }
                    else if (mouseX >= boardX && mouseY >= boardY)
                    {
                        // Ignore clicks above or left of the grid (negative offsets would round to 0)
                        // Pixel position to grid cell
                        int col = (mouseX - boardX) / cellSize;
                        int row = (mouseY - boardY) / cellSize;

                        // Ignore clicks outside the active board
                        if (isInsideBoard(row, col))
                        {
                            if (mouse->button == sf::Mouse::Button::Left)
                            {
                                handleLeftClick(row, col);
                            }
                            else if (mouse->button == sf::Mouse::Button::Right)
                            {
                                handleRightClick(row, col);
                            }
                        }
                    }
                }
            }

            // Keyboard
            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                if (currentScreen == screenMenu)
                {
                    if (key->code == sf::Keyboard::Key::Enter)
                    {
                        startNewGame(rows, cols, totalMines);
                        currentScreen = screenGame;
                    }
                }
                else if (currentScreen == screenHowTo)
                {
                    if (key->code == sf::Keyboard::Key::Escape ||
                        key->code == sf::Keyboard::Key::M ||
                        key->code == sf::Keyboard::Key::Backspace)
                    {
                        currentScreen = screenMenu;
                    }
                }
                else   // screenGame: difficulty, restart and back to menu
                {
                    if (key->code == sf::Keyboard::Key::Num1)
                    {
                        startNewGame(9, 9, 10);       // Beginner
                    }
                    else if (key->code == sf::Keyboard::Key::Num2)
                    {
                        startNewGame(16, 16, 40);     // Intermediate
                    }
                    else if (key->code == sf::Keyboard::Key::Num3)
                    {
                        startNewGame(16, 30, 99);     // Expert
                    }
                    else if (key->code == sf::Keyboard::Key::R)
                    {
                        startNewGame(rows, cols, totalMines);   // same difficulty
                    }
                    else if (key->code == sf::Keyboard::Key::M ||
                        key->code == sf::Keyboard::Key::Escape)
                    {
                        currentScreen = screenMenu;
                    }
                }
            }
        }

        // Resize the window when the screen or the level changed
        int desiredSize = (currentScreen == screenGame) ? level : -1;
        if (desiredSize != appliedSize)
        {
            if (desiredSize < 0)
            {
                applyWindowSize(window, Window_W, Window_H);
            }
            else
            {
                applyWindowSize(window, (unsigned int)gameW, (unsigned int)gameH);
            }
            appliedSize = desiredSize;
        }

        if (currentScreen == screenGame && timerRunning)
        {
            secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();
        }

        animT = animClock.getElapsedTime().asSeconds();

        // Mouse position for hover effects
        sf::Vector2i mousePixel = sf::Mouse::getPosition(window);
        sf::Vector2f mousePos((float)mousePixel.x, (float)mousePixel.y);
        mouseNow = mousePos;

        // Square under the mouse (for the hover highlight)
        hoverRow = -1;
        hoverCol = -1;
        if (currentScreen == screenGame && mousePixel.x >= boardX && mousePixel.y >= boardY)
        {
            int hc = (mousePixel.x - boardX) / cellSize;
            int hr = (mousePixel.y - boardY) / cellSize;
            if (isInsideBoard(hr, hc))
            {
                hoverRow = hr;
                hoverCol = hc;
            }
        }

        // Render the current screen
        if (currentScreen == screenMenu)
        {
            if (imagesLoaded)
            {
                drawPictureBackground(window, titleTexture);
                for (int i = 0; i < 3; i++)
                {
                    drawHoverGlow(window, menuButtonRect(i), mousePos);
                }
            }
            else
            {
                drawMenuScreen(window, font, mousePos);
            }
        }
        else if (currentScreen == screenHowTo)
        {
            if (imagesLoaded)
            {
                drawPictureBackground(window, howToTexture);
                drawHoverGlow(window, backButtonRect(), mousePos);
            }
            else
            {
                drawHowToScreen(window, font, mousePos);
            }
        }
        else
        {
            window.clear(sf::Color(40, 40, 40));

            drawGameScene(window);
            drawHeader(window, font);
            drawStatus(window, font);
            drawBoard(window, font);

            if (gameState == won)
            {
                drawConfetti(window);
            }

            drawHelpBar(window, font);
        }

        window.display();
    }

    return 0;
}
