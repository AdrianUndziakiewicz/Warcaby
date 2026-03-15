#pragma once
#include <wx/wx.h>
#include <vector>

// Zmodyfikuj strukturê CheckerMove, aby obs³ugiwa³a sekwencje biæ
struct CheckerMove {
    int fromRow;
    int fromCol;
    int toRow;
    int toCol;

    // Dodajemy wektor do przechowywania pe³nej œcie¿ki ruchu
    std::vector<std::pair<int, int>> path;

    CheckerMove() : fromRow(-1), fromCol(-1), toRow(-1), toCol(-1) {}

    CheckerMove(int fr, int fc, int tr, int tc) : fromRow(fr), fromCol(fc), toRow(tr), toCol(tc) {
        // Inicjalizacja scie?ki dla prostego ruchu
        path.push_back(std::make_pair(fr, fc));
        path.push_back(std::make_pair(tr, tc));
    }

    // Konstruktor dla sekwencji bi?
    CheckerMove(const std::vector<std::pair<int, int>>& movePath) : path(movePath) {
        if (!path.empty()) {
            fromRow = path.front().first;
            fromCol = path.front().second;
            toRow = path.back().first;
            toCol = path.back().second;
        }
    }

    // Operator porównania
    bool operator==(const CheckerMove& other) const {
        return fromRow == other.fromRow && fromCol == other.fromCol &&
            toRow == other.toRow && toCol == other.toCol;
    }

    // SprawdŸ czy ruch jest prawid³owy
    bool IsValid() const {
        return fromRow >= 0 && fromCol >= 0 && toRow >= 0 && toCol >= 0 &&
            fromRow < 8 && fromCol < 8 && toRow < 8 && toCol < 8;
    }

    // SprawdŸ czy ruch jest biciem
    bool IsJump() const {
        return path.size() > 2 || (abs(toRow - fromRow) == 2);
    }

    // Dodaj nowe pole do œcie¿ki
    void AddToPath(int row, int col) {
        path.push_back(std::make_pair(row, col));
        toRow = row;
        toCol = col;
    }
};

// Deklaracje 
class Player;
class HumanPlayer;
class ComputerPlayer;
class CheckerPanel;

class CheckerPanel : public wxPanel
{
public:
    CheckerPanel(wxWindow* parent);
    ~CheckerPanel();

    void InitializeBoard();
    void PauseTimer();
    void ResumeTimer();
    void ResetTimer();

    // Metoda do pobierania kopii planszy (dla AI)
    void GetBoardCopy(int boardCopy[8][8]) const;

    // Metoda do wykonania ruchu (dla AI)
    bool MakeCheckerMove(const CheckerMove& move);

    // Metoda do sprawdzenia czy ruch jest poprawny
    bool IsValidMove(int fromRow, int fromCol, int toRow, int toCol) const;

    // NOWA METODA - do ustawiania statusu (dla AI)
    void SetStatusText(const wxString& text);

    // Publiczne zmienne dla dostêpu z innych klas
    Player* redPlayer;
    Player* blackPlayer;
    int currentPlayer; // 1 = czerwony, 3 = czarny - teraz publiczne

    // Publiczny dostêp do zmiennych kontynuacji bicia
    int continuingJumpRow;
    int continuingJumpCol;
    bool mustContinueJump;

    // Publiczny dostêp do parentFrame (dla AI)
    wxFrame* parentFrame;

private:
    void OnPaint(wxPaintEvent& event);
    void OnMouseClick(wxMouseEvent& event);
    void OnTimer(wxTimerEvent& event);
    void OnComputerMove(wxTimerEvent& event);

    void DrawBoard(wxPaintDC& dc);
    void DrawPieces(wxPaintDC& dc);
    void MoveCheckerPiece(int fromRow, int fromCol, int toRow, int toCol);
    void CapturePiece(int row, int col);
    void CheckForKing(int row, int col);
    bool HasValidMoves(int player);
    void SwitchPlayer();
    void UpdateTimerDisplay();
    void CheckTimeOut();
    void CheckGameEnd();

    // Metody do obs³ugi obowi¹zkowego bicia
    bool HasJumpsForPiece(int row, int col) const;
    bool HasJumpsForPlayer(int player) const;
    std::vector<CheckerMove> GetJumpsForPiece(int row, int col) const;
    std::vector<CheckerMove> GetJumpsForPlayer(int player) const;

    static const int BOARD_SIZE = 8;
    static const int SQUARE_SIZE = 60;
    static const int TIMER_ID = 1001;
    static const int COMPUTER_MOVE_TIMER_ID = 1002;

    int board[BOARD_SIZE][BOARD_SIZE];

    // Timer variables
    wxTimer* gameTimer;
    wxTimer* computerMoveTimer;
    int redPlayerTime;    // czas w sekundach
    int blackPlayerTime;  // czas w sekundach
    bool timerPaused;

    wxDECLARE_EVENT_TABLE();
};

class MainFrame : public wxFrame
{
public:
    MainFrame(const wxString& title);

    // Publiczne metody do aktualizacji timerów
    void UpdateRedTimer(const wxString& timeStr);
    void UpdateBlackTimer(const wxString& timeStr);

private:
    void OnNewGame(wxCommandEvent& event);
    void OnReset(wxCommandEvent& event);
    void OnPauseResume(wxCommandEvent& event);
    void OnExit(wxCommandEvent& event);
    void OnPlayerTypeChange(wxCommandEvent& event);

    CheckerPanel* checkerPanel;
    wxButton* resetButton;
    wxButton* pauseButton;
    wxStaticText* redTimerLabel;
    wxStaticText* blackTimerLabel;
    wxStaticText* redTimerText;
    wxStaticText* blackTimerText;
    wxChoice* redPlayerChoice;
    wxChoice* blackPlayerChoice;

    wxDECLARE_EVENT_TABLE();
};

enum
{
    ID_NewGame = 1000,
    ID_Reset = 1001,
    ID_PauseResume = 1002,
    ID_Exit = 1003,
    ID_RedPlayerChoice = 1004,
    ID_BlackPlayerChoice = 1005
};
