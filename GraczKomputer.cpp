#include "GraczKomputer.hpp"
#include "MainFrame.h"
#include <algorithm>
#include <ctime>
#include <random>
#include <queue>
#include <stack>

// Konstruktor gracza komputerowego - inicjalizuje podstawowe parametry
ComputerPlayer::ComputerPlayer(int playerType) : Player(playerType) {
    rng.seed(static_cast<unsigned int>(std::time(nullptr))); // Inicjalizacja generatora liczb losowych
    maxThinkTime = 2;     // Maksymalny czas na przemyœlenie ruchu (w sekundach)
    maxDepth = 4;         // Maksymalna g³êbokoœæ przeszukiwania drzewa gry
    maxJumpSequenceLength = 8; // Maksymalna d³ugoœæ sekwencji biæ (zabezpieczenie przed nieskoñczonymi pêtlami)
}

// Destruktor
ComputerPlayer::~ComputerPlayer() {}

// G³ówna funkcja wybieraj¹ca najlepszy ruch dla komputera
CheckerMove ComputerPlayer::GetMove(CheckerPanel* board) {
    startTime = std::time(nullptr); // Zapisz czas rozpoczêcia analizy

    // Skopiuj aktualny stan planszy do analizy
    int boardCopy[8][8];
    board->GetBoardCopy(boardCopy);

    // OPTYMALIZACJA: Najpierw sprawdŸ czy istniej¹ obowi¹zkowe bicia
    std::vector<CheckerMove> mandatoryJumps;

    if (board->mustContinueJump) {
        // Jeœli musimy kontynuowaæ sekwencjê biæ, sprawdŸ tylko dla konkretnego pionka
        mandatoryJumps = GetSimpleJumpsForPiece(boardCopy, board->continuingJumpRow, board->continuingJumpCol);

        // Jeœli jest tylko jedno mo¿liwe bicie, wykonaj je natychmiast (oszczêdnoœæ czasu)
        if (mandatoryJumps.size() == 1) {
            board->SetStatusText("Komputer wykonuje obowi¹zkowe bicie...");
            AddMoveToHistory(mandatoryJumps[0]);
            return mandatoryJumps[0];
        }
    }
    else {
        // SprawdŸ wszystkie pionki komputera pod k¹tem mo¿liwych prostych biæ
        for (int row = 0; row < 8; row++) {
            for (int col = 0; col < 8; col++) {
                // SprawdŸ czy pole zawiera pionek komputera (zwyk³y lub damkê)
                if ((playerType == 1 && (boardCopy[row][col] == 1 || boardCopy[row][col] == 2)) ||
                    (playerType == 3 && (boardCopy[row][col] == 3 || boardCopy[row][col] == 4))) {

                    std::vector<CheckerMove> pieceJumps = GetSimpleJumpsForPiece(boardCopy, row, col);
                    mandatoryJumps.insert(mandatoryJumps.end(), pieceJumps.begin(), pieceJumps.end());
                }
            }
        }

        // Jeœli jest tylko jedno mo¿liwe bicie, wykonaj je natychmiast
        if (mandatoryJumps.size() == 1) {
            board->SetStatusText("Komputer wykonuje obowi¹zkowe bicie...");
            AddMoveToHistory(mandatoryJumps[0]);
            return mandatoryJumps[0];
        }
    }

    // Standardowa procedura analizy jeœli nie ma oczywistych biæ
    std::vector<CheckerMove> possibleMoves;

    if (board->mustContinueJump) {
        // Kontynuuj sekwencjê biæ dla konkretnego pionka
        possibleMoves = GetJumpsForPieceIterative(boardCopy, board->continuingJumpRow, board->continuingJumpCol);
    }
    else {
        // Wygeneruj wszystkie mo¿liwe ruchy dla komputera
        possibleMoves = GetPossibleMovesOptimized(boardCopy, playerType);
    }

    // Jeœli brak mo¿liwych ruchów - koniec gry
    if (possibleMoves.empty()) {
        return CheckerMove();
    }

    // Jeœli jest tylko jeden mo¿liwy ruch, wykonaj go natychmiast
    if (possibleMoves.size() == 1) {
        CheckerMove selectedMove = possibleMoves[0];
        AddMoveToHistory(selectedMove);
        return selectedMove;
    }

    // Wydziel bicia z wszystkich mo¿liwych ruchów (bicia maj¹ priorytet)
    std::vector<CheckerMove> jumps;
    for (const CheckerMove& move : possibleMoves) {
        if (move.IsJump()) {
            jumps.push_back(move);
        }
    }

    // Jeœli s¹ dostêpne bicia, analizuj tylko je
    if (!jumps.empty()) {
        possibleMoves = jumps;
        if (possibleMoves.size() == 1) {
            CheckerMove selectedMove = possibleMoves[0];
            AddMoveToHistory(selectedMove);
            return selectedMove;
        }
        board->SetStatusText("Komputer analizuje bicia...");
    }
    else {
        board->SetStatusText("Komputer myœli...");
    }

    // Ustaw ruch zapasowy (na wypadek problemów z analiz¹)
    CheckerMove bestMove = possibleMoves[0];
    int bestScore = -2000000;

    // Filtruj ruchy, które prowadz¹ do powtórzeñ (unikanie remisów)
    std::vector<CheckerMove> filteredMoves;
    for (const CheckerMove& move : possibleMoves) {
        if (!IsRepeatingMove(move)) {
            filteredMoves.push_back(move);
        }
    }

    // Jeœli po filtrowaniu zosta³y jakieœ ruchy, u¿yj ich
    if (!filteredMoves.empty()) {
        possibleMoves = filteredMoves;
    }

    // Ogranicz liczbê analizowanych ruchów dla oszczêdnoœci czasu
    if (possibleMoves.size() > 10) {
        possibleMoves.resize(10);
    }

    // ITERACYJNE POG£ÊBIANIE - analizuj od g³êbokoœci 1 do maxDepth
    for (int depth = 1; depth <= maxDepth; depth++) {
        if (IsTimeUp()) break; // Przerwij jeœli skoñczy³ siê czas

        CheckerMove currentBestMove;
        int currentBestScore = -2000000;
        bool completedDepth = true; // Flaga czy ukoñczono analizê na danej g³êbokoœci

        // Przeanalizuj ka¿dy mo¿liwy ruch na bie¿¹cej g³êbokoœci
        for (size_t i = 0; i < possibleMoves.size(); i++) {
            if (IsTimeUp()) {
                completedDepth = false;
                break;
            }

            const CheckerMove& move = possibleMoves[i];

            // Wykonaj ruch na kopii planszy
            MoveState moveState;
            ExecuteMoveOptimized(boardCopy, move, moveState);

            // Oceñ pozycjê u¿ywaj¹c algorytmu minimax z alpha-beta pruning
            int score = MinMaxOptimized(boardCopy, depth - 1, false, -2000000, 2000000, 0);

            // Cofnij ruch
            UndoMoveOptimized(boardCopy, move, moveState);

            // SprawdŸ czy to najlepszy ruch dotychczas
            if (score > currentBestScore) {
                currentBestScore = score;
                currentBestMove = move;
            }
        }

        // Jeœli ukoñczono analizê na tej g³êbokoœci, zapisz wynik
        if (completedDepth && currentBestMove.IsValid()) {
            bestScore = currentBestScore;
            bestMove = currentBestMove;
        }
        else {
            break; // Przerwij jeœli nie uda³o siê ukoñczyæ g³êbokoœci
        }
    }

    // Dodaj wybrany ruch do historii i zwróæ go
    AddMoveToHistory(bestMove);
    return bestMove;
}

// Funkcja do szybkiego sprawdzania prostych biæ dla konkretnego pionka
std::vector<CheckerMove> ComputerPlayer::GetSimpleJumpsForPiece(int board[8][8], int row, int col) {
    std::vector<CheckerMove> jumps;

    // SprawdŸ czy pole nie jest puste
    if (board[row][col] == 0) return jumps;

    int piece = board[row][col];
    // Mo¿liwe kierunki ruchu (4 przek¹tne)
    int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

    // SprawdŸ ka¿dy mo¿liwy kierunek bicia
    for (int d = 0; d < 4; d++) {
        // Ograniczenia kierunku dla zwyk³ych pionków (nie damek)
        if (piece == 1 && directions[d][0] < 0) continue; // Pionek gracza 1 nie mo¿e iœæ do ty³u
        if (piece == 3 && directions[d][0] > 0) continue; // Pionek gracza 3 nie mo¿e iœæ do ty³u

        // Oblicz pozycjê docelow¹ po biciu (skok przez 2 pola)
        int jumpRow = row + 2 * directions[d][0];
        int jumpCol = col + 2 * directions[d][1];

        // SprawdŸ czy pozycja docelowa jest w granicach planszy
        if (jumpRow >= 0 && jumpRow < 8 && jumpCol >= 0 && jumpCol < 8) {
            // SprawdŸ czy pole docelowe jest puste i na w³aœciwym kolorze (czarne pola)
            if (board[jumpRow][jumpCol] == 0 && (jumpRow + jumpCol) % 2 == 1) {
                // SprawdŸ pole poœrednie (które ma zostaæ zbite)
                int middleRow = row + directions[d][0];
                int middleCol = col + directions[d][1];
                int middlePiece = board[middleRow][middleCol];

                // Jeœli pole poœrednie nie jest puste
                if (middlePiece != 0) {
                    bool isOpponent = false;

                    // SprawdŸ czy pionek poœredni nale¿y do przeciwnika
                    if ((piece == 1 || piece == 2) && (middlePiece == 3 || middlePiece == 4)) {
                        isOpponent = true; // Gracz 1 bije gracza 3
                    }
                    else if ((piece == 3 || piece == 4) && (middlePiece == 1 || middlePiece == 2)) {
                        isOpponent = true; // Gracz 3 bije gracza 1
                    }

                    // Jeœli to pionek przeciwnika, dodaj bicie do listy
                    if (isOpponent) {
                        CheckerMove jump(row, col, jumpRow, jumpCol);
                        jumps.push_back(jump);
                    }
                }
            }
        }
    }

    return jumps;
}

// Funkcja sprawdzaj¹ca czy up³yn¹³ maksymalny czas na ruch (z marginesem bezpieczeñstwa)
bool ComputerPlayer::IsTimeUp() {
    return (std::time(nullptr) - startTime) >= (maxThinkTime - 1);
}

// Iteracyjne wyszukiwanie wszystkich mo¿liwych sekwencji biæ dla pionka
std::vector<CheckerMove> ComputerPlayer::GetJumpsForPieceIterative(int board[8][8], int row, int col) {
    std::vector<CheckerMove> allJumps;

    // SprawdŸ czy pole nie jest puste
    if (board[row][col] == 0) return allJumps;

    // Struktura przechowuj¹ca stan podczas iteracyjnego przeszukiwania
    struct JumpState {
        std::vector<std::pair<int, int>> path; // Œcie¿ka ruchów w sekwencji
        int currentRow, currentCol;            // Aktualna pozycja pionka
        int tempBoard[8][8];                   // Tymczasowa kopia planszy

        JumpState(int r, int c) : currentRow(r), currentCol(c) {
            path.push_back({ r, c }); // Dodaj pozycjê startow¹ do œcie¿ki
        }
    };

    // Stos do iteracyjnego przeszukiwania (zamiast rekurencji)
    std::stack<JumpState> stateStack;
    JumpState initialState(row, col);

    // Skopiuj planszê do stanu pocz¹tkowego
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j < 8; j++) {
            initialState.tempBoard[i][j] = board[i][j];
        }
    }

    stateStack.push(initialState);

    // Zabezpieczenia przed nieskoñczonymi pêtlami
    int iterationCount = 0;
    const int maxIterations = 1000;

    // G³ówna pêtla iteracyjnego przeszukiwania
    while (!stateStack.empty() && !IsTimeUp() && iterationCount < maxIterations) {
        iterationCount++;

        JumpState currentState = stateStack.top();
        stateStack.pop();

        // SprawdŸ czy sekwencja nie jest za d³uga (zabezpieczenie)
        if (currentState.path.size() > maxJumpSequenceLength) {
            // Dodaj obecn¹ sekwencjê jako kompletny ruch
            if (currentState.path.size() > 1) {
                CheckerMove move;
                move.fromRow = currentState.path[0].first;
                move.fromCol = currentState.path[0].second;
                move.toRow = currentState.path.back().first;
                move.toCol = currentState.path.back().second;
                move.path = currentState.path;
                allJumps.push_back(move);
            }
            continue;
        }

        int piece = currentState.tempBoard[currentState.currentRow][currentState.currentCol];
        bool foundJump = false;

        // Mo¿liwe kierunki bicia
        int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

        // SprawdŸ ka¿dy mo¿liwy kierunek dla kolejnego bicia
        for (int d = 0; d < 4; d++) {
            if (IsTimeUp()) break;

            // Ograniczenia kierunku dla zwyk³ych pionków
            if (piece == 1 && directions[d][0] < 0) continue;
            if (piece == 3 && directions[d][0] > 0) continue;

            // Oblicz pozycjê po biciu
            int jumpRow = currentState.currentRow + 2 * directions[d][0];
            int jumpCol = currentState.currentCol + 2 * directions[d][1];

            // SprawdŸ granice planszy
            if (jumpRow >= 0 && jumpRow < 8 && jumpCol >= 0 && jumpCol < 8) {
                // SprawdŸ czy pole docelowe jest puste i na w³aœciwym kolorze
                if (currentState.tempBoard[jumpRow][jumpCol] == 0 && (jumpRow + jumpCol) % 2 == 1) {
                    int middleRow = currentState.currentRow + directions[d][0];
                    int middleCol = currentState.currentCol + directions[d][1];
                    int middlePiece = currentState.tempBoard[middleRow][middleCol];

                    // SprawdŸ czy mo¿na zbiæ pionek poœredni
                    if (middlePiece != 0) {
                        bool isOpponent = false;
                        if ((piece == 1 || piece == 2) && (middlePiece == 3 || middlePiece == 4)) {
                            isOpponent = true;
                        }
                        else if ((piece == 3 || piece == 4) && (middlePiece == 1 || middlePiece == 2)) {
                            isOpponent = true;
                        }

                        if (isOpponent) {
                            // SprawdŸ czy nie wracamy do poprzedniej pozycji (unikanie cykli)
                            bool isBacktrack = false;
                            for (size_t i = 0; i < currentState.path.size() - 1; i++) {
                                if (currentState.path[i].first == jumpRow && currentState.path[i].second == jumpCol) {
                                    isBacktrack = true;
                                    break;
                                }
                            }

                            if (!isBacktrack) {
                                foundJump = true;

                                // Utwórz nowy stan dla kontynuacji sekwencji
                                JumpState newState(jumpRow, jumpCol);
                                newState.path = currentState.path;
                                newState.path.push_back({ jumpRow, jumpCol });

                                // Skopiuj planszê i wykonaj bicie
                                for (int i = 0; i < 8; i++) {
                                    for (int j = 0; j < 8; j++) {
                                        newState.tempBoard[i][j] = currentState.tempBoard[i][j];
                                    }
                                }

                                // Wykonaj bicie na tymczasowej planszy
                                newState.tempBoard[jumpRow][jumpCol] = piece;
                                newState.tempBoard[currentState.currentRow][currentState.currentCol] = 0;
                                newState.tempBoard[middleRow][middleCol] = 0;

                                stateStack.push(newState);
                            }
                        }
                    }
                }
            }
        }

        // Jeœli nie znaleziono wiêcej biæ i mamy sekwencjê, dodaj j¹ jako kompletny ruch
        if (!foundJump && currentState.path.size() > 1) {
            CheckerMove move;
            move.fromRow = currentState.path[0].first;
            move.fromCol = currentState.path[0].second;
            move.toRow = currentState.path.back().first;
            move.toCol = currentState.path.back().second;
            move.path = currentState.path;
            allJumps.push_back(move);
        }
    }

    return allJumps;
}

// Optymalizowana funkcja generowania wszystkich mo¿liwych ruchów dla gracza
std::vector<CheckerMove> ComputerPlayer::GetPossibleMovesOptimized(int board[8][8], int player) {
    std::vector<CheckerMove> moves;
    std::vector<CheckerMove> jumps;

    // PIERWSZEÑSTWO: SprawdŸ wszystkie mo¿liwe bicia
    for (int row = 0; row < 8 && !IsTimeUp(); row++) {
        for (int col = 0; col < 8 && !IsTimeUp(); col++) {
            // SprawdŸ czy pole zawiera pionek danego gracza
            if ((player == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (player == 3 && (board[row][col] == 3 || board[row][col] == 4))) {

                // ZnajdŸ wszystkie mo¿liwe bicia dla tego pionka
                std::vector<CheckerMove> pieceJumps = GetJumpsForPieceIterative(board, row, col);
                jumps.insert(jumps.end(), pieceJumps.begin(), pieceJumps.end());
            }
        }
    }

    // Jeœli s¹ dostêpne bicia, zwróæ tylko je (bicia s¹ obowi¹zkowe)
    if (!jumps.empty()) {
        return jumps;
    }

    // Jeœli nie ma biæ, wygeneruj zwyk³e ruchy
    for (int row = 0; row < 8 && !IsTimeUp(); row++) {
        for (int col = 0; col < 8 && !IsTimeUp(); col++) {
            // SprawdŸ czy pole zawiera pionek danego gracza
            if ((player == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (player == 3 && (board[row][col] == 3 || board[row][col] == 4))) {

                int piece = board[row][col];
                // Mo¿liwe kierunki ruchu
                int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

                // SprawdŸ ka¿dy mo¿liwy kierunek
                for (int d = 0; d < 4; d++) {
                    // Ograniczenia kierunku dla zwyk³ych pionków
                    if (piece == 1 && directions[d][0] < 0) continue; // Pionek gracza 1 nie idzie do ty³u
                    if (piece == 3 && directions[d][0] > 0) continue; // Pionek gracza 3 nie idzie do ty³u

                    // Oblicz now¹ pozycjê
                    int newRow = row + directions[d][0];
                    int newCol = col + directions[d][1];

                    // SprawdŸ czy nowa pozycja jest w granicach planszy
                    if (newRow >= 0 && newRow < 8 && newCol >= 0 && newCol < 8) {
                        // SprawdŸ czy pole docelowe jest puste i na w³aœciwym kolorze
                        if (board[newRow][newCol] == 0 && (newRow + newCol) % 2 == 1) {
                            moves.push_back(CheckerMove(row, col, newRow, newCol));
                        }
                    }
                }
            }
        }
    }

    return moves;
}

// Optymalizowana funkcja wykonywania ruchu na planszy (z mo¿liwoœci¹ cofniêcia)
void ComputerPlayer::ExecuteMoveOptimized(int board[8][8], const CheckerMove& move, MoveState& state) {
    state.numCaptured = 0; // Liczba zbitych pionków
    state.originalPiece = board[move.fromRow][move.fromCol]; // Zapamiêtaj oryginalny pionek

    // Obs³uga prostego ruchu lub pojedynczego bicia
    if (move.path.size() <= 2) {
        int piece = board[move.fromRow][move.fromCol];
        board[move.toRow][move.toCol] = piece;     // Przenieœ pionek
        board[move.fromRow][move.fromCol] = 0;    // Wyczyœæ pole startowe

        // Jeœli to bicie (ruch o 2 pola), usuñ zbity pionek
        if (abs(move.toRow - move.fromRow) == 2) {
            int stepRow = (move.toRow > move.fromRow) ? 1 : -1;
            int stepCol = (move.toCol > move.fromCol) ? 1 : -1;
            int middleRow = move.fromRow + stepRow;
            int middleCol = move.fromCol + stepCol;

            // Zapamiêtaj zbity pionek (do cofniêcia ruchu)
            state.capturedPieces[state.numCaptured][0] = middleRow;
            state.capturedPieces[state.numCaptured][1] = middleCol;
            state.capturedPiecesValues[state.numCaptured] = board[middleRow][middleCol];
            state.numCaptured++;

            board[middleRow][middleCol] = 0; // Usuñ zbity pionek
        }
    }
    else {
        // Obs³uga sekwencji biæ (wielokrotne bicia)
        int piece = board[move.fromRow][move.fromCol];
        board[move.fromRow][move.fromCol] = 0; // Usuñ pionek z pozycji startowej

        // Wykonaj ka¿de bicie w sekwencji
        for (size_t i = 1; i < move.path.size(); i++) {
            int fromRow = move.path[i - 1].first;
            int fromCol = move.path[i - 1].second;
            int toRow = move.path[i].first;
            int toCol = move.path[i].second;

            // ZnajdŸ i usuñ zbity pionek
            int middleRow = fromRow + (toRow - fromRow) / 2;
            int middleCol = fromCol + (toCol - fromCol) / 2;

            // Zapamiêtaj zbity pionek
            state.capturedPieces[state.numCaptured][0] = middleRow;
            state.capturedPieces[state.numCaptured][1] = middleCol;
            state.capturedPiecesValues[state.numCaptured] = board[middleRow][middleCol];
            state.numCaptured++;

            board[middleRow][middleCol] = 0; // Usuñ zbity pionek
        }

        // Umieœæ pionek na koñcowej pozycji
        board[move.toRow][move.toCol] = piece;
    }

    // SprawdŸ awansowanie na damkê
    int piece = board[move.toRow][move.toCol];
    if (piece == 1 && move.toRow == 7) {
        board[move.toRow][move.toCol] = 2; // Pionek gracza 1 staje siê damk¹
    }
    else if (piece == 3 && move.toRow == 0) {
        board[move.toRow][move.toCol] = 4; // Pionek gracza 3 staje siê damk¹
    }
}

// Funkcja cofaj¹ca wykonany ruch (przywraca stan planszy)
void ComputerPlayer::UndoMoveOptimized(int board[8][8], const CheckerMove& move, const MoveState& state) {
    // Przywróæ pionek na pozycjê startow¹
    board[move.fromRow][move.fromCol] = state.originalPiece;
    board[move.toRow][move.toCol] = 0; // Wyczyœæ pole docelowe

    // Przywróæ wszystkie zbite pionki
    for (int i = 0; i < state.numCaptured; i++) {
        int row = state.capturedPieces[i][0];
        int col = state.capturedPieces[i][1];
        board[row][col] = state.capturedPiecesValues[i];
    }
}

// Optymalizowany algorytm minimax z alpha-beta pruning
int ComputerPlayer::MinMaxOptimized(int board[8][8], int depth, bool isMaximizing, int alpha, int beta, int recursionDepth) {
    // Warunki zakoñczenia rekurencji
    if (IsTimeUp() || recursionDepth > 20 || depth == 0) {
        return EvaluateBoard(board); // Oceñ pozycjê
    }

    // Okreœl którego gracza ruch
    int currentPlayer = isMaximizing ? playerType : (playerType == 1 || playerType == 2 ? 3 : 1);
    std::vector<CheckerMove> possibleMoves = GetPossibleMovesOptimized(board, currentPlayer);

    // Jeœli brak ruchów - koniec gry
    if (possibleMoves.empty()) {
        return isMaximizing ? -1000000 : 1000000; // Przegrana/wygrana
    }

    // Ograniczenie liczby ruchów dla g³êbszych poziomów (oszczêdnoœæ czasu)
    if (depth > 2 && possibleMoves.size() > 8) {
        possibleMoves.resize(8);
    }

    if (isMaximizing) {
        // Maksymalizuj¹cy gracz (komputer)
        int maxEval = -2000000;
        for (const CheckerMove& move : possibleMoves) {
            if (IsTimeUp()) break; // Przerwij jeœli skoñczy³ siê czas

            // Wykonaj ruch
            MoveState moveState;
            ExecuteMoveOptimized(board, move, moveState);

            // Rekurencyjnie oceñ pozycjê
            int eval = MinMaxOptimized(board, depth - 1, false, alpha, beta, recursionDepth + 1);

            // Cofnij ruch
            UndoMoveOptimized(board, move, moveState);

            // Aktualizuj najlepsz¹ ocenê
            maxEval = std::max(maxEval, eval);
            alpha = std::max(alpha, eval);

            // Alpha-beta pruning - przerwij jeœli mo¿na
            if (beta <= alpha) break;
        }
        return maxEval;
    }
    else {
        // Minimalizuj¹cy gracz (przeciwnik)
        int minEval = 2000000;
        for (const CheckerMove& move : possibleMoves) {
            if (IsTimeUp()) break;

            // Wykonaj ruch
            MoveState moveState;
            ExecuteMoveOptimized(board, move, moveState);

            // Rekurencyjnie oceñ pozycjê
            int eval = MinMaxOptimized(board, depth - 1, true, alpha, beta, recursionDepth + 1);

            // Cofnij ruch
            UndoMoveOptimized(board, move, moveState);

            // Aktualizuj najgorsz¹ ocenê (z punktu widzenia komputera)
            minEval = std::min(minEval, eval);
            beta = std::min(beta, eval);

            // Alpha-beta pruning
            if (beta <= alpha) break;
        }
        return minEval;
    }
}

// Funkcja oceniaj¹ca pozycjê na planszy
int ComputerPlayer::EvaluateBoard(int board[8][8]) {
    int score = 0;

    // Wartoœci pionków i bonusy pozycyjne
    const int PAWN_VALUE = 100;        // Wartoœæ zwyk³ego pionka
    const int KING_VALUE = 300;        // Wartoœæ damki
    const int CENTER_BONUS = 10;       // Bonus za pozycjê w centrum
    const int ADVANCEMENT_BONUS = 5;   // Bonus za postêp w kierunku awansu
    const int PROTECTED_BONUS = 15;    // Bonus za pozycjê przy brzegu (ochrona)

    int myPieces = 0;    // Liczba pionków komputera
    int enemyPieces = 0; // Liczba pionków przeciwnika

    // PrzejdŸ przez ca³¹ planszê
    for (int row = 0; row < 8; row++) {
        for (int col = 0; col < 8; col++) {
            if (board[row][col] != 0) {
                int pieceValue = 0;
                bool isMyPiece = false;

                // Okreœl wartoœæ pionka
                if (board[row][col] == playerType) {
                    pieceValue = PAWN_VALUE;  // Mój zwyk³y pionek
                    myPieces++;
                    isMyPiece = true;
                }
                else if (board[row][col] == playerType + 1) {
                    pieceValue = KING_VALUE;  // Moja damka
                    myPieces++;
                    isMyPiece = true;
                }
                else {
                    pieceValue = -PAWN_VALUE; // Pionek przeciwnika
                    if (board[row][col] == 2 || board[row][col] == 4) {
                        pieceValue = -KING_VALUE; // Damka przeciwnika
                    }
                    enemyPieces++;
                }

                int positionBonus = 0;

                // Bonus za pozycjê w centrum planszy
                if ((row >= 2 && row <= 5) && (col >= 2 && col <= 5)) {
                    positionBonus += CENTER_BONUS;
                }

                // Bonus za postêp w kierunku awansu na damkê
                if (board[row][col] == 1) {
                    positionBonus += row * ADVANCEMENT_BONUS; // Im dalej, tym lepiej
                }
                else if (board[row][col] == 3) {
                    positionBonus += (7 - row) * ADVANCEMENT_BONUS; // Im dalej, tym lepiej
                }

                // Bonus za pozycjê przy brzegu (ochrona przed biciem)
                if (col == 0 || col == 7) {
                    positionBonus += PROTECTED_BONUS;
                }

                // Dodaj lub odejmij punkty w zale¿noœci od w³aœciciela pionka
                if (isMyPiece) {
                    score += pieceValue + positionBonus;
                }
                else {
                    score += pieceValue - positionBonus;
                }
            }
        }
    }

    // SprawdŸ warunki koñca gry
    if (myPieces == 0) {
        score = -500000; // Przegrana - brak pionków
    }
    if (enemyPieces == 0) {
        score = 500000;  // Wygrana - przeciwnik bez pionków
    }

    // Kara za powtarzaj¹ce siê pozycje (unikanie remisów)
    if (IsDrawByRepetition()) {
        score -= 10000;
    }

    return score;
}

// Sprawdza czy dany ruch prowadzi do powtórzenia pozycji
bool ComputerPlayer::IsRepeatingMove(const CheckerMove& move) {
    int count = 0;
    // Przejrzyj historiê ruchów
    for (const CheckerMove& historyMove : moveHistory) {
        // SprawdŸ czy ruch jest identyczny z którymœ z historii
        if (historyMove.fromRow == move.fromRow &&
            historyMove.fromCol == move.fromCol &&
            historyMove.toRow == move.toRow &&
            historyMove.toCol == move.toCol) {
            count++;
        }
    }
    // Zwróæ true jeœli ruch powtarza siê zbyt czêsto
    return count >= REPETITION_LIMIT;
}

// Dodaje ruch do historii (do wykrywania powtórzeñ)
void ComputerPlayer::AddMoveToHistory(const CheckerMove& move) {
    moveHistory.push_back(move);
    // Ogranicz rozmiar historii (oszczêdnoœæ pamiêci)
    if (moveHistory.size() > MAX_HISTORY_SIZE) {
        moveHistory.pop_front(); // Usuñ najstarszy ruch
    }
}

// Czyœci historiê ruchów (np. na pocz¹tku nowej gry)
void ComputerPlayer::ClearMoveHistory() {
    moveHistory.clear();
}

// Sprawdza czy nast¹pi³ remis przez powtórzenie pozycji
bool ComputerPlayer::IsDrawByRepetition() {
    // Potrzeba co najmniej 6 ruchów do wykrycia powtórzenia
    if (moveHistory.size() < 6) return false;

    // SprawdŸ czy ostatnie 3 ruchy powtarzaj¹ siê
    for (int i = 0; i < 3; i++) {
        const CheckerMove& move1 = moveHistory[moveHistory.size() - 6 + i]; // Ruch sprzed 6-3 pozycji
        const CheckerMove& move2 = moveHistory[moveHistory.size() - 3 + i]; // Ruch sprzed 3-0 pozycji

        // Jeœli ruchy nie s¹ identyczne, nie ma powtórzenia
        if (!(move1.fromRow == move2.fromRow && move1.fromCol == move2.fromCol &&
            move1.toRow == move2.toRow && move1.toCol == move2.toCol)) {
            return false;
        }
    }
    return true; // Wykryto powtórzenie - remis
}