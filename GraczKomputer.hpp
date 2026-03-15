#pragma once
#include "Gracz.hpp"
#include <vector>
#include <random>
#include <ctime>
#include <deque>

// Definicja struktury MoveState w pliku nag³ówkowym
struct MoveState {
    int capturedPieces[10][2];
    int capturedPiecesValues[10];
    int numCaptured;
    int originalPiece;

    MoveState() : numCaptured(0), originalPiece(0) {
        for (int i = 0; i < 10; i++) {
            capturedPieces[i][0] = -1;
            capturedPieces[i][1] = -1;
            capturedPiecesValues[i] = 0;
        }
    }
};

class ComputerPlayer : public Player {
public:
    ComputerPlayer(int playerType);
    virtual ~ComputerPlayer();

    // Implementacja metody GetMove dla gracza komputerowego
    virtual CheckerMove GetMove(CheckerPanel* board) override;

    // Implementacja metody IsComputer
    virtual bool IsComputer() const override { return true; }

private:
    // NOWE ZOPTYMALIZOWANE METODY
    bool IsTimeUp();
    std::vector<CheckerMove> GetSimpleJumpsForPiece(int board[8][8], int row, int col);
    std::vector<CheckerMove> GetJumpsForPieceIterative(int board[8][8], int row, int col);
    std::vector<CheckerMove> GetPossibleMovesOptimized(int board[8][8], int player);

    void ExecuteMoveOptimized(int board[8][8], const CheckerMove& move, MoveState& state);
    void UndoMoveOptimized(int board[8][8], const CheckerMove& move, const MoveState& state);

    int MinMaxOptimized(int board[8][8], int depth, bool isMaximizing, int alpha, int beta, int recursionDepth = 0);
    int EvaluateBoard(int board[8][8]);

    // METODY dla zapobiegania powtarzaniu ruchów
    bool IsRepeatingMove(const CheckerMove& move);
    void AddMoveToHistory(const CheckerMove& move);
    void ClearMoveHistory();
    bool IsDrawByRepetition();

    // Generator liczb losowych
    std::mt19937 rng;

    // Zmienne dla limitu czasowego i optymalizacji
    std::time_t startTime;
    int maxThinkTime;           // w sekundach
    int maxDepth;               // maksymalna g³êbokoœæ przeszukiwania
    int maxJumpSequenceLength;  // maksymalna d³ugoœæ sekwencji biæ

    // Historia ruchów dla zapobiegania powtarzaniu
    std::deque<CheckerMove> moveHistory;
    static const int MAX_HISTORY_SIZE = 10; // Pamiêtaj ostatnie 10 ruchów
    static const int REPETITION_LIMIT = 3;  // Maksymalnie 3 powtórzenia tego samego ruchu
};
