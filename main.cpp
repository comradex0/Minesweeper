// Minesweeper (SFML 3) with start menu, difficulty page and help page
// Menus: click the buttons. Enter = start, Esc = back.
// Game:  left click = reveal, right click = flag, 1/2/3 = difficulty, R = restart, M or Esc = menu.

#include <SFML/Graphics.hpp>
#include <optional>            // pollEvent() returns std::optional in SFML 3
#include <string>
#include <cstdlib>             // rand, srand
#include <ctime>               // time, used to seed rand
#include <iostream>

// Constants

// Largest board (Expert); the arrays are sized to this
const int Max_Rows = 16;
const int Max_Cols = 30;

// Layout in pixels
const int Cell = 30;     // square size
const int Margin = 20;   // padding left and right of the grid
const int TopBar = 60;   // header: mines left, timer, status message
const int Bottom = 30;   // footer: help text

// The window fits the largest board, so every screen uses the same size
const unsigned int Window_W = Max_Cols * Cell + 2 * Margin;
const unsigned int Window_H = TopBar + Max_Rows * Cell + Bottom;

// Game states
const int playing = 0;
const int won = 1;
const int lost = 2;

// Screens
const int screenMenu = 0;
const int screenDifficulty = 1;
const int screenHelp = 2;
const int screenGame = 3;

// Difficulty levels (the mines array is sorted so binary search can be used on it)
const int Levels = 3;
const std::string levelNames[Levels] = { "Beginner", "Intermediate", "Expert" };
const int levelRows[Levels]  = { 9, 16, 16 };
const int levelCols[Levels]  = { 9, 16, 30 };
const int levelMines[Levels] = { 10, 40, 99 };   // sorted, smallest to largest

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
int offsetX = Margin;        // left edge of the grid, set so the board is centred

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

// Best time (seconds) for each level, 0 means no win yet
int bestTime[Levels] = { 0, 0, 0 };

// Current screen
int currentScreen = screenMenu;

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

// Menu colours
const sf::Color bgColor(22, 28, 44);
const sf::Color panelColor(34, 42, 64);
const sf::Color accentColor(70, 130, 200);
const sf::Color accentHover(100, 160, 230);
const sf::Color goldColor(230, 190, 90);

// Buttons

struct Button
{
    float x, y, w, h;      // top-left corner and size
    std::string label;
};

Button menuButtons[3];     // Start Game, How to Play, Quit
Button levelButtons[4];    // Beginner, Intermediate, Expert, Back
Button helpButtons[1];     // Back

// Decorative mini board shown on the start page (2D array)
// -1 = mine, 0 = empty open, 1-8 = number, 9 = hidden
const int DecoRows = 3;
const int DecoCols = 12;
const int decoGrid[DecoRows][DecoCols] = {
    { 9, 9, 1, 0, 0, 1, 9, 2, 1, 1, 9, 9 },
    { 9, 1, 1, 0, 0, 1, -1, 2, 0, 1, 9, 1 },
    { 9, 1, 0, 0, 0, 1, 1, 2, 0, 1, 1, 1 }
};

// Help text lines
const int HelpLines = 8;
const std::string helpText[HelpLines] = {
    "Reveal every safe square without clicking a mine.",
    "",
    "Left click    -  reveal a square",
    "Right click   -  place or remove a flag",
    "Numbers       -  how many mines touch that square",
    "Your first click is always safe.",
    "R  -  restart      1/2/3  -  change difficulty",
    "M or Esc  -  back to the main menu"
};

// Searching helpers

// Linear search: returns the index of the button under (mx, my), or -1 if none.
int findButtonAt(const Button list[], int count, int mx, int my)
{
    for (int i = 0; i < count; i++)
    {
        if (mx >= list[i].x && mx <= list[i].x + list[i].w &&
            my >= list[i].y && my <= list[i].y + list[i].h)
        {
            return i;
        }
    }
    return -1;
}

// Binary search on the sorted levelMines array: returns the level index, or -1.
int findLevelByMines(int mines)
{
    int low = 0;
    int high = Levels - 1;

    while (low <= high)
    {
        int mid = (low + high) / 2;

        if (levelMines[mid] == mines)
        {
            return mid;
        }
        else if (levelMines[mid] < mines)
        {
            low = mid + 1;
        }
        else
        {
            high = mid - 1;
        }
    }
    return -1;
}

// Sets the position and text of every button.
void setupButtons()
{
    float centreX = Window_W / 2.f;

    // Main menu
    std::string menuLabels[3] = { "Start Game", "How to Play", "Quit" };
    for (int i = 0; i < 3; i++)
    {
        menuButtons[i] = { centreX - 140.f, 190.f + i * 70.f, 280.f, 50.f, menuLabels[i] };
    }

    // Difficulty page
    for (int i = 0; i < Levels; i++)
    {
        levelButtons[i] = { centreX - 220.f, 130.f + i * 95.f, 440.f, 75.f, levelNames[i] };
    }
    levelButtons[3] = { centreX - 100.f, 430.f, 200.f, 45.f, "Back" };

    // Help page
    helpButtons[0] = { centreX - 100.f, 470.f, 200.f, 45.f, "Back" };
}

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

    // Centre the board in the window
    offsetX = ((int)Window_W - cols * Cell) / 2;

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
        secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();

        // Find which level was played (binary search) and keep the best time
        int level = findLevelByMines(totalMines);
        if (level != -1)
        {
            if (bestTime[level] == 0 || secondsElapsed < bestTime[level])
            {
                bestTime[level] = secondsElapsed;
            }
        }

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

// Drawing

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

// Draws a filled rectangle with an optional outline.
void drawBox(sf::RenderWindow& window, float x, float y, float w, float h,
    sf::Color fill, sf::Color outline, float outlineSize)
{
    sf::RectangleShape box(sf::Vector2f(w, h));
    box.setPosition({ x, y });
    box.setFillColor(fill);
    box.setOutlineThickness(outlineSize);
    box.setOutlineColor(outline);
    window.draw(box);
}

// Draws one button; it is lighter when the mouse is over it.
void drawButton(sf::RenderWindow& window, const sf::Font& font, const Button& b, bool hovered)
{
    sf::Color fill = hovered ? accentHover : accentColor;
    drawBox(window, b.x, b.y, b.w, b.h, fill, sf::Color(15, 20, 35), 2.f);

    drawText(window, font, b.label, 24, sf::Color::White,
        b.x + b.w / 2.f, b.y + b.h / 2.f - 2.f, true);
}

// Draws a title with a small shadow behind it.
void drawTitle(sf::RenderWindow& window, const sf::Font& font,
    const std::string& title, unsigned int size, float y)
{
    drawText(window, font, title, size, sf::Color(0, 0, 0, 120),
        Window_W / 2.f + 3.f, y + 3.f, true);
    drawText(window, font, title, size, sf::Color::White, Window_W / 2.f, y, true);
}

// Draws the small decorative board from the decoGrid array.
void drawDecoBoard(sf::RenderWindow& window, const sf::Font& font, float startX, float startY)
{
    sf::CircleShape mineShape(Cell / 4.f);
    mineShape.setFillColor(sf::Color::Black);

    for (int r = 0; r < DecoRows; r++)
    {
        for (int c = 0; c < DecoCols; c++)
        {
            float x = startX + c * Cell;
            float y = startY + r * Cell;
            int value = decoGrid[r][c];

            sf::Color fill = (value == 9) ? sf::Color(150, 150, 150) : sf::Color(220, 220, 220);
            drawBox(window, x, y, Cell - 2.f, Cell - 2.f, fill, fill, 0.f);

            float centreX = x + (Cell - 2.f) / 2.f;
            float centreY = y + (Cell - 2.f) / 2.f;

            if (value == -1)
            {
                mineShape.setPosition({ centreX - Cell / 4.f, centreY - Cell / 4.f });
                window.draw(mineShape);
            }
            else if (value >= 1 && value <= 8)
            {
                drawText(window, font, std::to_string(value), 20,
                    numberColors[value], centreX, centreY - 2.f, true);
            }
        }
    }
}

// Start page
void drawMenu(sf::RenderWindow& window, const sf::Font& font, int hovered)
{
    window.clear(bgColor);

    // Gold bar at the top
    drawBox(window, 0.f, 0.f, (float)Window_W, 8.f, goldColor, goldColor, 0.f);

    drawTitle(window, font, "MINESWEEPER", 60, 75.f);
    drawText(window, font, "A Classic Puzzle of Logic", 20, goldColor,
        Window_W / 2.f, 130.f, true);

    // Panel behind the buttons
    drawBox(window, Window_W / 2.f - 180.f, 170.f, 360.f, 240.f,
        panelColor, sf::Color(60, 75, 110), 2.f);

    for (int i = 0; i < 3; i++)
    {
        drawButton(window, font, menuButtons[i], i == hovered);
    }

    // Decorative board, centred
    float decoX = (Window_W - DecoCols * Cell) / 2.f;
    drawDecoBoard(window, font, decoX, 435.f);

    drawText(window, font, "Built with C++ and SFML", 14, sf::Color(150, 160, 185),
        Window_W / 2.f, 550.f, true);
}

// Difficulty page
void drawDifficulty(sf::RenderWindow& window, const sf::Font& font, int hovered)
{
    window.clear(bgColor);
    drawBox(window, 0.f, 0.f, (float)Window_W, 8.f, goldColor, goldColor, 0.f);

    drawTitle(window, font, "SELECT DIFFICULTY", 40, 65.f);

    for (int i = 0; i < Levels; i++)
    {
        const Button& b = levelButtons[i];
        sf::Color fill = (i == hovered) ? accentHover : accentColor;
        drawBox(window, b.x, b.y, b.w, b.h, fill, sf::Color(15, 20, 35), 2.f);

        // Level name
        drawText(window, font, levelNames[i], 26, sf::Color::White,
            b.x + b.w / 2.f, b.y + 24.f, true);

        // Board size, mines and best time
        std::string detail = std::to_string(levelRows[i]) + " x " + std::to_string(levelCols[i]) +
            " board   |   " + std::to_string(levelMines[i]) + " mines   |   Best: ";
        if (bestTime[i] == 0)
        {
            detail += "--";
        }
        else
        {
            detail += std::to_string(bestTime[i]) + "s";
        }
        drawText(window, font, detail, 16, sf::Color(230, 235, 245),
            b.x + b.w / 2.f, b.y + 52.f, true);
    }

    drawButton(window, font, levelButtons[3], hovered == 3);
}

// Help page
void drawHelp(sf::RenderWindow& window, const sf::Font& font, int hovered)
{
    window.clear(bgColor);
    drawBox(window, 0.f, 0.f, (float)Window_W, 8.f, goldColor, goldColor, 0.f);

    drawTitle(window, font, "HOW TO PLAY", 40, 65.f);

    drawBox(window, Window_W / 2.f - 330.f, 120.f, 660.f, 320.f,
        panelColor, sf::Color(60, 75, 110), 2.f);

    for (int i = 0; i < HelpLines; i++)
    {
        drawText(window, font, helpText[i], 20, sf::Color(230, 235, 245),
            Window_W / 2.f - 300.f, 145.f + i * 38.f, false);
    }

    drawButton(window, font, helpButtons[0], hovered == 0);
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
            float x = (float)(offsetX + c * Cell);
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

// Draws the whole game screen.
void drawGame(sf::RenderWindow& window, const sf::Font& font)
{
    window.clear(sf::Color(40, 40, 40));

    drawTopBar(window, font);
    drawBoard(window, font);

    drawText(window, font,
        "Left click: reveal   Right click: flag   1/2/3: difficulty   R: restart   M: menu",
        16, sf::Color(200, 200, 200),
        Window_W / 2.f, (float)(Window_H - 15), true);
}

// Main

int main()
{
    // Seed rand so mines differ between runs
    srand((unsigned int)time(0));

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

    setupButtons();

    // Prepare a default board (shown only after a level is chosen)
    startNewGame(9, 9, 10);

    // Game loop
    while (window.isOpen())
    {
        // Mouse position this frame, used for button hover and clicks
        sf::Vector2i mousePos = sf::Mouse::getPosition(window);

        // Which button is under the mouse (linear search), -1 if none
        int hovered = -1;
        if (currentScreen == screenMenu)
        {
            hovered = findButtonAt(menuButtons, 3, mousePos.x, mousePos.y);
        }
        else if (currentScreen == screenDifficulty)
        {
            hovered = findButtonAt(levelButtons, 4, mousePos.x, mousePos.y);
        }
        else if (currentScreen == screenHelp)
        {
            hovered = findButtonAt(helpButtons, 1, mousePos.x, mousePos.y);
        }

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

                if (currentScreen == screenMenu && mouse->button == sf::Mouse::Button::Left)
                {
                    int clicked = findButtonAt(menuButtons, 3, mouseX, mouseY);

                    if (clicked == 0)
                    {
                        currentScreen = screenDifficulty;
                    }
                    else if (clicked == 1)
                    {
                        currentScreen = screenHelp;
                    }
                    else if (clicked == 2)
                    {
                        window.close();
                    }
                }
                else if (currentScreen == screenDifficulty && mouse->button == sf::Mouse::Button::Left)
                {
                    int clicked = findButtonAt(levelButtons, 4, mouseX, mouseY);

                    if (clicked >= 0 && clicked < Levels)
                    {
                        startNewGame(levelRows[clicked], levelCols[clicked], levelMines[clicked]);
                        currentScreen = screenGame;
                    }
                    else if (clicked == 3)
                    {
                        currentScreen = screenMenu;
                    }
                }
                else if (currentScreen == screenHelp && mouse->button == sf::Mouse::Button::Left)
                {
                    if (findButtonAt(helpButtons, 1, mouseX, mouseY) == 0)
                    {
                        currentScreen = screenMenu;
                    }
                }
                else if (currentScreen == screenGame)
                {
                    // Ignore clicks above or left of the grid (negative offsets would round to 0)
                    if (mouseX >= offsetX && mouseY >= TopBar)
                    {
                        // Pixel position to grid cell
                        int col = (mouseX - offsetX) / Cell;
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
                        currentScreen = screenDifficulty;
                    }
                    else if (key->code == sf::Keyboard::Key::Escape)
                    {
                        window.close();
                    }
                }
                else if (currentScreen == screenDifficulty)
                {
                    if (key->code == sf::Keyboard::Key::Escape)
                    {
                        currentScreen = screenMenu;
                    }
                    else if (key->code == sf::Keyboard::Key::Num1)
                    {
                        startNewGame(levelRows[0], levelCols[0], levelMines[0]);
                        currentScreen = screenGame;
                    }
                    else if (key->code == sf::Keyboard::Key::Num2)
                    {
                        startNewGame(levelRows[1], levelCols[1], levelMines[1]);
                        currentScreen = screenGame;
                    }
                    else if (key->code == sf::Keyboard::Key::Num3)
                    {
                        startNewGame(levelRows[2], levelCols[2], levelMines[2]);
                        currentScreen = screenGame;
                    }
                }
                else if (currentScreen == screenHelp)
                {
                    if (key->code == sf::Keyboard::Key::Escape)
                    {
                        currentScreen = screenMenu;
                    }
                }
                else if (currentScreen == screenGame)
                {
                    if (key->code == sf::Keyboard::Key::Num1)
                    {
                        startNewGame(levelRows[0], levelCols[0], levelMines[0]);
                    }
                    else if (key->code == sf::Keyboard::Key::Num2)
                    {
                        startNewGame(levelRows[1], levelCols[1], levelMines[1]);
                    }
                    else if (key->code == sf::Keyboard::Key::Num3)
                    {
                        startNewGame(levelRows[2], levelCols[2], levelMines[2]);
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

        if (timerRunning)
        {
            secondsElapsed = (int)timerClock.getElapsedTime().asSeconds();
        }

        // Render
        if (currentScreen == screenMenu)
        {
            drawMenu(window, font, hovered);
        }
        else if (currentScreen == screenDifficulty)
        {
            drawDifficulty(window, font, hovered);
        }
        else if (currentScreen == screenHelp)
        {
            drawHelp(window, font, hovered);
        }
        else
        {
            drawGame(window, font);
        }

        window.display();
    }

    return 0;
}
