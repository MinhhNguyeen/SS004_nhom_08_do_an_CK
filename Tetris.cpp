#pragma warning(disable : 4996)
#include <iostream>
#include <conio.h>
#include <windows.h>
#include <ctime>
#include <string>
#include <condition_variable>
#include <mutex>
#include <queue>
#include <thread>

using namespace std;
#define H 20
#define W 15
char board[H][W] = {};

int x, y;
int score = 0;
int totalLines = 0;
bool isPaused = false;
int nextIdx = 0;   // SV5: loại khối kế tiếp

enum class SoundEffect {
    Rotate,
    Lock,
    LineClear,
    GameOver
};

struct SoundRequest {
    SoundEffect effect;
    int lines;
};

class SoundManager {
public:
    SoundManager() : worker(&SoundManager::run, this) {}

    ~SoundManager() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        wake.notify_one();
        if (worker.joinable()) worker.join();
    }

    void play(SoundEffect effect, int lines = 0) {
        {
            std::lock_guard<std::mutex> lock(mutex);
            if (stopping) return;
            if (effect == SoundEffect::Rotate && rotatePending) return;
            if (effect == SoundEffect::Rotate) rotatePending = true;
            requests.push({ effect, lines });
        }
        wake.notify_one();
    }

private:
    void run() {
        while (true) {
            SoundRequest request;
            {
                std::unique_lock<std::mutex> lock(mutex);
                wake.wait(lock, [this]() { return stopping || !requests.empty(); });
                if (stopping && requests.empty()) return;
                request = requests.front();
                requests.pop();
                if (request.effect == SoundEffect::Rotate) rotatePending = false;
            }

            switch (request.effect) {
                case SoundEffect::Rotate:
                    beepChecked(950, 150);
                    break;
                case SoundEffect::Lock:
                    beepChecked(420, 160);
                    break;
                case SoundEffect::LineClear:
                    beepChecked(750, 160);
                    if (request.lines > 1) beepChecked(1100, 200);
                    break;
                case SoundEffect::GameOver:
                    beepChecked(500, 180);
                    beepChecked(280, 260);
                    break;
            }

            if (request.effect == SoundEffect::Rotate) {
                std::lock_guard<std::mutex> lock(mutex);
                rotatePending = false;
            }
        }
    }

    void beepChecked(DWORD freq, DWORD dur) {
        if (!Beep(freq, dur) && !beepErrorReported) {
            beepErrorReported = true;
            OutputDebugStringA("Tetris: Beep() failed; sound effects may be unavailable.\n");
        }
    }

    std::mutex mutex;
    std::condition_variable wake;
    std::queue<SoundRequest> requests;
    bool rotatePending = false;
    bool stopping = false;
    bool beepErrorReported = false;
    std::thread worker;
};

// Base class Blocks: áp dụng OOP và tính đa hình cho chức năng xoay
class Blocks {
protected:
    char shape[4][4];

    void rotateSquare(int n) {
        char temp[4][4];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                temp[i][j] = ' ';
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                temp[i][j] = shape[n - 1 - j][i];
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                shape[i][j] = temp[i][j];
    }

public:
    Blocks() {
        for (int i = 0; i < 4; i++)
            for (int j = 0; j < 4; j++)
                shape[i][j] = ' ';
    }

    virtual ~Blocks() {}

    char getCell(int i, int j) const {
        return shape[i][j];
    }

    virtual void rotate() = 0;
    virtual Blocks* clone() const = 0;
};

class BlockI : public Blocks {
public:
    BlockI() {
        shape[0][1] = 'I';
        shape[1][1] = 'I';
        shape[2][1] = 'I';
        shape[3][1] = 'I';
    }
    void rotate() override { rotateSquare(4); }
    Blocks* clone() const override { return new BlockI(*this); }
};

class BlockO : public Blocks {
public:
    BlockO() {
        shape[1][1] = 'O'; shape[1][2] = 'O';
        shape[2][1] = 'O'; shape[2][2] = 'O';
    }
    void rotate() override { /* Khối O không xoay */ }
    Blocks* clone() const override { return new BlockO(*this); }
};

class BlockT : public Blocks {
public:
    BlockT() {
        shape[1][1] = 'T';
        shape[2][0] = 'T'; shape[2][1] = 'T'; shape[2][2] = 'T';
    }
    void rotate() override { rotateSquare(3); }
    Blocks* clone() const override { return new BlockT(*this); }
};

class BlockS : public Blocks {
public:
    BlockS() {
        shape[1][1] = 'S'; shape[1][2] = 'S';
        shape[2][0] = 'S'; shape[2][1] = 'S';
    }
    void rotate() override { rotateSquare(3); }
    Blocks* clone() const override { return new BlockS(*this); }
};

class BlockZ : public Blocks {
public:
    BlockZ() {
        shape[1][0] = 'Z'; shape[1][1] = 'Z';
        shape[2][1] = 'Z'; shape[2][2] = 'Z';
    }
    void rotate() override { rotateSquare(3); }
    Blocks* clone() const override { return new BlockZ(*this); }
};

class BlockJ : public Blocks {
public:
    BlockJ() {
        shape[1][0] = 'J';
        shape[2][0] = 'J'; shape[2][1] = 'J'; shape[2][2] = 'J';
    }
    void rotate() override { rotateSquare(3); }
    Blocks* clone() const override { return new BlockJ(*this); }
};

class BlockL : public Blocks {
public:
    BlockL() {
        shape[1][2] = 'L';
        shape[2][0] = 'L'; shape[2][1] = 'L'; shape[2][2] = 'L';
    }
    void rotate() override { rotateSquare(3); }
    Blocks* clone() const override { return new BlockL(*this); }
};

Blocks* curBlock = nullptr;

Blocks* createBlock(int idx) {
    switch (idx) {
        case 0: return new BlockI();
        case 1: return new BlockO();
        case 2: return new BlockT();
        case 3: return new BlockS();
        case 4: return new BlockZ();
        case 5: return new BlockJ();
        default: return new BlockL();
    }
}

// SV4: sinh khối mới bằng đa hình
void spawn(int idx) {
    delete curBlock;
    curBlock = createBlock(idx);
    x = 5; y = 0;
}

bool canSpawnCurrentBlock() {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (curBlock->getCell(i, j) != ' ') {
                int xt = x + j;
                int yt = y + i;
                if (xt < 1 || xt >= W - 1 || yt < 0 || yt >= H - 1) return false;
                if (board[yt][xt] != ' ') return false;
            }
    return true;
}

bool canMove(int dx, int dy) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (curBlock->getCell(i, j) != ' ') {
                int xt = x + j + dx;
                int yt = y + i + dy;
                if (xt < 1 || xt >= W - 1 || yt >= H - 1) return false;
                if (board[yt][xt] != ' ') return false;
            }
    return true;
}

// ================= BÓNG CỦA KHỐI (GHOST PIECE) =================
// Tìm hàng y mà khối sẽ chạm đáy nếu thả thẳng xuống.
// Chỉ gọi khi board KHÔNG chứa khối đang rơi (sau boardDelBlock, trước block2Board).
int getGhostY() {
    int dy = 0;
    while (canMove(0, dy + 1)) dy++;
    return y + dy;
}

// Ô (i, j) trên bàn chơi có thuộc bóng của khối không?
bool isGhostCell(int i, int j, int ghostY) {
    int bi = i - ghostY;
    int bj = j - x;
    if (bi < 0 || bi >= 4 || bj < 0 || bj >= 4) return false;
    return curBlock->getCell(bi, bj) != ' ';
}
// ================================================================

// ================= PHẦN XOAY KHỐI BẰNG ĐA HÌNH =================
// Bản xoay hợp lệ khi không ra ngoài tường/đáy và không đè lên khối đã cố định.
// Gọi sau boardDelBlock() nên board không còn chứa khối đang rơi.
bool canRotate(const Blocks* rotatedBlock) {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (rotatedBlock->getCell(i, j) != ' ') {
                int xt = x + j;
                int yt = y + i;
                if (xt < 1 || xt >= W - 1 || yt < 0 || yt >= H - 1) return false;
                if (board[yt][xt] != ' ') return false;
            }
    return true;
}

void rotateBlock(SoundManager& soundManager) {
    Blocks* rotated = curBlock->clone();
    rotated->rotate(); // Gọi đa hình theo từng loại khối
    bool changed = false;
    for (int i = 0; i < 4 && !changed; i++)
        for (int j = 0; j < 4; j++)
            if (curBlock->getCell(i, j) != rotated->getCell(i, j)) {
                changed = true;
                break;
            }
    if (canRotate(rotated)) {
        delete curBlock;
        curBlock = rotated;
        if (changed) soundManager.play(SoundEffect::Rotate);
    } else {
        delete rotated;
    }
}
// ================================================================

void block2Board() {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (curBlock->getCell(i, j) != ' ')
                board[y + i][x + j] = curBlock->getCell(i, j);
}

void boardDelBlock() {
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            if (curBlock->getCell(i, j) != ' ')
                board[y + i][x + j] = ' ';
}

void initBoard() {
    for (int i = 0; i < H; i++)
        for (int j = 0; j < W; j++)
            if (i == H - 1 || j == 0 || j == W - 1) board[i][j] = '#';
            else board[i][j] = ' ';
}

// ================= PHẦN GIAO DIỆN CỦA SV3 =================
void setupConsole() {
    SetConsoleOutputCP(65001);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);

    DWORD dwMode = 0;
    GetConsoleMode(hOut, &dwMode);
    SetConsoleMode(hOut, dwMode | 0x0004);

    // Ẩn con trỏ nhấp nháy để không bị vệt giật
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(hOut, &cursorInfo);
    cursorInfo.bVisible = FALSE;
    SetConsoleCursorInfo(hOut, &cursorInfo);
    cout << "\033[?25l";

    system("cls");
}

void restoreConsole() {
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO cursorInfo;
    GetConsoleCursorInfo(hOut, &cursorInfo);
    cursorInfo.bVisible = TRUE;
    SetConsoleCursorInfo(hOut, &cursorInfo);
    cout << "\033[?25h";
}

void resetCursor() {
    COORD coord = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

// ghostY < 0 nghĩa là không vẽ bóng (ví dụ khi game over)
void draw(int dropInterval, bool gameOver = false, int ghostY = -1) {
    resetCursor();
    string frame = "";
    frame.reserve(1400);
    string panel[H] = {};
    panel[1] = "TETRIS";
    panel[3] = "Diem: " + to_string(score);
    panel[4] = "So hang: " + to_string(totalLines);
    panel[5] = "Nhip roi: " + to_string(dropInterval) + " ms";
    panel[6] = "Trang thai: " + string(gameOver ? "Thua" : (isPaused ? "Tam dung" : "Dang chay"));
    if (gameOver) {
        panel[8] = "GAME OVER";
        panel[9] = "N/Enter: Choi lai";
        panel[10] = "Q: Thoat";
    } else {
        panel[9] = "Dieu khien:";
        panel[10] = "P: Dung/tiep tuc";
        panel[11] = "R: Tiep tuc";
        panel[12] = "Q: Thoat";
    }

    // SV5: hiển thị khối kế tiếp
    panel[13] = "Khoi ke tiep:";
    Blocks* preview = createBlock(nextIdx);
    for (int i = 0; i < 4; i++) {
        string line = "";
        for (int j = 0; j < 4; j++)
            line += (preview->getCell(i, j) == ' ') ? "  " : "[]";
        panel[14 + i] = line;
    }
    delete preview;

    for (int i = 0; i < H; i++) {
        for (int j = 0; j < W; j++) {
            if (i == H - 1 && j == 0)          frame += " \xE2\x96\x9D";             //  ▝ (góc dưới trái khít viền)
            else if (i == H - 1 && j == W - 1) frame += "\xE2\x96\x98 ";             // ▘  (góc dưới phải khít viền)
            else if (i == H - 1)               frame += "\xE2\x96\x80\xE2\x96\x80"; // ▀▀ (viền đáy nằm sát mép trên)
            else if (j == 0)                   frame += " \xE2\x96\x90";             //  ▐ (viền trái sát mép trong)
            else if (j == W - 1)               frame += "\xE2\x96\x8C ";             // ▌  (viền phải sát mép trong)
            else if (board[i][j] == ' ') {
                // Ô trống: nếu thuộc bóng thì vẽ ░░, ngược lại để trống
                if (ghostY >= 0 && isGhostCell(i, j, ghostY))
                    frame += "\xE2\x96\x91\xE2\x96\x91";                             // ░░ (bóng của khối)
                else
                    frame += "  ";
            }
            else                               frame += "[]";
        }
        frame += "    | " + panel[i];
        if (i < H - 1) frame += "\n";
    }
    cout << frame << flush;
}

int removeLine() {
    int cleared = 0;
    for (int i = H - 2; i > 0; i--) {
        bool full = true;
        for (int j = 1; j < W - 1; j++)
            if (board[i][j] == ' ') {
                full = false;
                break;
            }
        if (full) {
            for (int ii = i; ii > 0; ii--)
                for (int jj = 1; jj < W - 1; jj++)
                    board[ii][jj] = board[ii - 1][jj];
            for (int jj = 1; jj < W - 1; jj++)
                board[1][jj] = ' ';
            i++;
            cleared++;
        }
    }
    return cleared;
}

int calculateScore(int lines) {
    switch (lines) {
        case 1: return 100;
        case 2: return 300;
        case 3: return 500;
        case 4: return 800;
        default: return 0;
    }
}

int main()
{
    SoundManager soundManager;
    setupConsole();
    srand(time(0));

    int speed = 500;
    int timer = 0;
    bool shouldExit = false;
    bool gameOver = false;
    int ghostY = -1;                                     // vị trí hàng của bóng

    do {
        initBoard();
        score = 0;
        totalLines = 0;
        isPaused = false;
        spawn(rand() % 7);
        nextIdx = rand() % 7;
        speed = 500;
        timer = 0;
        gameOver = false;
        ghostY = -1;

        while (!shouldExit && !gameOver) {
            boardDelBlock();

            while (kbhit()) {
                int c = getch();
                if (c == 0 || c == 224) {
                    c = getch();
                    if (!isPaused) {
                        if (c == 75 && canMove(-1, 0)) x--;
                        if (c == 77 && canMove(1, 0)) x++;
                        if (c == 80 && canMove(0, 1)) y++;
                        if (c == 72) rotateBlock(soundManager);      // SV4: mũi tên lên = xoay
                    }
                }
                else {
                    if (c == 'p' || c == 'P') {
                        isPaused = !isPaused;
                    }
                    else if (c == 'r' || c == 'R') {
                        isPaused = false;
                    }
                    else if (c == 'q' || c == 'Q') {
                        shouldExit = true;
                    }
                    else if (!isPaused) {
                        if ((c == 'a' || c == 'A') && canMove(-1, 0)) x--;
                        if ((c == 'd' || c == 'D') && canMove(1, 0)) x++;
                        if ((c == 'x' || c == 'X' || c == 's' || c == 'S') && canMove(0, 1)) y++;
                        if (c == 'w' || c == 'W') rotateBlock(soundManager); // SV4: W = xoay
                    }
                }
            }

            if (shouldExit) break;

            if (!isPaused && timer >= speed) {
                if (canMove(0, 1)) y++;
                else {
                    block2Board();
                    soundManager.play(SoundEffect::Lock);
                    int lines = removeLine();                // SV5
                    if (lines > 0) soundManager.play(SoundEffect::LineClear, lines);
                    score += calculateScore(lines);
                    totalLines += lines;
                    if (lines > 0 && speed > 150) {          // SV5: chỉ giảm khi có xóa hàng và chưa chạm tốc độ tối đa
                        speed -= 50 * lines;
                        if (speed < 150) speed = 150;        // SV5: giới hạn tốc độ tối đa
                    }
                    spawn(nextIdx);          // khối đã hiển thị chính là khối rơi tiếp
                    nextIdx = rand() % 7;    // random khối kế tiếp mới
                    gameOver = !canSpawnCurrentBlock();
                    if (gameOver) soundManager.play(SoundEffect::GameOver);
                }
                timer = 0;
            }

            if (!gameOver) {
                ghostY = getGhostY();                        // tính bóng khi board chưa chứa khối đang rơi
                block2Board();
            } else {
                ghostY = -1;                                 // game over thì không vẽ bóng
            }
            draw(speed, gameOver, ghostY);
            Sleep(50);
            if (!isPaused) timer += 50;
        }

        if (gameOver && !shouldExit) {
            int c;
            do {
                c = getch();
            } while (c != 'n' && c != 'N' && c != 13 && c != 'q' && c != 'Q');
            if (c == 'q' || c == 'Q') shouldExit = true;
        }
    } while (!shouldExit);

    delete curBlock;
    curBlock = nullptr;
    restoreConsole();
    return 0;
}
