#include "raylib.h"
#include "raymath.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace
{
constexpr int kScreenWidth = 1100;
constexpr int kScreenHeight = 820;
constexpr int kBoardSize = 540;
constexpr int kCellCount = 9;
constexpr float kPi = 3.14159265358979323846f;

constexpr Color kInk = {242, 247, 255, 255};
constexpr Color kMuted = {175, 190, 214, 255};
constexpr Color kAccent = {92, 226, 255, 255};
constexpr Color kPink = {255, 111, 199, 255};
constexpr Color kGold = {255, 216, 99, 255};
constexpr Color kGlass = {255, 255, 255, 44};
constexpr Color kGlassStrong = {255, 255, 255, 72};
constexpr Color kPanelBorder = {255, 255, 255, 95};

float EaseOutBack(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    constexpr float c1 = 1.70158f;
    constexpr float c3 = c1 + 1.0f;
    return 1.0f + c3 * std::pow(t - 1.0f, 3.0f) + c1 * std::pow(t - 1.0f, 2.0f);
}

float EaseOutCubic(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - std::pow(1.0f - t, 3.0f);
}

float EaseInOutCubic(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t < 0.5f ? 4.0f * t * t * t : 1.0f - std::pow(-2.0f * t + 2.0f, 3.0f) / 2.0f;
}

Color FadeByte(Color color, float alpha)
{
    color.a = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
    return color;
}

Color Mix(Color a, Color b, float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return {
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t),
    };
}

Vector2 Center(Rectangle rectangle)
{
    return {rectangle.x + rectangle.width * 0.5f, rectangle.y + rectangle.height * 0.5f};
}

void DrawTextCentered(Font font, const std::string& text, Vector2 center, float size, float spacing, Color color)
{
    const Vector2 measure = MeasureTextEx(font, text.c_str(), size, spacing);
    DrawTextEx(font, text.c_str(), {center.x - measure.x * 0.5f, center.y - measure.y * 0.5f}, size, spacing, color);
}

void DrawGlassPanel(Rectangle rectangle, float roundness, Color tint = kGlass)
{
    DrawRectangleRounded({rectangle.x + 10.0f, rectangle.y + 16.0f, rectangle.width, rectangle.height}, roundness, 24, {0, 0, 0, 80});
    DrawRectangleRounded(rectangle, roundness, 28, tint);
    DrawRectangleRoundedLinesEx(rectangle, roundness, 28, 1.7f, kPanelBorder);

    Rectangle glow = {rectangle.x + 10.0f, rectangle.y + 8.0f, rectangle.width - 20.0f, rectangle.height * 0.38f};
    DrawRectangleRounded(glow, roundness, 18, {255, 255, 255, 26});
    DrawLineEx({rectangle.x + 26.0f, rectangle.y + 22.0f}, {rectangle.x + rectangle.width - 26.0f, rectangle.y + 22.0f}, 1.3f, {255, 255, 255, 70});
}

struct Particle
{
    Vector2 position{};
    Vector2 velocity{};
    Color color{};
    float life = 0.0f;
    float ttl = 1.0f;
    float radius = 4.0f;
};

struct CellVisual
{
    char mark = ' ';
    float pop = 0.0f;
    float pulse = 0.0f;
};

struct Button
{
    Rectangle bounds{};
    std::string label;
};

Sound MakeTone(float frequency, float duration, float volume, float bend = 0.0f, float harmonic = 0.0f)
{
    constexpr int sampleRate = 44100;
    const int sampleCount = std::max(1, static_cast<int>(sampleRate * duration));

    Wave wave{};
    wave.frameCount = sampleCount;
    wave.sampleRate = sampleRate;
    wave.sampleSize = 16;
    wave.channels = 1;
    wave.data = MemAlloc(static_cast<unsigned int>(sampleCount) * sizeof(std::int16_t));

    auto* samples = static_cast<std::int16_t*>(wave.data);
    for (int i = 0; i < sampleCount; ++i)
    {
        const float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        const float normalized = static_cast<float>(i) / static_cast<float>(sampleCount);
        const float shapedFrequency = frequency + bend * normalized;
        const float attack = std::min(1.0f, normalized / 0.05f);
        const float release = std::pow(1.0f - normalized, 1.6f);
        const float envelope = attack * release;
        float sample = std::sin(2.0f * kPi * shapedFrequency * t);
        if (harmonic > 0.0f)
        {
            sample = sample * (1.0f - harmonic) + std::sin(4.0f * kPi * shapedFrequency * t) * harmonic;
        }
        samples[i] = static_cast<std::int16_t>(std::clamp(sample * envelope * volume, -1.0f, 1.0f) * 32767.0f);
    }

    Sound sound = LoadSoundFromWave(wave);
    UnloadWave(wave);
    return sound;
}

class Game
{
public:
    Game()
    {
        cells_.fill(' ');
        rngSeed_ = 0xC0FFEEu;
        audioReady_ = IsAudioDeviceReady();
        if (!audioReady_)
        {
            return;
        }

        clickSound_ = MakeTone(560.0f, 0.085f, 0.18f, 120.0f, 0.25f);
        hoverSound_ = MakeTone(980.0f, 0.035f, 0.08f, -160.0f, 0.15f);
        aiSound_ = MakeTone(360.0f, 0.105f, 0.14f, -80.0f, 0.35f);
        winSound_ = MakeTone(760.0f, 0.28f, 0.18f, 520.0f, 0.22f);
        drawSound_ = MakeTone(220.0f, 0.24f, 0.15f, 40.0f, 0.45f);
        errorSound_ = MakeTone(150.0f, 0.12f, 0.13f, -60.0f, 0.55f);
    }

    ~Game()
    {
        if (!audioReady_)
        {
            return;
        }

        UnloadSound(clickSound_);
        UnloadSound(hoverSound_);
        UnloadSound(aiSound_);
        UnloadSound(winSound_);
        UnloadSound(drawSound_);
        UnloadSound(errorSound_);
    }

    void Update(float dt)
    {
        time_ += dt;
        mouse_ = GetMousePosition();

        UpdateButtons();
        UpdateHover();
        UpdateInput();
        UpdateAi(dt);
        UpdateParticles(dt);

        for (auto& visual : visuals_)
        {
            visual.pop = std::min(1.0f, visual.pop + dt * 4.8f);
            visual.pulse = std::max(0.0f, visual.pulse - dt * 1.9f);
        }

        if (winner_ != ' ' || draw_)
        {
            winLineProgress_ = std::min(1.0f, winLineProgress_ + dt * 1.65f);
        }
        else
        {
            winLineProgress_ = 0.0f;
        }
    }

    void Draw(Font font) const
    {
        DrawBackground();
        DrawMainPanels(font);
        DrawBoard(font);
        DrawParticles();
    }

private:
    std::array<char, kCellCount> cells_{};
    std::array<CellVisual, kCellCount> visuals_{};
    std::vector<Particle> particles_;
    Button resetButton_{};
    Button modeButton_{};
    Button soundButton_{};
    Vector2 mouse_{};
    Rectangle board_{280.0f, 170.0f, static_cast<float>(kBoardSize), static_cast<float>(kBoardSize)};
    Sound clickSound_{};
    Sound hoverSound_{};
    Sound aiSound_{};
    Sound winSound_{};
    Sound drawSound_{};
    Sound errorSound_{};
    float time_ = 0.0f;
    float aiTimer_ = 0.0f;
    float winLineProgress_ = 0.0f;
    unsigned int rngSeed_ = 1u;
    int hoverCell_ = -1;
    int previousHoverCell_ = -1;
    int startingPlayer_ = 0;
    char currentPlayer_ = 'X';
    char winner_ = ' ';
    bool draw_ = false;
    bool vsCpu_ = true;
    bool soundEnabled_ = true;
    bool audioReady_ = false;
    std::array<int, 3> winCells_{-1, -1, -1};

    void UpdateButtons()
    {
        resetButton_ = {{858.0f, 560.0f, 178.0f, 52.0f}, "Reset"};
        modeButton_ = {{858.0f, 626.0f, 178.0f, 52.0f}, vsCpu_ ? "Tryb: CPU" : "Tryb: 2 graczy"};
        soundButton_ = {{858.0f, 692.0f, 178.0f, 52.0f}, soundEnabled_ ? "Dzwiek: ON" : "Dzwiek: OFF"};
    }

    void UpdateHover()
    {
        previousHoverCell_ = hoverCell_;
        hoverCell_ = CellAt(mouse_);
        if (hoverCell_ != previousHoverCell_ && hoverCell_ >= 0 && cells_[hoverCell_] == ' ' && !IsCpuThinking() && winner_ == ' ' && !draw_)
        {
            Play(hoverSound_);
        }
    }

    void UpdateInput()
    {
        if (IsKeyPressed(KEY_R))
        {
            Reset();
            return;
        }
        if (IsKeyPressed(KEY_M))
        {
            vsCpu_ = !vsCpu_;
            Reset();
            return;
        }
        if (IsKeyPressed(KEY_S))
        {
            soundEnabled_ = !soundEnabled_;
            Play(hoverSound_);
            return;
        }

        if (!IsMouseButtonPressed(MOUSE_LEFT_BUTTON))
        {
            return;
        }

        if (CheckCollisionPointRec(mouse_, resetButton_.bounds))
        {
            Reset();
            return;
        }
        if (CheckCollisionPointRec(mouse_, modeButton_.bounds))
        {
            vsCpu_ = !vsCpu_;
            Reset();
            return;
        }
        if (CheckCollisionPointRec(mouse_, soundButton_.bounds))
        {
            soundEnabled_ = !soundEnabled_;
            Play(hoverSound_);
            return;
        }

        if (winner_ != ' ' || draw_ || IsCpuThinking())
        {
            Play(errorSound_);
            return;
        }

        if (hoverCell_ >= 0 && cells_[hoverCell_] == ' ')
        {
            PlaceMark(hoverCell_, currentPlayer_, false);
        }
        else
        {
            Play(errorSound_);
        }
    }

    void UpdateAi(float dt)
    {
        if (!IsCpuThinking())
        {
            return;
        }

        aiTimer_ -= dt;
        if (aiTimer_ > 0.0f)
        {
            return;
        }

        const int move = BestMoveForCpu();
        if (move >= 0)
        {
            PlaceMark(move, 'O', true);
        }
    }

    void UpdateParticles(float dt)
    {
        for (auto& particle : particles_)
        {
            particle.life += dt;
            particle.position = Vector2Add(particle.position, Vector2Scale(particle.velocity, dt));
            particle.velocity.y += 42.0f * dt;
        }

        particles_.erase(
            std::remove_if(particles_.begin(), particles_.end(), [](const Particle& particle) {
                return particle.life >= particle.ttl;
            }),
            particles_.end());
    }

    bool IsCpuThinking() const
    {
        return vsCpu_ && currentPlayer_ == 'O' && winner_ == ' ' && !draw_;
    }

    void Reset()
    {
        cells_.fill(' ');
        visuals_.fill({});
        particles_.clear();
        winner_ = ' ';
        draw_ = false;
        winCells_ = {-1, -1, -1};
        winLineProgress_ = 0.0f;
        startingPlayer_ = 1 - startingPlayer_;
        currentPlayer_ = startingPlayer_ == 0 ? 'X' : 'O';
        aiTimer_ = currentPlayer_ == 'O' && vsCpu_ ? 0.5f : 0.0f;
        Play(clickSound_);
    }

    void PlaceMark(int index, char mark, bool byCpu)
    {
        cells_[index] = mark;
        visuals_[index].mark = mark;
        visuals_[index].pop = 0.0f;
        visuals_[index].pulse = 1.0f;
        SpawnBurst(CellRectangle(index), mark == 'X' ? kAccent : kPink, 16);
        Play(byCpu ? aiSound_ : clickSound_);

        EvaluateEndState();
        if (winner_ != ' ' || draw_)
        {
            return;
        }

        currentPlayer_ = currentPlayer_ == 'X' ? 'O' : 'X';
        if (IsCpuThinking())
        {
            aiTimer_ = 0.45f + 0.18f * std::sin(time_ * 1.8f);
        }
    }

    void EvaluateEndState()
    {
        static constexpr std::array<std::array<int, 3>, 8> lines{{
            {{0, 1, 2}}, {{3, 4, 5}}, {{6, 7, 8}},
            {{0, 3, 6}}, {{1, 4, 7}}, {{2, 5, 8}},
            {{0, 4, 8}}, {{2, 4, 6}},
        }};

        for (const auto& line : lines)
        {
            const char a = cells_[line[0]];
            if (a != ' ' && a == cells_[line[1]] && a == cells_[line[2]])
            {
                winner_ = a;
                winCells_ = line;
                for (int cell : winCells_)
                {
                    visuals_[cell].pulse = 1.0f;
                }
                SpawnWinConfetti(a == 'X' ? kAccent : kPink);
                Play(winSound_);
                return;
            }
        }

        draw_ = std::none_of(cells_.begin(), cells_.end(), [](char value) { return value == ' '; });
        if (draw_)
        {
            SpawnWinConfetti(kGold);
            Play(drawSound_);
        }
    }

    int BestMoveForCpu() const
    {
        auto simulated = cells_;

        const int winning = FindImmediateMove(simulated, 'O');
        if (winning >= 0)
        {
            return winning;
        }

        const int blocking = FindImmediateMove(simulated, 'X');
        if (blocking >= 0)
        {
            return blocking;
        }

        static constexpr std::array<int, 9> order{{4, 0, 2, 6, 8, 1, 3, 5, 7}};
        int bestMove = -1;
        int bestScore = -1000;
        for (int move : order)
        {
            if (simulated[move] != ' ')
            {
                continue;
            }
            simulated[move] = 'O';
            const int score = Minimax(simulated, false, 0, -1000, 1000);
            simulated[move] = ' ';
            if (score > bestScore)
            {
                bestScore = score;
                bestMove = move;
            }
        }
        return bestMove;
    }

    static int FindImmediateMove(std::array<char, kCellCount>& simulated, char mark)
    {
        for (int i = 0; i < kCellCount; ++i)
        {
            if (simulated[i] != ' ')
            {
                continue;
            }
            simulated[i] = mark;
            const char winner = SimulatedWinner(simulated);
            simulated[i] = ' ';
            if (winner == mark)
            {
                return i;
            }
        }
        return -1;
    }

    static int Minimax(std::array<char, kCellCount>& simulated, bool maximizing, int depth, int alpha, int beta)
    {
        const char winner = SimulatedWinner(simulated);
        if (winner == 'O')
        {
            return 10 - depth;
        }
        if (winner == 'X')
        {
            return depth - 10;
        }
        if (std::none_of(simulated.begin(), simulated.end(), [](char value) { return value == ' '; }))
        {
            return 0;
        }

        if (maximizing)
        {
            int best = -1000;
            for (char& cell : simulated)
            {
                if (cell != ' ')
                {
                    continue;
                }
                cell = 'O';
                best = std::max(best, Minimax(simulated, false, depth + 1, alpha, beta));
                cell = ' ';
                alpha = std::max(alpha, best);
                if (beta <= alpha)
                {
                    break;
                }
            }
            return best;
        }

        int best = 1000;
        for (char& cell : simulated)
        {
            if (cell != ' ')
            {
                continue;
            }
            cell = 'X';
            best = std::min(best, Minimax(simulated, true, depth + 1, alpha, beta));
            cell = ' ';
            beta = std::min(beta, best);
            if (beta <= alpha)
            {
                break;
            }
        }
        return best;
    }

    static char SimulatedWinner(const std::array<char, kCellCount>& simulated)
    {
        static constexpr std::array<std::array<int, 3>, 8> lines{{
            {{0, 1, 2}}, {{3, 4, 5}}, {{6, 7, 8}},
            {{0, 3, 6}}, {{1, 4, 7}}, {{2, 5, 8}},
            {{0, 4, 8}}, {{2, 4, 6}},
        }};

        for (const auto& line : lines)
        {
            const char a = simulated[line[0]];
            if (a != ' ' && a == simulated[line[1]] && a == simulated[line[2]])
            {
                return a;
            }
        }
        return ' ';
    }

    int CellAt(Vector2 point) const
    {
        if (!CheckCollisionPointRec(point, board_))
        {
            return -1;
        }

        const float cellSize = board_.width / 3.0f;
        const int col = static_cast<int>((point.x - board_.x) / cellSize);
        const int row = static_cast<int>((point.y - board_.y) / cellSize);
        if (col < 0 || col > 2 || row < 0 || row > 2)
        {
            return -1;
        }
        return row * 3 + col;
    }

    Rectangle CellRectangle(int index) const
    {
        const float gap = 16.0f;
        const float cellSize = board_.width / 3.0f;
        const int row = index / 3;
        const int col = index % 3;
        return {
            board_.x + col * cellSize + gap,
            board_.y + row * cellSize + gap,
            cellSize - 2.0f * gap,
            cellSize - 2.0f * gap,
        };
    }

    unsigned int NextRandom()
    {
        rngSeed_ = rngSeed_ * 1664525u + 1013904223u;
        return rngSeed_;
    }

    float RandomRange(float minValue, float maxValue)
    {
        const float t = static_cast<float>(NextRandom() & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
        return minValue + (maxValue - minValue) * t;
    }

    void SpawnBurst(Rectangle cell, Color color, int count)
    {
        const Vector2 center = Center(cell);
        for (int i = 0; i < count; ++i)
        {
            const float angle = RandomRange(0.0f, 2.0f * kPi);
            const float speed = RandomRange(60.0f, 210.0f);
            particles_.push_back({
                center,
                {std::cos(angle) * speed, std::sin(angle) * speed},
                Mix(color, WHITE, RandomRange(0.0f, 0.35f)),
                RandomRange(-0.12f, 0.0f),
                RandomRange(0.55f, 1.0f),
                RandomRange(2.0f, 5.5f),
            });
        }
    }

    void SpawnWinConfetti(Color color)
    {
        for (int i = 0; i < 80; ++i)
        {
            particles_.push_back({
                {RandomRange(230.0f, 875.0f), RandomRange(110.0f, 310.0f)},
                {RandomRange(-120.0f, 120.0f), RandomRange(-190.0f, 30.0f)},
                Mix(color, WHITE, RandomRange(0.0f, 0.55f)),
                RandomRange(-0.2f, 0.0f),
                RandomRange(1.0f, 1.9f),
                RandomRange(2.5f, 7.5f),
            });
        }
    }

    void Play(Sound sound) const
    {
        if (soundEnabled_ && audioReady_)
        {
            PlaySound(sound);
        }
    }

    void DrawBackground() const
    {
        ClearBackground({13, 18, 35, 255});
        for (int y = 0; y < kScreenHeight; y += 3)
        {
            const float t = static_cast<float>(y) / static_cast<float>(kScreenHeight);
            DrawRectangle(0, y, kScreenWidth, 3, Mix({12, 17, 34, 255}, {31, 42, 78, 255}, t));
        }

        for (int i = 0; i < 8; ++i)
        {
            const float offset = static_cast<float>(i) * 0.83f;
            const float x = 110.0f + std::fmod(time_ * (18.0f + i * 4.0f) + offset * 250.0f, 1180.0f);
            const float y = 95.0f + std::sin(time_ * 0.7f + offset) * 48.0f + static_cast<float>((i * 91) % 610);
            const float radius = 80.0f + 22.0f * std::sin(time_ * 0.4f + offset);
            const Color color = i % 2 == 0 ? FadeByte(kAccent, 0.18f) : FadeByte(kPink, 0.16f);
            DrawCircleGradient(static_cast<int>(x - 120.0f), static_cast<int>(std::fmod(y, 760.0f) + 30.0f), radius, color, {0, 0, 0, 0});
        }

        for (int x = -120; x < kScreenWidth + 160; x += 54)
        {
            const float sway = std::sin(time_ * 0.55f + static_cast<float>(x) * 0.018f) * 12.0f;
            DrawLineEx({static_cast<float>(x) + sway, 0.0f}, {static_cast<float>(x) + 210.0f + sway, static_cast<float>(kScreenHeight)}, 1.0f, {255, 255, 255, 9});
        }
    }

    void DrawMainPanels(Font font) const
    {
        DrawGlassPanel({56.0f, 64.0f, 988.0f, 690.0f}, 0.05f, {255, 255, 255, 28});
        DrawGlassPanel({78.0f, 82.0f, 246.0f, 176.0f}, 0.17f, {255, 255, 255, 34});
        DrawGlassPanel({836.0f, 82.0f, 196.0f, 284.0f}, 0.16f, {255, 255, 255, 32});

        DrawTextEx(font, "GLASS TIC-TAC-TOE", {92.0f, 102.0f}, 24.0f, 2.0f, kInk);
        DrawTextEx(font, "GPU render + animacje", {92.0f, 137.0f}, 18.0f, 1.0f, kMuted);
        DrawTextEx(font, "Sterowanie:", {92.0f, 184.0f}, 18.0f, 1.0f, kInk);
        DrawTextEx(font, "R - reset   M - tryb", {92.0f, 212.0f}, 16.0f, 1.0f, kMuted);
        DrawTextEx(font, "S - dzwiek  LPM - ruch", {92.0f, 236.0f}, 16.0f, 1.0f, kMuted);

        DrawTextEx(font, "Status", {858.0f, 103.0f}, 22.0f, 1.0f, kInk);
        const std::string playerText = std::string("Ruch: ") + (currentPlayer_ == 'X' ? "X" : "O");
        DrawTextEx(font, playerText.c_str(), {858.0f, 146.0f}, 26.0f, 1.0f, currentPlayer_ == 'X' ? kAccent : kPink);

        std::string result = "Graj o trzy pola.";
        Color resultColor = kMuted;
        if (winner_ != ' ')
        {
            result = winner_ == 'X' ? "Wygrywa X!" : "Wygrywa O!";
            resultColor = winner_ == 'X' ? kAccent : kPink;
        }
        else if (draw_)
        {
            result = "Remis - ladnie!";
            resultColor = kGold;
        }
        else if (IsCpuThinking())
        {
            result = "CPU mysli...";
            resultColor = kPink;
        }
        DrawTextEx(font, result.c_str(), {858.0f, 198.0f}, 18.0f, 1.0f, resultColor);
        DrawTextEx(font, vsCpu_ ? "Grasz jako X." : "Lokalnie: X/O.", {858.0f, 238.0f}, 16.0f, 1.0f, kMuted);
        DrawTextEx(font, "Bez muzyki: tylko SFX.", {858.0f, 264.0f}, 16.0f, 1.0f, kMuted);

        DrawButton(font, resetButton_);
        DrawButton(font, modeButton_);
        DrawButton(font, soundButton_);
    }

    void DrawButton(Font font, const Button& button) const
    {
        const bool hot = CheckCollisionPointRec(mouse_, button.bounds);
        Rectangle bounds = button.bounds;
        if (hot)
        {
            bounds.x -= 3.0f;
            bounds.y -= 2.0f;
            bounds.width += 6.0f;
            bounds.height += 4.0f;
        }
        DrawGlassPanel(bounds, 0.26f, hot ? kGlassStrong : kGlass);
        DrawTextCentered(font, button.label, Center(bounds), 18.0f, 1.0f, hot ? kInk : kMuted);
    }

    void DrawBoard(Font font) const
    {
        DrawGlassPanel({board_.x - 24.0f, board_.y - 24.0f, board_.width + 48.0f, board_.height + 48.0f}, 0.09f, {255, 255, 255, 38});

        const float cellSize = board_.width / 3.0f;
        for (int i = 1; i <= 2; ++i)
        {
            const float x = board_.x + cellSize * i;
            const float y = board_.y + cellSize * i;
            DrawLineEx({x, board_.y + 20.0f}, {x, board_.y + board_.height - 20.0f}, 5.0f, {255, 255, 255, 44});
            DrawLineEx({board_.x + 20.0f, y}, {board_.x + board_.width - 20.0f, y}, 5.0f, {255, 255, 255, 44});
            DrawLineEx({x, board_.y + 20.0f}, {x, board_.y + board_.height - 20.0f}, 1.4f, {255, 255, 255, 120});
            DrawLineEx({board_.x + 20.0f, y}, {board_.x + board_.width - 20.0f, y}, 1.4f, {255, 255, 255, 120});
        }

        for (int i = 0; i < kCellCount; ++i)
        {
            DrawCell(font, i);
        }

        if (winner_ != ' ')
        {
            DrawWinLine();
        }
    }

    void DrawCell(Font font, int index) const
    {
        Rectangle cell = CellRectangle(index);
        const bool hot = index == hoverCell_ && cells_[index] == ' ' && winner_ == ' ' && !draw_ && !IsCpuThinking();
        const float breathe = 0.5f + 0.5f * std::sin(time_ * 3.0f + static_cast<float>(index));
        if (hot)
        {
            DrawRectangleRounded(cell, 0.16f, 18, {255, 255, 255, static_cast<unsigned char>(42 + 28 * breathe)});
            DrawRectangleRoundedLinesEx(cell, 0.16f, 18, 2.0f, currentPlayer_ == 'X' ? FadeByte(kAccent, 0.85f) : FadeByte(kPink, 0.85f));
            DrawTextCentered(font, std::string(1, currentPlayer_), Center(cell), 76.0f, 2.0f, currentPlayer_ == 'X' ? FadeByte(kAccent, 0.28f) : FadeByte(kPink, 0.28f));
        }

        const char mark = cells_[index];
        if (mark == ' ')
        {
            return;
        }

        const CellVisual& visual = visuals_[index];
        const float pop = EaseOutBack(visual.pop);
        const float pulse = visual.pulse;
        const Vector2 center = Center(cell);
        const float size = (112.0f + pulse * 22.0f) * pop;
        const Color color = mark == 'X' ? kAccent : kPink;

        DrawCircleGradient(static_cast<int>(center.x), static_cast<int>(center.y), 86.0f * pop, FadeByte(color, 0.22f + pulse * 0.18f), {0, 0, 0, 0});
        if (mark == 'X')
        {
            DrawX(center, size, color);
        }
        else
        {
            DrawO(center, size * 0.5f, color);
        }
    }

    void DrawX(Vector2 center, float size, Color color) const
    {
        const float half = size * 0.48f;
        const float wobble = std::sin(time_ * 5.2f + center.x * 0.02f) * 2.0f;
        const Vector2 a{center.x - half, center.y - half + wobble};
        const Vector2 b{center.x + half, center.y + half - wobble};
        const Vector2 c{center.x + half, center.y - half};
        const Vector2 d{center.x - half, center.y + half};
        DrawLineEx(a, b, 18.0f, FadeByte(color, 0.24f));
        DrawLineEx(c, d, 18.0f, FadeByte(color, 0.24f));
        DrawLineEx(a, b, 9.0f, color);
        DrawLineEx(c, d, 9.0f, color);
        DrawCircleV(a, 5.0f, WHITE);
        DrawCircleV(d, 5.0f, WHITE);
    }

    void DrawO(Vector2 center, float radius, Color color) const
    {
        DrawRing(center, radius * 0.82f, radius, 0.0f, 360.0f, 96, FadeByte(color, 0.24f));
        DrawRing(center, radius * 0.72f, radius * 0.88f, 0.0f, 360.0f, 96, color);
        const float sparkleAngle = time_ * 90.0f;
        DrawRing(center, radius * 0.93f, radius * 1.02f, sparkleAngle, sparkleAngle + 36.0f, 24, WHITE);
    }

    void DrawWinLine() const
    {
        if (winCells_[0] < 0)
        {
            return;
        }

        const Vector2 start = Center(CellRectangle(winCells_[0]));
        const Vector2 end = Center(CellRectangle(winCells_[2]));
        const float progress = EaseInOutCubic(winLineProgress_);
        const Vector2 tip = Vector2Lerp(start, end, progress);
        const Color color = winner_ == 'X' ? kAccent : kPink;
        DrawLineEx(start, tip, 24.0f, FadeByte(color, 0.20f));
        DrawLineEx(start, tip, 10.0f, color);
        DrawCircleV(tip, 9.0f + std::sin(time_ * 8.0f) * 2.0f, WHITE);
    }

    void DrawParticles() const
    {
        for (const auto& particle : particles_)
        {
            const float normalized = std::clamp(particle.life / particle.ttl, 0.0f, 1.0f);
            const float alpha = 1.0f - EaseOutCubic(normalized);
            DrawCircleV(particle.position, particle.radius * (1.0f + normalized), FadeByte(particle.color, alpha));
        }
    }
};
} // namespace

int main()
{
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE);
    InitWindow(kScreenWidth, kScreenHeight, "Glass Tic-Tac-Toe - C++ / GPU / SFX");
    InitAudioDevice();
    SetTargetFPS(60);

    Font font = GetFontDefault();
    {
        Game game;

        while (!WindowShouldClose())
        {
            const float dt = std::min(GetFrameTime(), 1.0f / 20.0f);
            game.Update(dt);

            BeginDrawing();
            game.Draw(font);
            EndDrawing();
        }
    }

    if (IsAudioDeviceReady())
    {
        CloseAudioDevice();
    }
    CloseWindow();
    return 0;
}
