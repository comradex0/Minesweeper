// Minesweeper (SFML 3.0.0 - Visual Studio 2022)
// Warm Paper & Blueprint theme across all 3 difficulty levels (Beginner, Intermediate, Expert)
// Accessible for both Laptop (Mouse + Keyboard) and Mobile (Touch + Long-Press + Flag Mode + Zoom/Pan)
//
// Controls (Laptop):
//   Left click   = reveal (or flag in Flag mode, or chord on a revealed number)
//   Right click  = place/remove flag
//   1 / 2 / 3    = change difficulty
//   F            = toggle Dig / Flag mode
//   R or Smiley  = restart game
//   M or Esc     = back to main menu
//
// Controls (Mobile / Touch):
//   Tap                = reveal (or flag in Flag mode, or chord on a revealed number)
//   Long-press (0.38s) = place/remove flag quickly
//   Drag               = pan around the board when zoomed in
//   HUD buttons        = Dig/Flag toggle, -/Fit/+ zoom, Menu, Difficulty, Smiley

#include <SFML/Graphics.hpp>
#include <optional>            // pollEvent() returns std::optional in SFML 3
#include <string>
#include <cstdlib>             // rand, srand
#include <ctime>               // time, used to seed rand
#include <cmath>               // cos, sin, std::sqrt
#include <iostream>

// ============================================================
// 1. Constants & Color Palette
// ============================================================

// Largest board (Expert); the 2D arrays are sized to this
const int Max_Rows = 16;
const int Max_Cols = 30;

// Logical canvas & layout in pixels (scales cleanly to any window/phone size)
const int TopBar = 148;        // header: ribbon title, level tabs, counters, smiley, controls
const int Bottom = 46;         // footer: help bar
const unsigned int Window_W = 1400;
const unsigned int Window_H = 880;

// Game states
const int playing = 0;
const int won = 1;
const int lost = 2;

// Screens
const int screenMenu = 0;      // title screen
const int screenHowTo = 1;     // instructions
const int screenGame = 2;      // active game

// Touch / mobile tuning constants
const float LongPressSeconds = 0.38f;   // hold time to place a flag on touch screens
const float DragCancelPixels = 16.f;    // finger movement that cancels tap/long-press
const float MinZoom = 0.75f;
const float MaxZoom = 2.00f;
const float ZoomStep = 0.25f;

// Number colours, indexed by neighbour count (tuned for legibility on cream paper)
const sf::Color numberColors[9] = {
    sf::Color::Black,          // 0 unused
    sf::Color(28, 86, 168),    // 1 blueprint blue
    sf::Color(34, 128, 58),    // 2 forest green
    sf::Color(196, 42, 42),    // 3 crimson red
    sf::Color(24, 44, 124),    // 4 navy blue
    sf::Color(138, 36, 32),    // 5 maroon
    sf::Color(18, 124, 124),   // 6 teal
    sf::Color(45, 40, 36),     // 7 charcoal
    sf::Color(105, 100, 92)    // 8 warm grey
};

// Warm Paper & Blueprint palette
const sf::Color PaperBg(246, 241, 229);
const sf::Color GridMinor(212, 224, 235);
const sf::Color GridMajor(188, 206, 222);
const sf::Color BlueprintInk(112, 142, 168);
const sf::Color TanFrame(226, 211, 182);
const sf::Color TanBorder(142, 118, 84);
const sf::Color DarkInk(52, 44, 36);
const sf::Color TileHidden(245, 241, 231);
const sf::Color TileHover(253, 247, 224);
const sf::Color TileOpen(231, 223, 206);
const sf::Color GoldFill(255, 200, 40);
const sf::Color GoldOutline(80, 40, 10);

// ============================================================
// 2. Game State (2D Arrays & Simple Variables)
// ============================================================

int currentScreen = screenMenu;

// Background pictures for the title and how-to screens (optional)
sf::Texture titleTexture;
sf::Texture howToTexture;
bool imagesLoaded = false;     // false -> drawn fallback screens are used

// Board data, indexed [row][col]. Only the top-left rows x cols area is used.
bool isMine[Max_Rows][Max_Cols];
bool isRevealed[Max_Rows][Max_Cols];
bool isFlagged[Max_Rows][Max_Cols];
int  neighbourCount[Max_Rows][Max_Cols];

// Current difficulty
int rows = 9;
int cols = 9;
int totalMines = 10;

// Game progress
int  gameState = playing;
bool firstClick = true;        // mines are placed on the first click/tap
int  flagsPlaced = 0;
int  revealedCount = 0;
int  explodedRow = -1;
int  explodedCol = -1;

// Timer
sf::Clock timerClock;
bool timerRunning = false;
int  secondsElapsed = 0;

// Accessibility & mobile-friendly controls
bool  flagMode = false;        // false = Dig mode, true = Flag mode
float boardZoom = 1.0f;        // zoom factor for comfortable tapping on small screens
float panX = 0.f;              // horizontal board offset (pixels in logical view)
float panY = 0.f;              // vertical board offset (pixels in logical view)

// Touch tracking (single-finger tap, long-press to flag, and drag-to-pan)
bool         touchActive = false;
unsigned int activeFinger = 0;
sf::Vector2f touchStartPos = { 0.f, 0.f };
sf::Vector2f touchLastPos = { 0.f, 0.f };
sf::Clock    touchClock;
bool         touchDragged = false;
bool         longPressFired = false;
int          touchRow = -1;
int          touchCol = -1;

// Logical viewport mapping so the game scales cleanly to any screen size
sf::View gameView;

// ============================================================
// 3. Layout & Coordinate Helpers
// ============================================================

// Returns a square cell size tuned for the active difficulty and current zoom.
int getCellSize()
{
    int base = 42;
    if (rows <= 9 && cols <= 9)
    {
        base = 58;             // Beginner (9x9)
    }
    int scaled = (int)(base * boardZoom + 0.5f);
    if (scaled < 28) scaled = 28;
    if (scaled > 92) scaled = 92;
    return scaled;
}

// Clamps board pan so the player cannot drag the board completely off-screen.
void clampPan()
{
    float boardW = (float)(cols * getCellSize());
    float boardH = (float)(rows * getCellSize());
    float playAreaW = (float)Window_W - 80.f;
    float playAreaH = (float)(Window_H - TopBar - Bottom) - 36.f;

    float maxPanX = 0.f;
    if (boardW > playAreaW)
    {
        maxPanX = (boardW - playAreaW) / 2.f + 40.f;
    }

    float maxPanY = 0.f;
    if (boardH > playAreaH)
    {
        maxPanY = (boardH - playAreaH) / 2.f + 24.f;
    }

    if (panX > maxPanX)  panX = maxPanX;
    if (panX < -maxPanX) panX = -maxPanX;
    if (panY > maxPanY)  panY = maxPanY;
    if (panY < -maxPanY) panY = -maxPanY;
}

float getBoardX()
{
    float boardW = (float)(cols * getCellSize());
    return ((float)Window_W - boardW) / 2.f + panX;
}

float getBoardY()
{
    float boardH = (float)(rows * getCellSize());
    float playAreaH = (float)(Window_H - TopBar - Bottom);
    return (float)TopBar + (playAreaH - boardH) / 2.f + panY;
}

// Fits the logical 1400x880 canvas into any window size with clean aspect ratio.
void updateView(unsigned int winW, unsigned int winH)
{
    if (winW == 0 || winH == 0)
    {
        return;
    }

    float windowRatio = (float)winW / (float)winH;
    float targetRatio = (float)Window_W / (float)Window_H;

    sf::FloatRect viewport({ 0.f, 0.f }, { 1.f, 1.f });
    if (windowRatio > targetRatio)
    {
        float width = targetRatio / windowRatio;
        viewport.position.x = (1.f - width) / 2.f;
        viewport.size.x = width;
    }
    else if (windowRatio < targetRatio)
    {
        float height = windowRatio / targetRatio;
        viewport.position.y = (1.f - height) / 2.f;
        viewport.size.y = height;
    }

    gameView.setSize({ (float)Window_W, (float)Window_H });
    gameView.setCenter({ (float)Window_W / 2.f, (float)Window_H / 2.f });
    gameView.setViewport(viewport);
}

// Converts a raw pixel position (mouse or touch) into logical canvas coordinates.
sf::Vector2f toLogicalPos(const sf::RenderWindow& window, sf::Vector2i pixelPos)
{
    return window.mapPixelToCoords(pixelPos, gameView);
}

// Button rectangles (generous sizes for both mouse and touch)
sf::FloatRect levelTabRect(int index)
{
    float x = 28.f + index * 122.f;
    return sf::FloatRect({ x, 46.f }, { 116.f, 40.f });
}

sf::FloatRect smileyButtonRect()
{
    return sf::FloatRect({ Window_W / 2.f - 32.f, 56.f }, { 64.f, 64.f });
}

sf::FloatRect menuHudButtonRect()
{
    return sf::FloatRect({ 28.f, 94.f }, { 96.f, 34.f });
}

sf::FloatRect digModeButtonRect()
{
    return sf::FloatRect({ 134.f, 94.f }, { 82.f, 34.f });
}

sf::FloatRect flagModeButtonRect()
{
    return sf::FloatRect({ 222.f, 94.f }, { 86.f, 34.f });
}

sf::FloatRect zoomOutButtonRect()
{
    return sf::FloatRect({ Window_W - 224.f, 94.f }, { 44.f, 34.f });
}

sf::FloatRect zoomFitButtonRect()
{
    return sf::FloatRect({ Window_W - 174.f, 94.f }, { 56.f, 34.f });
}

sf::FloatRect zoomInButtonRect()
{
    return sf::FloatRect({ Window_W - 112.f, 94.f }, { 44.f, 34.f });
}

sf::FloatRect endBannerRect()
{
    float w = 520.f;
    float h = 230.f;
    float playAreaCenterY = (float)TopBar + (float)(Window_H - TopBar - Bottom) / 2.f;
    return sf::FloatRect({ Window_W / 2.f - w / 2.f, playAreaCenterY - h / 2.f }, { w, h });
}

sf::FloatRect endBannerButtonRect()
{
    sf::FloatRect b = endBannerRect();
    float bw = 240.f;
    float bh = 52.f;
    return sf::FloatRect({ b.position.x + b.size.x / 2.f - bw / 2.f,
                           b.position.y + b.size.y - bh - 26.f }, { bw, bh });
}

// Converts a logical coordinate to (row, col). Returns true if it lands inside the board.
bool getBoardCellAt(sf::Vector2f pos, int& outRow, int& outCol)
{
    float bx = getBoardX();
    float by = getBoardY();
    int cell = getCellSize();

    // Only accept clicks/taps inside the play area (between TopBar and Bottom bar)
    if (pos.y < (float)TopBar || pos.y >(float)(Window_H - Bottom))
    {
        return false;
    }

    if (pos.x < bx || pos.y < by)
    {
        return false;
    }

    int c = (int)((pos.x - bx) / (float)cell);
    int r = (int)((pos.y - by) / (float)cell);

    if (r >= 0 && r < rows && c >= 0 && c < cols)
    {
        outRow = r;
        outCol = c;
        return true;
    }
    return false;
}

// ============================================================
// 4. Core Game Logic (Pure 2D Arrays & Loops, No Recursion)
// ============================================================

bool isInsideBoard(int row, int col)
{
    return row >= 0 && row < rows && col >= 0 && col < cols;
}

void resetZoomAndPan()
{
    boardZoom = 1.0f;
    panX = 0.f;
    panY = 0.f;
}

void startNewGame(int newRows, int newCols, int newMines)
{
    rows = newRows;
    cols = newCols;
    totalMines = newMines;

    // Clear the full 2D arrays so nothing remains from a larger difficulty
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

    touchActive = false;
    touchDragged = false;
    longPressFired = false;
    resetZoomAndPan();
}

// Places mines randomly while keeping the first-clicked square and its neighbours safe.
void placeMines(int safeRow, int safeCol)
{
    int placed = 0;

    while (placed < totalMines)
    {
        int r = rand() % rows;
        int c = rand() % cols;

        bool nearFirstClick = (r >= safeRow - 1 && r <= safeRow + 1 &&
            c >= safeCol - 1 && c <= safeCol + 1);

        if (isMine[r][c] || nearFirstClick)
        {
            continue;
        }

        isMine[r][c] = true;
        placed++;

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

// Iterative flood reveal using a 2D boolean array and simple loops (no recursion).
void revealSquare(int row, int col)
{
    if (!isInsideBoard(row, col) || isRevealed[row][col] || isFlagged[row][col] || isMine[row][col])
    {
        return;
    }

    bool openedNow[Max_Rows][Max_Cols];
    for (int r = 0; r < Max_Rows; r++)
    {
        for (int c = 0; c < Max_Cols; c++)
        {
            openedNow[r][c] = false;
        }
    }

    isRevealed[row][col] = true;
    openedNow[row][col] = true;
    revealedCount++;

    if (neighbourCount[row][col] != 0)
    {
        return;
    }

    bool changed = true;
    while (changed)
    {
        changed = false;

        for (int r = 0; r < rows; r++)
        {
            for (int c = 0; c < cols; c++)
            {
                if (openedNow[r][c] && neighbourCount[r][c] == 0)
                {
                    for (int dr = -1; dr <= 1; dr++)
                    {
                        for (int dc = -1; dc <= 1; dc++)
                        {
                            int nr = r + dr;
                            int nc = c + dc;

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

void checkWin()
{
    if (revealedCount == rows * cols - totalMines)
    {
        gameState = won;
        timerRunning = false;

        // Auto-flag all remaining mines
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
        flagsPlaced = totalMines;
    }
}

// Opens unflagged neighbours around a revealed number if adjacent flags match its count.
void chordSquare(int row, int col)
{
    int target = neighbourCount[row][col];
    if (target <= 0)
    {
        return;
    }

    int adjacentFlags = 0;
    for (int dr = -1; dr <= 1; dr++)
    {
        for (int dc = -1; dc <= 1; dc++)
        {
            if (isInsideBoard(row + dr, col + dc) && isFlagged[row + dr][col + dc])
            {
                adjacentFlags++;
            }
        }
    }

    if (adjacentFlags != target)
    {
        return;
    }

    for (int dr = -1; dr <= 1; dr++)
    {
        for (int dc = -1; dc <= 1; dc++)
        {
            int nr = row + dr;
            int nc = col + dc;

            if (!isInsideBoard(nr, nc) || isRevealed[nr][nc] || isFlagged[nr][nc])
            {
                continue;
            }

            if (isMine[nr][nc])
            {
                gameState = lost;
                timerRunning = false;
                explodedRow = nr;
                explodedCol = nc;
                return;
            }

            revealSquare(nr, nc);
        }
    }

    checkWin();
}

void handleRevealAction(int row, int col)
{
    if (gameState != playing || !isInsideBoard(row, col) || isFlagged[row][col])
    {
        return;
    }

    // Tapping/clicking an already-revealed number performs chording
    if (isRevealed[row][col])
    {
        chordSquare(row, col);
        return;
    }

    if (firstClick)
    {
        placeMines(row, col);
        firstClick = false;
        timerRunning = true;
        timerClock.restart();
    }

    if (isMine[row][col])
    {
        gameState = lost;
        timerRunning = false;
        explodedRow = row;
        explodedCol = col;
        return;
    }

    revealSquare(row, col);
    checkWin();
}

void handleFlagAction(int row, int col)
{
    if (gameState != playing || !isInsideBoard(row, col) || isRevealed[row][col])
    {
        return;
    }

    isFlagged[row][col] = !isFlagged[row][col];
    flagsPlaced += isFlagged[row][col] ? 1 : -1;
}

// ============================================================
// 5. Shared Drawing Helpers
// ============================================================

void drawText(sf::RenderWindow& window, const sf::Font& font,
    const std::string& message, unsigned int size,
    sf::Color color, float x, float y, bool centered)
{
    sf::Text text(font, message, size);
    text.setFillColor(color);

    if (centered)
    {
        sf::FloatRect bounds = text.getLocalBounds();
        text.setOrigin({ bounds.position.x + bounds.size.x / 2.f,
                         bounds.position.y + bounds.size.y / 2.f });
    }

    text.setPosition({ x, y });
    window.draw(text);
}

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

void drawFlag(sf::RenderWindow& window, float cx, float cy, float s)
{
    sf::RectangleShape pole({ s * 0.1f, s * 0.9f });
    pole.setFillColor(DarkInk);
    pole.setPosition({ cx - s * 0.05f, cy - s * 0.5f });
    window.draw(pole);

    sf::ConvexShape cloth;
    cloth.setPointCount(3);
    cloth.setPoint(0, { cx - s * 0.05f, cy - s * 0.5f });
    cloth.setPoint(1, { cx + s * 0.42f, cy - s * 0.3f });
    cloth.setPoint(2, { cx - s * 0.05f, cy - s * 0.1f });
    cloth.setFillColor(sf::Color(205, 38, 38));
    cloth.setOutlineColor(sf::Color(120, 20, 20));
    cloth.setOutlineThickness(1.f);
    window.draw(cloth);

    sf::RectangleShape base({ s * 0.7f, s * 0.12f });
    base.setFillColor(DarkInk);
    base.setPosition({ cx - s * 0.35f, cy + s * 0.34f });
    window.draw(base);
}

std::string formatCounter(int value)
{
    if (value < -99) value = -99;
    if (value > 999) value = 999;

    bool neg = value < 0;
    int absVal = neg ? -value : value;
    std::string s = std::to_string(absVal);
    while (s.length() < (neg ? 2u : 3u))
    {
        s = "0" + s;
    }
    return neg ? ("-" + s) : s;
}

void drawSmallHudButton(sf::RenderWindow& window, const sf::Font& font,
    sf::FloatRect rect, const std::string& label,
    bool active, bool hovered, sf::Color activeColor)
{
    sf::RectangleShape box(rect.size);
    box.setPosition(rect.position);
    if (active)
    {
        box.setFillColor(activeColor);
    }
    else if (hovered)
    {
        box.setFillColor(sf::Color(250, 244, 228));
    }
    else
    {
        box.setFillColor(sf::Color(242, 234, 216));
    }
    box.setOutlineColor(active ? DarkInk : TanBorder);
    box.setOutlineThickness(active ? 2.5f : 1.5f);
    window.draw(box);

    sf::Color textColor = active ? sf::Color::White : DarkInk;
    drawStyledText(window, font, label, 13, textColor, textColor, 0.f,
        rect.position.x + rect.size.x / 2.f,
        rect.position.y + rect.size.y / 2.f - 1.f,
        true, true);
}

// ============================================================
// 6. Warm Paper & Blueprint In-Game Graphics
// ============================================================

void drawBlueprintMedallion(sf::RenderWindow& window, float cx, float cy, float r)
{
    sf::CircleShape outer(r);
    outer.setOrigin({ r, r });
    outer.setPosition({ cx, cy });
    outer.setFillColor(sf::Color(238, 241, 242, 170));
    outer.setOutlineColor(BlueprintInk);
    outer.setOutlineThickness(2.f);
    window.draw(outer);

    sf::CircleShape inner(r * 0.78f);
    inner.setOrigin({ r * 0.78f, r * 0.78f });
    inner.setPosition({ cx, cy });
    inner.setFillColor(sf::Color::Transparent);
    inner.setOutlineColor(sf::Color(150, 174, 196));
    inner.setOutlineThickness(1.5f);
    window.draw(inner);

    sf::RectangleShape hLine({ r * 2.5f, 1.5f });
    hLine.setOrigin({ r * 1.25f, 0.75f });
    hLine.setPosition({ cx, cy });
    hLine.setFillColor(sf::Color(150, 174, 196));
    window.draw(hLine);

    sf::RectangleShape vLine({ 1.5f, r * 2.5f });
    vLine.setOrigin({ 0.75f, r * 1.25f });
    vLine.setPosition({ cx, cy });
    vLine.setFillColor(sf::Color(150, 174, 196));
    window.draw(vLine);
}

void drawCompassRose(sf::RenderWindow& window, float cx, float cy, float r)
{
    sf::ConvexShape star;
    star.setPointCount(8);
    for (int i = 0; i < 8; i++)
    {
        float angle = (-90.f + i * 45.f) * 3.14159265f / 180.f;
        float rad = (i % 2 == 0) ? r : r * 0.3f;
        star.setPoint(i, { cx + rad * std::cos(angle), cy + rad * std::sin(angle) });
    }
    star.setFillColor(sf::Color(165, 188, 208));
    star.setOutlineColor(BlueprintInk);
    star.setOutlineThickness(1.5f);
    window.draw(star);
}

void drawBlueprintBackground(sf::RenderWindow& window)
{
    window.clear(PaperBg);

    const float minorStep = 35.f;
    sf::RectangleShape line;
    line.setFillColor(GridMinor);

    line.setSize({ 1.f, (float)Window_H });
    for (float x = 0.f; x < (float)Window_W; x += minorStep)
    {
        line.setPosition({ x, 0.f });
        window.draw(line);
    }
    line.setSize({ (float)Window_W, 1.f });
    for (float y = 0.f; y < (float)Window_H; y += minorStep)
    {
        line.setPosition({ 0.f, y });
        window.draw(line);
    }

    const float majorStep = 140.f;
    line.setFillColor(GridMajor);
    line.setSize({ 2.f, (float)Window_H });
    for (float x = 0.f; x < (float)Window_W; x += majorStep)
    {
        line.setPosition({ x, 0.f });
        window.draw(line);
    }
    line.setSize({ (float)Window_W, 2.f });
    for (float y = 0.f; y < (float)Window_H; y += majorStep)
    {
        line.setPosition({ 0.f, y });
        window.draw(line);
    }

    sf::RectangleShape outerFrame({ (float)Window_W - 24.f, (float)Window_H - 24.f });
    outerFrame.setPosition({ 12.f, 12.f });
    outerFrame.setFillColor(sf::Color::Transparent);
    outerFrame.setOutlineColor(BlueprintInk);
    outerFrame.setOutlineThickness(2.f);
    window.draw(outerFrame);

    sf::RectangleShape innerFrame({ (float)Window_W - 36.f, (float)Window_H - 36.f });
    innerFrame.setPosition({ 18.f, 18.f });
    innerFrame.setFillColor(sf::Color::Transparent);
    innerFrame.setOutlineColor(GridMajor);
    innerFrame.setOutlineThickness(1.5f);
    window.draw(innerFrame);

    drawBlueprintMedallion(window, 68.f, (float)Window_H - 82.f, 32.f);
    drawMine(window, 68.f, (float)Window_H - 82.f, 14.f, BlueprintInk);

    drawBlueprintMedallion(window, (float)Window_W - 68.f, (float)Window_H - 82.f, 32.f);
    drawFlag(window, (float)Window_W - 68.f, (float)Window_H - 82.f, 30.f);
}

void drawPaperCounter(sf::RenderWindow& window, const sf::Font& font,
    float x, float y, const std::string& label,
    const std::string& value, bool isMineIcon)
{
    float w = 152.f;
    float h = 58.f;

    sf::RectangleShape shadow({ w, h });
    shadow.setPosition({ x + 3.f, y + 3.f });
    shadow.setFillColor(sf::Color(175, 162, 140, 120));
    window.draw(shadow);

    sf::RectangleShape card({ w, h });
    card.setPosition({ x, y });
    card.setFillColor(sf::Color(242, 232, 208));
    card.setOutlineColor(TanBorder);
    card.setOutlineThickness(2.5f);
    window.draw(card);

    sf::RectangleShape pill({ 66.f, 18.f });
    pill.setOrigin({ 33.f, 9.f });
    pill.setPosition({ x + w / 2.f, y });
    pill.setFillColor(TanFrame);
    pill.setOutlineColor(TanBorder);
    pill.setOutlineThickness(1.5f);
    window.draw(pill);
    drawStyledText(window, font, label, 11, DarkInk, DarkInk, 0.f,
        x + w / 2.f, y - 1.f, true, true);

    float iconX = isMineIcon ? (x + 24.f) : (x + w - 24.f);
    float iconY = y + h / 2.f + 2.f;
    if (isMineIcon)
    {
        drawFlag(window, iconX, iconY, 26.f);
    }
    else
    {
        sf::CircleShape watch(12.f);
        watch.setOrigin({ 12.f, 12.f });
        watch.setPosition({ iconX, iconY });
        watch.setFillColor(sf::Color(250, 246, 236));
        watch.setOutlineColor(TanBorder);
        watch.setOutlineThickness(2.f);
        window.draw(watch);

        sf::RectangleShape hand1({ 2.f, 7.f });
        hand1.setFillColor(DarkInk);
        hand1.setPosition({ iconX - 1.f, iconY - 7.f });
        window.draw(hand1);

        sf::RectangleShape hand2({ 6.f, 2.f });
        hand2.setFillColor(sf::Color(196, 42, 42));
        hand2.setPosition({ iconX, iconY - 1.f });
        window.draw(hand2);
    }

    float boxW = 86.f;
    float boxH = 34.f;
    float boxX = isMineIcon ? (x + 48.f) : (x + 16.f);
    float boxY = y + 15.f;

    sf::RectangleShape screen({ boxW, boxH });
    screen.setPosition({ boxX, boxY });
    screen.setFillColor(sf::Color(58, 48, 38));
    screen.setOutlineColor(TanBorder);
    screen.setOutlineThickness(2.f);
    window.draw(screen);

    drawStyledText(window, font, value, 24,
        sf::Color(248, 232, 188), sf::Color(248, 232, 188), 0.f,
        boxX + boxW / 2.f, boxY + boxH / 2.f - 2.f, true, true);
}

void drawBlueprintSmiley(sf::RenderWindow& window, bool hovered)
{
    sf::FloatRect area = smileyButtonRect();
    float cx = area.position.x + area.size.x / 2.f;
    float cy = area.position.y + area.size.y / 2.f;
    float r = area.size.x / 2.f;

    sf::CircleShape outer(r);
    outer.setOrigin({ r, r });
    outer.setPosition({ cx, cy });
    outer.setFillColor(hovered ? sf::Color(252, 246, 224) : sf::Color(238, 243, 246));
    outer.setOutlineColor(BlueprintInk);
    outer.setOutlineThickness(3.f);
    window.draw(outer);

    sf::CircleShape ring(r * 0.82f);
    ring.setOrigin({ r * 0.82f, r * 0.82f });
    ring.setPosition({ cx, cy });
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineColor(GridMajor);
    ring.setOutlineThickness(1.5f);
    window.draw(ring);

    if (gameState == won)
    {
        sf::RectangleShape lens({ 13.f, 8.f });
        lens.setFillColor(BlueprintInk);
        lens.setOrigin({ 6.5f, 4.f });
        lens.setPosition({ cx - 9.f, cy - 6.f });
        window.draw(lens);
        lens.setPosition({ cx + 9.f, cy - 6.f });
        window.draw(lens);

        sf::RectangleShape bridge({ 8.f, 2.5f });
        bridge.setFillColor(BlueprintInk);
        bridge.setOrigin({ 4.f, 1.25f });
        bridge.setPosition({ cx, cy - 7.f });
        window.draw(bridge);
    }
    else if (gameState == lost)
    {
        for (int side = -1; side <= 1; side += 2)
        {
            float ex = cx + side * 9.f;
            float ey = cy - 6.f;
            sf::RectangleShape bar({ 10.f, 2.5f });
            bar.setFillColor(sf::Color(196, 42, 42));
            bar.setOrigin({ 5.f, 1.25f });
            bar.setPosition({ ex, ey });
            bar.setRotation(sf::degrees(45.f));
            window.draw(bar);
            bar.setRotation(sf::degrees(-45.f));
            window.draw(bar);
        }
    }
    else
    {
        sf::CircleShape eye(3.5f);
        eye.setFillColor(BlueprintInk);
        eye.setOrigin({ 3.5f, 3.5f });
        eye.setPosition({ cx - 9.f, cy - 6.f });
        window.draw(eye);
        eye.setPosition({ cx + 9.f, cy - 6.f });
        window.draw(eye);
    }

    if (gameState == lost)
    {
        sf::CircleShape oMouth(5.f);
        oMouth.setOrigin({ 5.f, 5.f });
        oMouth.setPosition({ cx, cy + 10.f });
        oMouth.setFillColor(sf::Color::Transparent);
        oMouth.setOutlineColor(sf::Color(196, 42, 42));
        oMouth.setOutlineThickness(2.5f);
        window.draw(oMouth);
    }
    else
    {
        for (int i = 0; i <= 8; i++)
        {
            float a = (25.f + i * (130.f / 8.f)) * 3.14159265f / 180.f;
            sf::CircleShape dot(1.6f);
            dot.setOrigin({ 1.6f, 1.6f });
            dot.setFillColor(BlueprintInk);
            dot.setPosition({ cx + 11.f * std::cos(a), cy + 3.f + 10.f * std::sin(a) });
            window.draw(dot);
        }
    }
}

void drawTopBar(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f pointer)
{
    // 1. Top-center Title Ribbon Banner
    float ribW = 290.f;
    float ribH = 38.f;
    float ribX = Window_W / 2.f - ribW / 2.f;
    float ribY = 12.f;

    sf::RectangleShape tailL({ 24.f, 28.f });
    tailL.setPosition({ ribX - 16.f, ribY + 8.f });
    tailL.setFillColor(TanFrame);
    tailL.setOutlineColor(TanBorder);
    tailL.setOutlineThickness(2.f);
    window.draw(tailL);

    sf::RectangleShape tailR({ 24.f, 28.f });
    tailR.setPosition({ ribX + ribW - 8.f, ribY + 8.f });
    tailR.setFillColor(TanFrame);
    tailR.setOutlineColor(TanBorder);
    tailR.setOutlineThickness(2.f);
    window.draw(tailR);

    sf::RectangleShape ribbon({ ribW, ribH });
    ribbon.setPosition({ ribX, ribY });
    ribbon.setFillColor(sf::Color(246, 238, 218));
    ribbon.setOutlineColor(TanBorder);
    ribbon.setOutlineThickness(2.5f);
    window.draw(ribbon);

    drawStyledText(window, font, "MINESWEEPER", 24,
        DarkInk, DarkInk, 0.3f, Window_W / 2.f, ribY + ribH / 2.f - 2.f, true, true);

    // 2. Top-left Difficulty Selector Tabs
    const char* levelNames[3] = { "BEGINNER", "INTERMEDIATE", "EXPERT" };
    int activeLevel = (rows == 9) ? 0 : (cols == 16 ? 1 : 2);

    for (int i = 0; i < 3; i++)
    {
        sf::FloatRect r = levelTabRect(i);
        bool isActive = (i == activeLevel);
        bool isHovered = r.contains(pointer);

        sf::RectangleShape tab(r.size);
        tab.setPosition(r.position);
        tab.setFillColor(isActive ? sf::Color(228, 204, 156) :
            (isHovered ? sf::Color(250, 244, 228) : sf::Color(242, 234, 216)));
        tab.setOutlineColor(isActive ? sf::Color(112, 86, 54) : TanBorder);
        tab.setOutlineThickness(isActive ? 2.5f : 1.5f);
        window.draw(tab);

        drawStyledText(window, font, levelNames[i], 13,
            DarkInk, DarkInk, 0.f,
            r.position.x + r.size.x / 2.f, r.position.y + r.size.y / 2.f - 1.f,
            true, isActive);
    }

    // 3. Mobile/Touch-friendly Menu & Dig/Flag mode controls
    drawSmallHudButton(window, font, menuHudButtonRect(), "MENU", false,
        menuHudButtonRect().contains(pointer), BlueprintInk);
    drawSmallHudButton(window, font, digModeButtonRect(), "DIG", !flagMode,
        digModeButtonRect().contains(pointer), BlueprintInk);
    drawSmallHudButton(window, font, flagModeButtonRect(), "FLAG", flagMode,
        flagModeButtonRect().contains(pointer), sf::Color(186, 48, 42));

    // 4. Right-side Zoom controls (- / Fit / +)
    drawSmallHudButton(window, font, zoomOutButtonRect(), "-", false,
        zoomOutButtonRect().contains(pointer), BlueprintInk);
    int zoomPercent = (int)(boardZoom * 100.f + 0.5f);
    drawSmallHudButton(window, font, zoomFitButtonRect(), std::to_string(zoomPercent) + "%", false,
        zoomFitButtonRect().contains(pointer), BlueprintInk);
    drawSmallHudButton(window, font, zoomInButtonRect(), "+", false,
        zoomInButtonRect().contains(pointer), BlueprintInk);

    // 5. Mines & Timer Counters flanking the Smiley Button
    int minesLeft = totalMines - flagsPlaced;
    drawPaperCounter(window, font, Window_W / 2.f - 210.f, 60.f,
        "MINES", formatCounter(minesLeft), true);
    drawPaperCounter(window, font, Window_W / 2.f + 58.f, 60.f,
        "TIME", formatCounter(secondsElapsed), false);

    // 6. Center Smiley Button
    drawBlueprintSmiley(window, smileyButtonRect().contains(pointer));

}

void drawBoard(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f pointer)
{
    int cell = getCellSize();
    float bx = getBoardX();
    float by = getBoardY();
    float bw = (float)(cols * cell);
    float bh = (float)(rows * cell);
    float pad = 14.f;

    sf::RectangleShape shadow({ bw + pad * 2.f, bh + pad * 2.f });
    shadow.setPosition({ bx - pad + 6.f, by - pad + 6.f });
    shadow.setFillColor(sf::Color(175, 162, 140, 120));
    window.draw(shadow);

    sf::RectangleShape frame({ bw + pad * 2.f, bh + pad * 2.f });
    frame.setPosition({ bx - pad, by - pad });
    frame.setFillColor(TanFrame);
    frame.setOutlineColor(TanBorder);
    frame.setOutlineThickness(3.f);
    window.draw(frame);

    float corners[4][2] = {
        { bx - pad + 7.f,      by - pad + 7.f },
        { bx + bw + pad - 7.f, by - pad + 7.f },
        { bx - pad + 7.f,      by + bh + pad - 7.f },
        { bx + bw + pad - 7.f, by + bh + pad - 7.f }
    };
    for (int i = 0; i < 4; i++)
    {
        sf::CircleShape rivet(3.5f);
        rivet.setOrigin({ 3.5f, 3.5f });
        rivet.setPosition({ corners[i][0], corners[i][1] });
        rivet.setFillColor(sf::Color(196, 174, 136));
        rivet.setOutlineColor(TanBorder);
        rivet.setOutlineThickness(1.f);
        window.draw(rivet);
    }

    sf::RectangleShape gridBorder({ bw + 4.f, bh + 4.f });
    gridBorder.setPosition({ bx - 2.f, by - 2.f });
    gridBorder.setFillColor(sf::Color(190, 178, 156));
    gridBorder.setOutlineColor(TanBorder);
    gridBorder.setOutlineThickness(1.5f);
    window.draw(gridBorder);

    unsigned int numFontSize = (unsigned int)(cell * 0.56f);

    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < cols; c++)
        {
            float x = bx + (float)(c * cell);
            float y = by + (float)(r * cell);
            float tileSize = (float)cell - 2.f;

            sf::FloatRect tileRect({ x + 1.f, y + 1.f }, { tileSize, tileSize });
            bool hovered = (gameState == playing && !isRevealed[r][c] && tileRect.contains(pointer));
            bool showMine = (gameState == lost && isMine[r][c] && !isFlagged[r][c]);
            bool wrongFlag = (gameState == lost && !isMine[r][c] && isFlagged[r][c]);
            bool exploded = (r == explodedRow && c == explodedCol);

            sf::RectangleShape square({ tileSize, tileSize });
            square.setPosition({ x + 1.f, y + 1.f });

            if (exploded)
            {
                square.setFillColor(sf::Color(235, 92, 82));
            }
            else if (wrongFlag)
            {
                square.setFillColor(sf::Color(245, 210, 206));
            }
            else if (isRevealed[r][c] || showMine)
            {
                square.setFillColor(TileOpen);
            }
            else
            {
                square.setFillColor(hovered ? TileHover : TileHidden);
            }
            window.draw(square);

            if (!isRevealed[r][c] && !showMine && !exploded && !wrongFlag)
            {
                float bevel = 3.f;
                sf::RectangleShape topEdge({ tileSize, bevel });
                topEdge.setFillColor(sf::Color(255, 253, 248));
                topEdge.setPosition({ x + 1.f, y + 1.f });
                window.draw(topEdge);

                sf::RectangleShape leftEdge({ bevel, tileSize });
                leftEdge.setFillColor(sf::Color(255, 253, 248));
                leftEdge.setPosition({ x + 1.f, y + 1.f });
                window.draw(leftEdge);

                sf::RectangleShape bottomEdge({ tileSize, bevel });
                bottomEdge.setFillColor(sf::Color(186, 176, 156));
                bottomEdge.setPosition({ x + 1.f, y + 1.f + tileSize - bevel });
                window.draw(bottomEdge);

                sf::RectangleShape rightEdge({ bevel, tileSize });
                rightEdge.setFillColor(sf::Color(186, 176, 156));
                rightEdge.setPosition({ x + 1.f + tileSize - bevel, y + 1.f });
                window.draw(rightEdge);
            }
            else
            {
                square.setFillColor(sf::Color::Transparent);
                square.setOutlineColor(sf::Color(202, 192, 172));
                square.setOutlineThickness(1.f);
                window.draw(square);
            }

            float centreX = x + cell / 2.f;
            float centreY = y + cell / 2.f;

            if (showMine || exploded)
            {
                drawMine(window, centreX, centreY, cell * 0.22f, DarkInk);
            }
            else if (wrongFlag)
            {
                drawFlag(window, centreX, centreY, cell * 0.62f);
                sf::RectangleShape slash({ cell * 0.68f, 3.5f });
                slash.setOrigin({ cell * 0.34f, 1.75f });
                slash.setPosition({ centreX, centreY });
                slash.setFillColor(sf::Color(168, 32, 28));
                slash.setRotation(sf::degrees(45.f));
                window.draw(slash);
                slash.setRotation(sf::degrees(-45.f));
                window.draw(slash);
            }
            else if (isFlagged[r][c])
            {
                drawFlag(window, centreX, centreY, cell * 0.62f);
            }
            else if (isRevealed[r][c] && neighbourCount[r][c] > 0)
            {
                drawStyledText(window, font, std::to_string(neighbourCount[r][c]), numFontSize,
                    numberColors[neighbourCount[r][c]], numberColors[neighbourCount[r][c]],
                    0.f, centreX, centreY - 2.f, true, true);
            }

            // Visual ring while holding a tile on mobile to place a flag
            if (touchActive && !touchDragged && !longPressFired &&
                r == touchRow && c == touchCol && !isRevealed[r][c])
            {
                float progress = touchClock.getElapsedTime().asSeconds() / LongPressSeconds;
                if (progress > 1.f) progress = 1.f;
                float ringR = (cell * 0.38f) * progress;
                sf::CircleShape ring(ringR);
                ring.setOrigin({ ringR, ringR });
                ring.setPosition({ centreX, centreY });
                ring.setFillColor(sf::Color::Transparent);
                ring.setOutlineColor(sf::Color(186, 48, 42));
                ring.setOutlineThickness(3.f);
                window.draw(ring);
            }
        }
    }
}

// Large centered Win / Lose banner displayed over the middle of the board
void drawEndBanner(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f pointer)
{
    if (gameState != won && gameState != lost)
    {
        return;
    }

    // Soft veil over the play area so the centered banner stands out clearly
    sf::RectangleShape veil({ (float)Window_W - 28.f, (float)(Window_H - TopBar - Bottom) });
    veil.setPosition({ 14.f, (float)TopBar });
    veil.setFillColor(sf::Color(52, 44, 36, 75));
    window.draw(veil);

    sf::FloatRect card = endBannerRect();
    bool isWin = (gameState == won);

    sf::Color fillCol = isWin ? sf::Color(225, 244, 224) : sf::Color(252, 226, 222);
    sf::Color borderCol = isWin ? sf::Color(46, 130, 66) : sf::Color(186, 48, 42);
    sf::Color titleCol = isWin ? sf::Color(28, 102, 46) : sf::Color(168, 32, 28);

    // Drop shadow
    sf::RectangleShape shadow(card.size);
    shadow.setPosition({ card.position.x + 7.f, card.position.y + 8.f });
    shadow.setFillColor(sf::Color(40, 32, 24, 105));
    window.draw(shadow);

    // Main banner card
    sf::RectangleShape box(card.size);
    box.setPosition(card.position);
    box.setFillColor(fillCol);
    box.setOutlineColor(borderCol);
    box.setOutlineThickness(4.5f);
    window.draw(box);

    // Subtle inner frame for Warm Paper & Blueprint polish
    sf::RectangleShape inner({ card.size.x - 16.f, card.size.y - 16.f });
    inner.setPosition({ card.position.x + 8.f, card.position.y + 8.f });
    inner.setFillColor(sf::Color::Transparent);
    inner.setOutlineColor(isWin ? sf::Color(148, 198, 152) : sf::Color(224, 162, 156));
    inner.setOutlineThickness(1.5f);
    window.draw(inner);

    float cx = card.position.x + card.size.x / 2.f;

    // Large bold headline
    std::string heading = isWin ? "YOU WIN!" : "YOU LOST!";
    drawStyledText(window, font, heading, 58, titleCol, titleCol, 1.f,
        cx, card.position.y + 62.f, true, true);

    // Subtitle with time / retry hint
    std::string subtitle = isWin
        ? ("BOARD CLEARED  -  Time: " + formatCounter(secondsElapsed) + "s")
        : "MINE HIT  -  Tap Smiley or press R to retry";
    drawStyledText(window, font, subtitle, 19, DarkInk, DarkInk, 0.f,
        cx, card.position.y + 118.f, true, true);

    // Centered Play Again / Try Again button
    sf::FloatRect btnRect = endBannerButtonRect();
    bool btnHovered = btnRect.contains(pointer);

    sf::RectangleShape btnShadow(btnRect.size);
    btnShadow.setPosition({ btnRect.position.x + 3.f, btnRect.position.y + 3.f });
    btnShadow.setFillColor(sf::Color(52, 44, 36, 75));
    window.draw(btnShadow);

    sf::RectangleShape btn(btnRect.size);
    btn.setPosition(btnRect.position);
    if (isWin)
    {
        btn.setFillColor(btnHovered ? sf::Color(238, 232, 206) : sf::Color(226, 211, 182));
        btn.setOutlineColor(sf::Color(46, 130, 66));
    }
    else
    {
        btn.setFillColor(btnHovered ? sf::Color(255, 248, 242) : sf::Color(250, 238, 234));
        btn.setOutlineColor(sf::Color(186, 48, 42));
    }
    btn.setOutlineThickness(3.f);
    window.draw(btn);

    std::string btnText = isWin ? "PLAY AGAIN (R)" : "TRY AGAIN (R)";
    drawStyledText(window, font, btnText, 19, isWin ? DarkInk : titleCol,
        isWin ? DarkInk : titleCol, 0.f,
        btnRect.position.x + btnRect.size.x / 2.f,
        btnRect.position.y + btnRect.size.y / 2.f - 2.f, true, true);
}

// ============================================================
// 7. Title Screen & How To Play Screen
// ============================================================

void drawTitle(sf::RenderWindow& window, const sf::Font& font,
    const std::string& message, unsigned int size, float x, float y)
{
    sf::Color shadow(60, 30, 10);
    drawStyledText(window, font, message, size, shadow, shadow, 4.f, x + 4.f, y + 6.f, true, true);
    drawStyledText(window, font, message, size, GoldFill, GoldOutline, 4.f, x, y, true, true);
}

void drawBackground(sf::RenderWindow& window)
{
    window.clear(sf::Color(232, 236, 241));

    const float step = 75.f;
    sf::RectangleShape line;
    line.setFillColor(sf::Color(208, 214, 222));

    line.setSize({ 2.f, (float)Window_H });
    for (float x = 0.f; x < (float)Window_W; x += step)
    {
        line.setPosition({ x, 0.f });
        window.draw(line);
    }

    line.setSize({ (float)Window_W, 2.f });
    for (float y = 0.f; y < (float)Window_H; y += step)
    {
        line.setPosition({ 0.f, y });
        window.draw(line);
    }
}

void drawPanel(sf::RenderWindow& window, sf::FloatRect area)
{
    sf::RectangleShape box(area.size);
    box.setPosition(area.position);
    box.setFillColor(sf::Color(238, 240, 243));
    box.setOutlineColor(sf::Color(185, 189, 196));
    box.setOutlineThickness(6.f);
    window.draw(box);
}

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

    sf::RectangleShape mouth({ size * 0.3f, size * 0.05f });
    mouth.setFillColor(sf::Color::Black);
    mouth.setOrigin({ size * 0.15f, size * 0.025f });
    mouth.setPosition({ cx, cy + size * 0.17f });
    window.draw(mouth);
}

void drawDecorations(sf::RenderWindow& window, const sf::Font& font, bool menu)
{
    float sx = Window_W / 1344.f;
    float sy = Window_H / 756.f;
    sf::Color grey(110, 110, 110);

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
            tile.setFillColor(exploded ? sf::Color(230, 20, 20) :
                (open ? sf::Color(236, 236, 236) : sf::Color(192, 192, 192)));
            window.draw(tile);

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

sf::FloatRect refRect(float x1, float y1, float x2, float y2)
{
    float sx = Window_W / 1344.f;
    float sy = Window_H / 756.f;
    return sf::FloatRect({ x1 * sx, y1 * sy }, { (x2 - x1) * sx, (y2 - y1) * sy });
}

sf::FloatRect menuButtonRect(int index)
{
    float tops[3] = { 275.f, 388.f, 500.f };
    return refRect(838.f, tops[index], 1186.f, tops[index] + 92.f);
}

sf::FloatRect backButtonRect()
{
    return refRect(565.f, 648.f, 778.f, 720.f);
}

void drawButton(sf::RenderWindow& window, const sf::Font& font, sf::FloatRect area,
    const std::string& label, bool hovered, int arrow)
{
    sf::RectangleShape box(area.size);
    box.setPosition(area.position);
    box.setFillColor(hovered ? sf::Color(222, 226, 232) : sf::Color(192, 196, 202));
    box.setOutlineColor(sf::Color(95, 100, 108));
    box.setOutlineThickness(3.f);
    window.draw(box);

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

        cx += area.size.x * 0.05f;
    }

    drawStyledText(window, font, label, (unsigned int)(area.size.y * 0.4f),
        GoldFill, GoldOutline, 2.5f, cx, cy - 2.f, true, true);
}

void drawPictureBackground(sf::RenderWindow& window, const sf::Texture& texture)
{
    sf::Sprite sprite(texture);
    sprite.setScale({ Window_W / (float)texture.getSize().x,
                      Window_H / (float)texture.getSize().y });
    window.draw(sprite);
}

void drawHoverGlow(sf::RenderWindow& window, sf::FloatRect area, sf::Vector2f pointer)
{
    if (!area.contains(pointer))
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

void drawMenuScreen(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f pointer)
{
    const float W = (float)Window_W;
    const float H = (float)Window_H;

    drawBackground(window);
    drawDecorations(window, font, true);

    drawTitle(window, font, "MINESWEEPER", (unsigned int)(H * 0.11f), W / 2.f, H * 0.13f);
    drawStyledText(window, font, "SEMESTER PROJECT", (unsigned int)(H * 0.042f),
        GoldFill, GoldOutline, 2.5f, W / 2.f, H * 0.235f, true, true);

    sf::RectangleShape rule({ W * 0.09f, 2.f });
    rule.setFillColor(sf::Color(160, 165, 172));
    rule.setPosition({ W * 0.265f, H * 0.235f });
    window.draw(rule);
    rule.setPosition({ W * 0.645f, H * 0.235f });
    window.draw(rule);

    drawPreviewBoard(window, font, W * 0.168f, H * 0.307f, W * 0.3f);
    drawPanel(window, sf::FloatRect({ W * 0.595f, H * 0.307f }, { W * 0.314f, H * 0.533f }));

    drawButton(window, font, menuButtonRect(0), "START GAME", menuButtonRect(0).contains(pointer), 1);
    drawButton(window, font, menuButtonRect(1), "HOW TO PLAY", menuButtonRect(1).contains(pointer), 0);
    drawButton(window, font, menuButtonRect(2), "QUIT", menuButtonRect(2).contains(pointer), 0);
}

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

    drawStyledText(window, font, label, 16, sf::Color(40, 40, 40), sf::Color(40, 40, 40), 0.f,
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

void drawHowToScreen(sf::RenderWindow& window, const sf::Font& font, sf::Vector2f pointer)
{
    const float W = (float)Window_W;
    const float H = (float)Window_H;

    drawBackground(window);
    drawDecorations(window, font, false);

    drawTitle(window, font, "HOW TO PLAY", (unsigned int)(H * 0.11f), W / 2.f, H * 0.135f);
    drawStyledText(window, font, "LAPTOP & MOBILE INSTRUCTIONS", (unsigned int)(H * 0.042f),
        GoldFill, GoldOutline, 2.5f, W / 2.f, H * 0.235f, true, true);

    sf::FloatRect panel({ W * 0.167f, H * 0.31f }, { W * 0.666f, H * 0.51f });
    drawPanel(window, panel);

    float left = panel.position.x + W * 0.03f;
    float top = panel.position.y;
    sf::Color ink(30, 30, 30);

    drawStyledText(window, font, "Goal: Reveal every safe square without clicking or tapping a mine.", 26,
        ink, ink, 0.5f, left, top + H * 0.03f, false, true);

    const unsigned int rowText = 22;
    float textX = left + 135.f;
    float rowH = H * 0.056f;
    float firstY = top + H * 0.115f;

    const char* lines[7] = {
        "Left click / Tap: reveal square (or chord a number)",
        "Right click / Hold / Flag mode: place or remove a flag",
        "Numbers: how many mines touch that square",
        "Your first click or tap is always safe.",
        "R or Smiley: restart  |  -/Fit/+: zoom  |  Drag: pan",
        "1 / 2 / 3 or HUD tabs: change difficulty",
        "M / Esc / Menu button: back to the main menu"
    };

    for (int i = 0; i < 7; i++)
    {
        float y = firstY + i * rowH;
        float cy = y + rowText * 0.65f;
        float ix = left + 16.f;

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
            drawKeycap(window, font, "R / +/-", left, cy, 92.f);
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

    float boardSize = W * 0.145f;
    drawPreviewBoard(window, font,
        panel.position.x + panel.size.x - W * 0.025f - boardSize,
        panel.position.y + H * 0.145f, boardSize);

    drawButton(window, font, backButtonRect(), "BACK", backButtonRect().contains(pointer), -1);
}

// ============================================================
// 8. Input Handlers (Mouse, Touch, & Keyboard)
// ============================================================

// Shared handler for UI buttons on Menu, How-To, and Game HUD.
// Returns true if a button was clicked/tapped.
bool handleUiTap(sf::RenderWindow& window, sf::Vector2f pos)
{
    if (currentScreen == screenMenu)
    {
        if (menuButtonRect(0).contains(pos))
        {
            startNewGame(rows, cols, totalMines);
            currentScreen = screenGame;
            return true;
        }
        if (menuButtonRect(1).contains(pos))
        {
            currentScreen = screenHowTo;
            return true;
        }
        if (menuButtonRect(2).contains(pos))
        {
            window.close();
            return true;
        }
        return false;
    }

    if (currentScreen == screenHowTo)
    {
        if (backButtonRect().contains(pos))
        {
            currentScreen = screenMenu;
            return true;
        }
        return false;
    }

    // Centered Win / Lose banner restart button
    if ((gameState == won || gameState == lost) && endBannerButtonRect().contains(pos))
    {
        startNewGame(rows, cols, totalMines);
        return true;
    }

    // In-game HUD buttons
    if (levelTabRect(0).contains(pos))
    {
        startNewGame(9, 9, 10);
        return true;
    }
    if (levelTabRect(1).contains(pos))
    {
        startNewGame(16, 16, 40);
        return true;
    }
    if (levelTabRect(2).contains(pos))
    {
        startNewGame(16, 30, 99);
        return true;
    }
    if (smileyButtonRect().contains(pos))
    {
        startNewGame(rows, cols, totalMines);
        return true;
    }
    if (menuHudButtonRect().contains(pos))
    {
        currentScreen = screenMenu;
        return true;
    }
    if (digModeButtonRect().contains(pos))
    {
        flagMode = false;
        return true;
    }
    if (flagModeButtonRect().contains(pos))
    {
        flagMode = true;
        return true;
    }
    if (zoomOutButtonRect().contains(pos))
    {
        boardZoom -= ZoomStep;
        if (boardZoom < MinZoom) boardZoom = MinZoom;
        clampPan();
        return true;
    }
    if (zoomFitButtonRect().contains(pos))
    {
        resetZoomAndPan();
        return true;
    }
    if (zoomInButtonRect().contains(pos))
    {
        boardZoom += ZoomStep;
        if (boardZoom > MaxZoom) boardZoom = MaxZoom;
        clampPan();
        return true;
    }

    return false;
}

void handleMousePressed(sf::RenderWindow& window, const sf::Event::MouseButtonPressed& mouse)
{
    sf::Vector2f pos = toLogicalPos(window, mouse.position);

    if (mouse.button == sf::Mouse::Button::Left)
    {
        if (handleUiTap(window, pos))
        {
            return;
        }

        if (currentScreen == screenGame)
        {
            int r = -1, c = -1;
            if (getBoardCellAt(pos, r, c))
            {
                if (flagMode && !isRevealed[r][c])
                {
                    handleFlagAction(r, c);
                }
                else
                {
                    handleRevealAction(r, c);
                }
            }
        }
    }
    else if (mouse.button == sf::Mouse::Button::Right && currentScreen == screenGame)
    {
        int r = -1, c = -1;
        if (getBoardCellAt(pos, r, c))
        {
            handleFlagAction(r, c);
        }
    }
}

void handleTouchBegan(sf::RenderWindow& window, const sf::Event::TouchBegan& touch)
{
    if (touchActive)
    {
        return; // track one finger cleanly at a time
    }

    sf::Vector2f pos = toLogicalPos(window, touch.position);

    // Check HUD/Menu buttons right away for instant tap response
    if (handleUiTap(window, pos))
    {
        return;
    }

    if (currentScreen != screenGame)
    {
        return;
    }

    touchActive = true;
    activeFinger = touch.finger;
    touchStartPos = pos;
    touchLastPos = pos;
    touchDragged = false;
    longPressFired = false;
    touchClock.restart();

    if (!getBoardCellAt(pos, touchRow, touchCol))
    {
        touchRow = -1;
        touchCol = -1;
    }
}

void handleTouchMoved(sf::RenderWindow& window, const sf::Event::TouchMoved& touch)
{
    if (!touchActive || touch.finger != activeFinger)
    {
        return;
    }

    sf::Vector2f pos = toLogicalPos(window, touch.position);
    float dxTotal = pos.x - touchStartPos.x;
    float dyTotal = pos.y - touchStartPos.y;
    float dist = std::sqrt(dxTotal * dxTotal + dyTotal * dyTotal);

    if (dist > DragCancelPixels)
    {
        touchDragged = true;
    }

    if (touchDragged)
    {
        panX += pos.x - touchLastPos.x;
        panY += pos.y - touchLastPos.y;
        clampPan();
    }

    touchLastPos = pos;
}

void handleTouchEnded(const sf::Event::TouchEnded& touch)
{
    if (!touchActive || touch.finger != activeFinger)
    {
        return;
    }

    if (currentScreen == screenGame && !touchDragged && !longPressFired &&
        isInsideBoard(touchRow, touchCol))
    {
        if (flagMode && !isRevealed[touchRow][touchCol])
        {
            handleFlagAction(touchRow, touchCol);
        }
        else
        {
            handleRevealAction(touchRow, touchCol);
        }
    }

    touchActive = false;
    touchDragged = false;
    longPressFired = false;
    touchRow = -1;
    touchCol = -1;
}

void handleKeyPressed(const sf::Event::KeyPressed& key)
{
    if (currentScreen == screenMenu)
    {
        if (key.code == sf::Keyboard::Key::Enter)
        {
            startNewGame(rows, cols, totalMines);
            currentScreen = screenGame;
        }
    }
    else if (currentScreen == screenHowTo)
    {
        if (key.code == sf::Keyboard::Key::Escape ||
            key.code == sf::Keyboard::Key::M ||
            key.code == sf::Keyboard::Key::Backspace)
        {
            currentScreen = screenMenu;
        }
    }
    else
    {
        if (key.code == sf::Keyboard::Key::Num1)
        {
            startNewGame(9, 9, 10);
        }
        else if (key.code == sf::Keyboard::Key::Num2)
        {
            startNewGame(16, 16, 40);
        }
        else if (key.code == sf::Keyboard::Key::Num3)
        {
            startNewGame(16, 30, 99);
        }
        else if (key.code == sf::Keyboard::Key::F)
        {
            flagMode = !flagMode;
        }
        else if (key.code == sf::Keyboard::Key::R)
        {
            startNewGame(rows, cols, totalMines);
        }
        else if (key.code == sf::Keyboard::Key::M ||
            key.code == sf::Keyboard::Key::Escape)
        {
            currentScreen = screenMenu;
        }
    }
}

// ============================================================
// 9. Main Program Loop
// ============================================================

int main()
{
    srand((unsigned int)time(0));

    sf::RenderWindow window(sf::VideoMode({ Window_W, Window_H }), "Minesweeper",
        sf::Style::Default);
    window.setFramerateLimit(60);
    updateView(window.getSize().x, window.getSize().y);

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
            << "and change fontPaths[0] to \"arial.ttf\"." << std::endl;
        return 1;
    }

    bool titleOk = titleTexture.loadFromFile("title.png");
    bool howToOk = howToTexture.loadFromFile("howto.png");
    imagesLoaded = titleOk && howToOk;
    if (!imagesLoaded)
    {
        std::cout << "title.png / howto.png not found, using drawn screens instead." << std::endl;
    }

    startNewGame(9, 9, 10);
    currentScreen = screenMenu;

    while (window.isOpen())
    {
        while (const std::optional event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }
            else if (const auto* resized = event->getIf<sf::Event::Resized>())
            {
                updateView(resized->size.x, resized->size.y);
            }
            else if (const auto* mouse = event->getIf<sf::Event::MouseButtonPressed>())
            {
                handleMousePressed(window, *mouse);
            }
            else if (const auto* touchB = event->getIf<sf::Event::TouchBegan>())
            {
                handleTouchBegan(window, *touchB);
            }
            else if (const auto* touchM = event->getIf<sf::Event::TouchMoved>())
            {
                handleTouchMoved(window, *touchM);
            }
            else if (const auto* touchE = event->getIf<sf::Event::TouchEnded>())
            {
                handleTouchEnded(*touchE);
            }
            else if (const auto* key = event->getIf<sf::Event::KeyPressed>())
            {
                handleKeyPressed(*key);
            }
        }

        // Long-press on mobile places/removes a flag without needing right-click
        if (currentScreen == screenGame && touchActive && !touchDragged && !longPressFired &&
            isInsideBoard(touchRow, touchCol) && !isRevealed[touchRow][touchCol] &&
            touchClock.getElapsedTime().asSeconds() >= LongPressSeconds)
        {
            handleFlagAction(touchRow, touchCol);
            longPressFired = true;
        }

        if (currentScreen == screenGame && timerRunning)
        {
            secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();
        }

        window.setView(gameView);
        sf::Vector2f pointerPos = toLogicalPos(window, sf::Mouse::getPosition(window));

        if (currentScreen == screenMenu)
        {
            if (imagesLoaded)
            {
                drawPictureBackground(window, titleTexture);
                for (int i = 0; i < 3; i++)
                {
                    drawHoverGlow(window, menuButtonRect(i), pointerPos);
                }
            }
            else
            {
                drawMenuScreen(window, font, pointerPos);
            }
        }
        else if (currentScreen == screenHowTo)
        {
            if (imagesLoaded)
            {
                drawPictureBackground(window, howToTexture);
                drawHoverGlow(window, backButtonRect(), pointerPos);
            }
            else
            {
                drawHowToScreen(window, font, pointerPos);
            }
        }
        else
        {
            drawBlueprintBackground(window);
            drawTopBar(window, font, pointerPos);
            drawBoard(window, font, pointerPos);
            drawEndBanner(window, font, pointerPos);

            sf::RectangleShape footer({ 1020.f, 28.f });
            footer.setOrigin({ 510.f, 14.f });
            footer.setPosition({ Window_W / 2.f, (float)(Window_H - 22) });
            footer.setFillColor(sf::Color(242, 234, 216, 230));
            footer.setOutlineColor(TanBorder);
            footer.setOutlineThickness(1.5f);
            window.draw(footer);

            drawText(window, font,
                "Click/Tap: reveal  |  Right-click / Hold / FLAG mode: flag  |  -/Fit/+: zoom  |  Drag: pan  |  1/2/3: level  |  R: restart",
                14, DarkInk, Window_W / 2.f, (float)(Window_H - 28), true);
        }

        window.display();
    }

    return 0;
}
