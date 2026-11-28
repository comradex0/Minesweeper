// Minesweeper (SFML 3)
// Controls: left click = reveal, right click = flag, 1/2/3 = difficulty, R = restart.

#include <SFML/Graphics.hpp>
#include <optional>            // pollEvent() returns std::optional in SFML 3
#include <string>
#include <cstdlib>             // rand, srand
#include <ctime>               // time, used to seed rand
#include <iostream>            

// ---- Constants ----

// Largest board (Expert); the arrays are sized to this
const int Max_Rows = 16;
const int Max_Cols = 30;

// Layout in pixels
const int Cell = 30;     // square size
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

// ---- Game data ----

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

// ---- Game logic ----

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


// Opens (row, col). If it has no adjacent mines, keeps opening the squares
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

// ---- Drawing ----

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
            bool showMine = (gameState == lost &&  isMine[r][c] && !isFlagged[r][c]);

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
                drawText(window, font, "F", 20, sf::Color(220, 0, 0),
                    centreX, centreY - 2.f, true);
            }
            else if (isRevealed[r][c] && neighbourCount[r][c] > 0)
            {
                drawText(window, font, std::to_string(neighbourCount[r][c]), 20,
                    numberColors[neighbourCount[r][c]],
                    centreX, centreY - 2.f, true);
            }
        }
    }
}

// ---- Main ----

int main()
{
    // Seed rand so mines differ between runs
    srand((unsigned int)time(nullptr));

    sf::RenderWindow window(sf::VideoMode({ Window_W, Window_H }), "Minesweeper");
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

    // Start on Beginner
    startNewGame(9, 9, 10);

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

            // Difficulty and restart keys
            if (const auto* key = event->getIf<sf::Event::KeyPressed>())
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
            }
        }

        if (timerRunning)
        {
            secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();
        }

        // Render
        window.clear(sf::Color(40, 40, 40));

        drawTopBar(window, font);
        drawBoard(window, font);

        drawText(window, font,
            "Left click: reveal   Right click: flag   1/2/3: difficulty   R: restart",
            16, sf::Color(200, 200, 200),
            Window_W / 2.f, (float)(Window_H - 15), true);

        window.display();
    }

    return 0;
}