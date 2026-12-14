// Minesweeper (SFML 3) with title screen and how-to-play screen
// Game controls: left click = reveal, right click = flag, 1/2/3 = difficulty, R = restart,
//                M or Esc = back to the main menu.

#include <SFML/Graphics.hpp>
#include <optional>            // pollEvent() returns std::optional in SFML 3
#include <string>
#include <cstdlib>             // rand, srand
#include <ctime>               // time, used to seed rand
#include <cmath>               // cos, sin (used to draw the star)
#include <iostream>

// Constants

// Largest board (Expert); the arrays are sized to this
const int Max_Rows = 16;
const int Max_Cols = 30;

// Layout in pixels
const int Cell = 50;                            // square size 
const unsigned int CellFont = Cell * 2 / 3;     // number/flag text size, scales with Cell
const int Margin = 20;   // padding left and right of the grid
const int TopBar = 60;   // header: mines left, timer, status message
const int Bottom = 30;   // footer: help text

// The window fits the largest board, so every difficulty uses the same size
const unsigned int Window_W = Max_Cols * Cell + 2 * Margin;
const unsigned int Window_H = TopBar + Max_Rows * Cell + Bottom;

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

// Game variables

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

// Game logic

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

//Drawing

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

// Draws the mines-left counter, the timer and the win/lose message.
void drawTopBar(sf::RenderWindow& window, const sf::Font& font)
{
    // Negative if more flags than mines are placed
    int minesLeft = totalMines - flagsPlaced;

    drawText(window, font, "Mines: " + std::to_string(minesLeft), 24,
        sf::Color::White, (float)Margin, 15.f, false);

    drawText(window, font, "Time: " + std::to_string(secondsElapsed), 24,
        sf::Color::White, (float)(Window_W - Margin - 110), 15.f, false);

    // Status message
    if (gameState == won)
    {
        drawText(window, font, "YOU WIN!  Press R to play again", 24,
            sf::Color(80, 255, 80), Window_W / 2.f, 28.f, true);
    }
    else if (gameState == lost)
    {
        drawText(window, font, "BOOM! You lost.  Press R to retry", 24,
            sf::Color(255, 90, 90), Window_W / 2.f, 28.f, true);
    }
}

// Draws every square of the grid according to its state.
void drawBoard(sf::RenderWindow& window, const sf::Font& font)
{
    // Shapes reused for every square. The 2px reduction leaves gaps that form the grid lines.
    sf::RectangleShape square(sf::Vector2f(Cell - 2.f, Cell - 2.f));
    sf::CircleShape mineShape(Cell / 4.f);
    mineShape.setFillColor(sf::Color::Black);

    for (int r = 0; r < rows; r++)
    {
        for (int c = 0; c < cols; c++)
        {
            // Top-left pixel of this square
            float x = (float)(Margin + c * Cell);
            float y = (float)(TopBar + r * Cell);

            // After a loss, unflagged mines are shown
            bool showMine = (gameState == lost && isMine[r][c] && !isFlagged[r][c]);

            // Background colour
            if (r == explodedRow && c == explodedCol)
            {
                square.setFillColor(sf::Color(255, 60, 60));     // clicked mine: red
            }
            else if (isRevealed[r][c] || showMine)
            {
                square.setFillColor(sf::Color(220, 220, 220));   // open: light grey
            }
            else
            {
                square.setFillColor(sf::Color(150, 150, 150));   // hidden: dark grey
            }

            square.setPosition({ x, y });
            window.draw(square);

            // Centre of the square, for the contents
            float centreX = x + (Cell - 2.f) / 2.f;
            float centreY = y + (Cell - 2.f) / 2.f;

            // Contents: mine, flag or number (open squares with 0 stay blank)
            if (showMine || (r == explodedRow && c == explodedCol))
            {
                mineShape.setPosition({ centreX - Cell / 4.f, centreY - Cell / 4.f });
                window.draw(mineShape);
            }
            else if (isFlagged[r][c])
            {
                drawText(window, font, "F", CellFont, sf::Color(220, 0, 0),
                    centreX, centreY - 2.f, true);
            }
            else if (isRevealed[r][c] && neighbourCount[r][c] > 0)
            {
                drawText(window, font, std::to_string(neighbourCount[r][c]), CellFont,
                    numberColors[neighbourCount[r][c]],
                    centreX, centreY - 2.f, true);
            }
        }
    }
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

// Main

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
                    // Ignore clicks above or left of the grid (negative offsets would round to 0)
                    if (mouseX >= Margin && mouseY >= TopBar)
                    {
                        // Pixel position to grid cell
                        int col = (mouseX - Margin) / Cell;
                        int row = (mouseY - TopBar) / Cell;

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

        if (currentScreen == screenGame && timerRunning)
        {
            secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();
        }

        // Mouse position for button hover effects
        sf::Vector2i mousePixel = sf::Mouse::getPosition(window);
        sf::Vector2f mousePos((float)mousePixel.x, (float)mousePixel.y);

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

            drawTopBar(window, font);
            drawBoard(window, font);

            drawText(window, font,
                "Left click: reveal   Right click: flag   1/2/3: difficulty   R: restart   M/Esc: menu",
                16, sf::Color(200, 200, 200),
                Window_W / 2.f, (float)(Window_H - 15), true);
        }

        window.display();
    }

    return 0;
}
