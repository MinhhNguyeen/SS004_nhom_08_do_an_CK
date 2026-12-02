#pragma warning(disable : 4996)
#include <iostream>
#include <conio.h>
#include <windows.h>
#include <mmsystem.h>
#include <ctime>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <utility>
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
    SoundManager() {
        winmmModule = LoadLibraryA("winmm.dll");
        if (winmmModule) {
            playSoundFn = reinterpret_cast<PlaySoundFn>(GetProcAddress(winmmModule, "PlaySoundA"));
        }

        rotateWav = buildToneWav({ { 880.0, 65 } });
        lockWav = buildToneWav({ { 330.0, 80 } });
        lineClearWav = buildToneWav({ { 587.0, 70 }, { 880.0, 100 } });
        multiLineClearWav = buildToneWav({ { 587.0, 65 }, { 784.0, 65 }, { 1046.0, 130 } });
        gameOverWav = buildToneWav({ { 440.0, 140 }, { 349.0, 140 }, { 262.0, 260 } });

        worker = std::thread(&SoundManager::run, this);
    }

    ~SoundManager() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            stopping = true;
        }
        wake.notify_one();
        if (worker.joinable()) worker.join();
        if (playSoundFn) {
            playSoundFn(nullptr, nullptr, 0);
        }
        if (winmmModule) {
            FreeLibrary(winmmModule);
            winmmModule = nullptr;
        }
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
    using PlaySoundFn = BOOL(WINAPI*)(LPCSTR, HMODULE, DWORD);

    static std::vector<uint8_t> buildToneWav(const std::vector<std::pair<double, int>>& notes) {
        const uint32_t sampleRate = 44100;
        const uint16_t numChannels = 1;
        const uint16_t bitsPerSample = 16;
        const double pi = 3.14159265358979323846;

        std::vector<int16_t> pcm;
        for (const auto& note : notes) {
            double freq = note.first;
            int durMs = note.second;
            int totalSamples = static_cast<int>(sampleRate * durMs / 1000);
            int fadeInSamples = static_cast<int>(sampleRate * 5 / 1000);
            int fadeOutSamples = static_cast<int>(sampleRate * 15 / 1000);

            for (int i = 0; i < totalSamples; i++) {
                double t = static_cast<double>(i) / sampleRate;
                double env = 1.0;
                if (fadeInSamples > 0 && i < fadeInSamples) {
                    env = static_cast<double>(i) / fadeInSamples;
                } else if (fadeOutSamples > 0 && i >= totalSamples - fadeOutSamples) {
                    env = static_cast<double>(totalSamples - i) / fadeOutSamples;
                }
                double wave = 0.8 * std::sin(2.0 * pi * freq * t)
                            + 0.2 * std::sin(4.0 * pi * freq * t);
                double sample = wave * env * 11500.0;
                pcm.push_back(static_cast<int16_t>(sample));
            }
        }

        uint32_t dataSize = static_cast<uint32_t>(pcm.size() * sizeof(int16_t));
        uint32_t chunkSize = 36 + dataSize;
        uint32_t byteRate = sampleRate * numChannels * (bitsPerSample / 8);
        uint16_t blockAlign = numChannels * (bitsPerSample / 8);

        std::vector<uint8_t> wav(44 + dataSize);
        auto writeU32 = [&](size_t offset, uint32_t val) {
            std::memcpy(&wav[offset], &val, 4);
        };
        auto writeU16 = [&](size_t offset, uint16_t val) {
            std::memcpy(&wav[offset], &val, 2);
        };

        std::memcpy(&wav[0], "RIFF", 4);
        writeU32(4, chunkSize);
        std::memcpy(&wav[8], "WAVE", 4);
        std::memcpy(&wav[12], "fmt ", 4);
        writeU32(16, 16);
        writeU16(20, 1);
        writeU16(22, numChannels);
        writeU32(24, sampleRate);
        writeU32(28, byteRate);
        writeU16(32, blockAlign);
        writeU16(34, bitsPerSample);
        std::memcpy(&wav[36], "data", 4);
        writeU32(40, dataSize);
        if (dataSize > 0) {
            std::memcpy(&wav[44], pcm.data(), dataSize);
        }
        return wav;
    }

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
                    playWavOrBeep(rotateWav, 880, 65);
                    break;
                case SoundEffect::Lock:
                    playWavOrBeep(lockWav, 330, 80);
                    break;
                case SoundEffect::LineClear:
                    if (request.lines > 1) {
                        playWavOrBeep(multiLineClearWav, 1046, 150);
                    } else {
                        playWavOrBeep(lineClearWav, 700, 100);
                    }
                    break;
                case SoundEffect::GameOver:
                    playWavOrBeep(gameOverWav, 350, 220);
                    break;
            }

            if (request.effect == SoundEffect::Rotate) {
                std::lock_guard<std::mutex> lock(mutex);
                rotatePending = false;
            }
        }
    }

    void playWavOrBeep(const std::vector<uint8_t>& wav, DWORD fallbackFreq, DWORD fallbackDur) {
        if (playSoundFn && !wav.empty()) {
            if (playSoundFn(reinterpret_cast<LPCSTR>(wav.data()), nullptr, SND_MEMORY | SND_SYNC)) {
                return;
            }
        }
        beepChecked(fallbackFreq, fallbackDur);
    }

    void beepChecked(DWORD freq, DWORD dur) {
        if (!Beep(freq, dur) && !beepErrorReported) {
            beepErrorReported = true;
            OutputDebugStringA("Tetris: Sound playback failed; sound effects may be unavailable.\n");
        }
    }

    HMODULE winmmModule = nullptr;
    PlaySoundFn playSoundFn = nullptr;
    std::vector<uint8_t> rotateWav;
    std::vector<uint8_t> lockWav;
    std::vector<uint8_t> lineClearWav;
    std::vector<uint8_t> multiLineClearWav;
    std::vector<uint8_t> gameOverWav;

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
    cout << "\033[0m\033[?25h";
}

const char* getBlockColor(char cell) {
    switch (cell) {
        case 'I': return "\033[96m";       // Xanh lo
        case 'O': return "\033[93m";       // Vang
        case 'T': return "\033[95m";       // Tim
        case 'S': return "\033[92m";       // Xanh la
        case 'Z': return "\033[91m";       // Do
        case 'J': return "\033[94m";       // Xanh duong
        case 'L': return "\033[38;5;208m"; // Cam
        default:  return "\033[97m";
    }
}

string formatBlockCell(char cell) {
    if (cell == ' ') return "  ";
    return string(getBlockColor(cell)) + "[]" + "\033[0m";
}

void resetCursor() {
    COORD coord = { 0, 0 };
    SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
}

// ghostY < 0 nghĩa là không vẽ bóng (ví dụ khi game over)
void draw(int dropInterval, bool gameOver = false, int ghostY = -1) {
    resetCursor();
    string frame = "";
    frame.reserve(4096);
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
            line += formatBlockCell(preview->getCell(i, j));
        panel[14 + i] = line;
    }
    delete preview;

    const char* borderColor = "\033[97m";
    for (int i = 0; i < H; i++) {
        for (int j = 0; j < W; j++) {
            if (i == H - 1 && j == 0)          frame += string(borderColor) + " \xE2\x96\x9D\033[0m";             //  ▝ (góc dưới trái khít viền)
            else if (i == H - 1 && j == W - 1) frame += string(borderColor) + "\xE2\x96\x98 \033[0m";             // ▘  (góc dưới phải khít viền)
            else if (i == H - 1)               frame += string(borderColor) + "\xE2\x96\x80\xE2\x96\x80\033[0m"; // ▀▀ (viền đáy nằm sát mép trên)
            else if (j == 0)                   frame += string(borderColor) + " \xE2\x96\x90\033[0m";             //  ▐ (viền trái sát mép trong)
            else if (j == W - 1)               frame += string(borderColor) + "\xE2\x96\x8C \033[0m";             // ▌  (viền phải sát mép trong)
            else if (board[i][j] == ' ') {
                // Ô trống: nếu thuộc bóng thì vẽ ░░, ngược lại để trống
                if (ghostY >= 0 && isGhostCell(i, j, ghostY))
                    frame += "\033[90m\xE2\x96\x91\xE2\x96\x91\033[0m";               // ░░ (bóng của khối)
                else
                    frame += "  ";
            }
            else                               frame += formatBlockCell(board[i][j]);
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
