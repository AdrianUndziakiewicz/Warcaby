#include "MainFrame.h"
#include "GraczLudzki.hpp"
#include "GraczKomputer.hpp"
#include <chrono>

// Tabela zdarzeń dla CheckerPanel - mapuje zdarzenia na funkcje obsługujące
wxBEGIN_EVENT_TABLE(CheckerPanel, wxPanel)
EVT_PAINT(CheckerPanel::OnPaint)                                    // Zdarzenie rysowania planszy
EVT_LEFT_DOWN(CheckerPanel::OnMouseClick)                          // Kliknięcie lewym przyciskiem myszy
EVT_TIMER(TIMER_ID, CheckerPanel::OnTimer)                         // Timer główny (odliczanie czasu)
EVT_TIMER(COMPUTER_MOVE_TIMER_ID, CheckerPanel::OnComputerMove)     // Timer ruchu komputera
wxEND_EVENT_TABLE()

// Tabela zdarzeń dla MainFrame - mapuje zdarzenia menu i przycisków
wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
EVT_MENU(ID_NewGame, MainFrame::OnNewGame)                         // Menu: Nowa gra
EVT_MENU(ID_Exit, MainFrame::OnExit)                               // Menu: Wyjście
EVT_BUTTON(ID_Reset, MainFrame::OnReset)                           // Przycisk: Reset
EVT_BUTTON(ID_PauseResume, MainFrame::OnPauseResume)               // Przycisk: Pauza/Wznów
EVT_CHOICE(ID_RedPlayerChoice, MainFrame::OnPlayerTypeChange)      // Wybór typu czerwonego gracza
EVT_CHOICE(ID_BlackPlayerChoice, MainFrame::OnPlayerTypeChange)    // Wybór typu czarnego gracza
wxEND_EVENT_TABLE()

// Konstruktor panelu z planszą do gry
CheckerPanel::CheckerPanel(wxWindow* parent) : wxPanel(parent, wxID_ANY)
{
    parentFrame = dynamic_cast<wxFrame*>(parent);  // Zapisz referencję do okna głównego
    currentPlayer = 1;                             // Rozpocznij od gracza czerwonego (1)

    // Inicjalizacja graczy - domyślnie obaj to ludzie
    redPlayer = new HumanPlayer(1);    // Gracz czerwony (pionki typu 1 i 2)
    blackPlayer = new HumanPlayer(3);  // Gracz czarny (pionki typu 3 i 4)

    // Inicjalizacja timerów
    gameTimer = new wxTimer(this, TIMER_ID);                      // Timer główny - odlicza czas graczy
    computerMoveTimer = new wxTimer(this, COMPUTER_MOVE_TIMER_ID); // Timer opóźnienia ruchów komputera
    redPlayerTime = 600;    // 10 minut (600 sekund) dla czerwonego gracza
    blackPlayerTime = 600;  // 10 minut (600 sekund) dla czarnego gracza
    timerPaused = false;    // Timer nie jest zatrzymany

    SetBackgroundColour(wxColour(255, 255, 255)); // Białe tło panelu

    // Inicjalizacja zmiennych do obsługi ciągłego bicia (sekwencji bić)
    continuingJumpRow = -1;   // Wiersz pionka kontynuującego bicie (-1 = brak)
    continuingJumpCol = -1;   // Kolumna pionka kontynuującego bicie (-1 = brak)
    mustContinueJump = false; // Czy gracz musi kontynuować sekwencję bić

    InitializeBoard(); // Ustaw początkowy stan planszy
}

// Destruktor - zwolnij pamięć
CheckerPanel::~CheckerPanel()
{
    delete redPlayer;
    delete blackPlayer;
    delete gameTimer;
    delete computerMoveTimer;
}

// Inicjalizacja planszy do stanu początkowego
void CheckerPanel::InitializeBoard()
{
    // Wyczyść całą planszę (ustaw wszystkie pola na 0 = puste)
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            board[row][col] = 0;
        }
    }

    // Umieść czerwone pionki w górnych trzech rzędach
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Pionki tylko na ciemnych polach (suma współrzędnych nieparzysta)
            if ((row + col) % 2 == 1) {
                board[row][col] = 1; // Czerwony pionek
            }
        }
    }

    // Umieść czarne pionki w dolnych trzech rzędach
    for (int row = 5; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Pionki tylko na ciemnych polach
            if ((row + col) % 2 == 1) {
                board[row][col] = 3; // Czarny pionek
            }
        }
    }

    currentPlayer = 1; // Rozpocznij od gracza czerwonego

    // Resetuj zmienne związane z biciem
    mustContinueJump = false;
    continuingJumpRow = -1;
    continuingJumpCol = -1;

    // Resetuj timery graczy
    redPlayerTime = 600;
    blackPlayerTime = 600;
    timerPaused = false;

    // Uruchom timer główny jeśli nie działa
    if (!gameTimer->IsRunning()) {
        gameTimer->Start(1000); // Uruchom timer co sekundę
    }

    // Aktualizuj status gry
    if (parentFrame) {
        parentFrame->SetStatusText("Tura czerwonego gracza");
    }

    UpdateTimerDisplay(); // Odśwież wyświetlanie timerów

    // Jeśli pierwszy gracz to komputer, zaplanuj jego ruch
    if (currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) {
        computerMoveTimer->Start(500, true); // Jednorazowy timer z opóźnieniem 0.5s
    }
    else if (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer()) {
        computerMoveTimer->Start(500, true); // Jednorazowy timer z opóźnieniem 0.5s
    }

    Refresh(); // Odśwież wyświetlanie planszy
}

// Obsługa timera głównego - odlicza czas aktualnego gracza
void CheckerPanel::OnTimer(wxTimerEvent& event)
{
    // Odliczaj czas aktualnego gracza
    if (currentPlayer == 1) {
        redPlayerTime--;                    // Zmniejsz czas czerwonego gracza
        if (redPlayerTime <= 0) {
            redPlayerTime = 0;
            CheckTimeOut();                 // Sprawdź czy czas się skończył
            return;
        }
    }
    else if (currentPlayer == 3) {
        blackPlayerTime--;                  // Zmniejsz czas czarnego gracza
        if (blackPlayerTime <= 0) {
            blackPlayerTime = 0;
            CheckTimeOut();                 // Sprawdź czy czas się skończył
            return;
        }
    }

    UpdateTimerDisplay(); // Zawsze aktualizuj wyświetlanie timerów

    // Sprawdź pauzę na końcu - ale nie blokuj odliczania
    if (timerPaused) {
        return; // Timer jest pauzowany, ale już odliczyliśmy sekundę
    }

    // Debug: wypisz aktualny czas graczy
    std::cout << "Tick: " << redPlayerTime << " / " << blackPlayerTime << std::endl;
}

// Obsługa timera ruchu komputera - wykonuje ruch komputera z opóźnieniem
void CheckerPanel::OnComputerMove(wxTimerEvent& event)
{
    // Pobierz aktualnego gracza
    Player* currentPlayerObj = (currentPlayer == 1) ? redPlayer : blackPlayer;

    // Sprawdź czy aktualny gracz to komputer
    if (currentPlayerObj && currentPlayerObj->IsComputer()) {
        wxString playerName = (currentPlayer == 1) ? "Czerwony" : "Czarny";
        SetStatusText(playerName + " komputer myśli...");
        wxTheApp->Yield(); // Pozwól na odświeżenie interfejsu

        // Pomiar czasu wykonania ruchu komputera
        auto start = std::chrono::steady_clock::now();

        CheckerMove move = currentPlayerObj->GetMove(this); // Pobierz ruch od komputera

        auto end = std::chrono::steady_clock::now();
        std::chrono::duration<double> elapsed = end - start;

        int secondsSpent = static_cast<int>(elapsed.count()); // Czas w sekundach

        // Ręczne odliczenie czasu spędzonego na myśleniu
        if (currentPlayer == 1) {
            redPlayerTime -= secondsSpent;
            if (redPlayerTime <= 0) {
                redPlayerTime = 0;
                CheckTimeOut();
                return;
            }
        }
        else if (currentPlayer == 3) {
            blackPlayerTime -= secondsSpent;
            if (blackPlayerTime <= 0) {
                blackPlayerTime = 0;
                CheckTimeOut();
                return;
            }
        }

        UpdateTimerDisplay(); // Zaktualizuj wyświetlanie timerów

        // Wykonaj ruch jeśli jest poprawny
        if (move.IsValid()) {
            MakeCheckerMove(move);
            CheckGameEnd(); // Sprawdź czy gra się skończyła

            // Jeśli następny gracz to też komputer, zaplanuj kolejny ruch
            if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
                (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
                computerMoveTimer->Start(500, true); // Kolejny ruch z opóźnieniem
            }
        }
    }
}

// Ustaw tekst statusu w oknie głównym
void CheckerPanel::SetStatusText(const wxString& text)
{
    if (parentFrame) {
        parentFrame->SetStatusText(text);
    }
}

// Sprawdź czy któryś gracz skończył czas
void CheckerPanel::CheckTimeOut()
{
    gameTimer->Stop();         // Zatrzymaj timer główny
    computerMoveTimer->Stop(); // Zatrzymaj timer komputera

    wxString winner = (currentPlayer == 1) ? "Czarny" : "Czerwony"; // Wygrywa przeciwnik

    if (parentFrame) {
        parentFrame->SetStatusText(winner + " wygrywa! Czas się skończył!");
    }

    // Pokaż komunikat o końcu gry
    wxMessageBox(winner + " wygrywa grę! Przeciwnik skończył czas!",
        "Koniec gry", wxOK | wxICON_INFORMATION);
}

// Aktualizuj wyświetlanie timerów w interfejsie
void CheckerPanel::UpdateTimerDisplay()
{
    if (parentFrame) {
        MainFrame* mainFrame = dynamic_cast<MainFrame*>(parentFrame);
        if (mainFrame) {
            // Formatuj czas jako MM:SS
            int redMinutes = redPlayerTime / 60;
            int redSeconds = redPlayerTime % 60;
            int blackMinutes = blackPlayerTime / 60;
            int blackSeconds = blackPlayerTime % 60;

            wxString redTimeStr = wxString::Format("%02d:%02d", redMinutes, redSeconds);
            wxString blackTimeStr = wxString::Format("%02d:%02d", blackMinutes, blackSeconds);

            // Aktualizuj oba timery
            mainFrame->UpdateRedTimer(redTimeStr);
            mainFrame->UpdateBlackTimer(blackTimeStr);

            // Wymuś odświeżenie całego okna
            mainFrame->Refresh();
            mainFrame->Update();
        }
    }
}

// Zatrzymaj timer (ustaw flagę pauzy)
void CheckerPanel::PauseTimer()
{
    timerPaused = true; // Nie zatrzymuj gameTimer - tylko ustaw flagę
}

// Wznów timer (usuń flagę pauzy)
void CheckerPanel::ResumeTimer()
{
    timerPaused = false; // Timer już działa, tylko usuń flagę
}

// Zresetuj timer do wartości początkowych
void CheckerPanel::ResetTimer()
{
    redPlayerTime = 600;   // 10 minut
    blackPlayerTime = 600; // 10 minut
    timerPaused = false;
    UpdateTimerDisplay();

    // Uruchom timer jeśli nie działa
    if (!gameTimer->IsRunning()) {
        gameTimer->Start(1000);
    }
}

// Obsługa zdarzenia rysowania - rysuje planszę i pionki
void CheckerPanel::OnPaint(wxPaintEvent& event)
{
    wxPaintDC dc(this); // Kontekst rysowania
    DrawBoard(dc);      // Narysuj planszę
    DrawPieces(dc);     // Narysuj pionki
}

// Rysuje planszę szachową z podświetleniem wybranego pionka
void CheckerPanel::DrawBoard(wxPaintDC& dc)
{
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Oblicz prostokąt dla każdego pola
            wxRect rect(col * SQUARE_SIZE + 10, row * SQUARE_SIZE + 10, SQUARE_SIZE, SQUARE_SIZE);

            // Ustaw kolor pola (jasne/ciemne na przemian)
            if ((row + col) % 2 == 0) {
                dc.SetBrush(wxBrush(wxColour(240, 217, 181))); // Jasne pole
            }
            else {
                dc.SetBrush(wxBrush(wxColour(181, 136, 99)));  // Ciemne pole
            }

            // Podświetl wybrany pionek (tylko dla gracza człowieka)
            HumanPlayer* humanPlayer = nullptr;
            if (currentPlayer == 1 && redPlayer && !redPlayer->IsComputer()) {
                humanPlayer = static_cast<HumanPlayer*>(redPlayer);
            }
            else if (currentPlayer == 3 && blackPlayer && !blackPlayer->IsComputer()) {
                humanPlayer = static_cast<HumanPlayer*>(blackPlayer);
            }

            // Jeśli gracz ma wybrany pionek, podświetl go żółtym kolorem
            if (humanPlayer && humanPlayer->HasSelectedPiece() &&
                row == humanPlayer->GetSelectedRow() && col == humanPlayer->GetSelectedCol()) {
                dc.SetBrush(wxBrush(wxColour(255, 255, 0))); // Żółte podświetlenie
            }

            dc.SetPen(wxPen(wxColour(0, 0, 0), 1)); // Czarna ramka
            dc.DrawRectangle(rect);                 // Narysuj pole
        }
    }
}

// Rysuje pionki na planszy
void CheckerPanel::DrawPieces(wxPaintDC& dc)
{
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (board[row][col] != 0) { // Jeśli pole nie jest puste
                // Oblicz środek pola
                int centerX = col * SQUARE_SIZE + SQUARE_SIZE / 2 + 10;
                int centerY = row * SQUARE_SIZE + SQUARE_SIZE / 2 + 10;
                int radius = SQUARE_SIZE / 3; // Promień pionka

                // Ustaw kolor pionka
                if (board[row][col] == 1 || board[row][col] == 2) {
                    dc.SetBrush(wxBrush(wxColour(220, 20, 20))); // Czerwony pionek/damka
                }
                else {
                    dc.SetBrush(wxBrush(wxColour(50, 50, 50))); // Czarny pionek/damka
                }

                dc.SetPen(wxPen(wxColour(0, 0, 0), 2)); // Czarna ramka
                dc.DrawCircle(centerX, centerY, radius); // Narysuj pionek

                // Jeśli to damka (typ 2 lub 4), narysuj złoty środek
                if (board[row][col] == 2 || board[row][col] == 4) {
                    dc.SetBrush(wxBrush(wxColour(255, 215, 0))); // Złoty kolor
                    dc.DrawCircle(centerX, centerY, radius / 2); // Mniejszy okrąg w środku
                }
            }
        }
    }
}

// Sprawdza czy gra się skończyła (brak pionków lub brak ruchów)
void CheckerPanel::CheckGameEnd()
{
    // Sprawdź czy któryś gracz nie ma pionków
    bool hasRedPieces = false;
    bool hasBlackPieces = false;

    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            if (board[row][col] == 1 || board[row][col] == 2) {
                hasRedPieces = true; // Znaleziono czerwony pionek/damkę
            }
            if (board[row][col] == 3 || board[row][col] == 4) {
                hasBlackPieces = true; // Znaleziono czarny pionek/damkę
            }
        }
    }

    // Sprawdź wygraną przez brak pionków
    if (!hasRedPieces) {
        gameTimer->Stop();
        computerMoveTimer->Stop();
        if (parentFrame) {
            parentFrame->SetStatusText("Czarny wygrywa! Czerwony nie ma pionków!");
        }
        wxMessageBox("Czarny wygrywa grę! Czerwony gracz nie ma już pionków!",
            "Koniec gry", wxOK | wxICON_INFORMATION);
        return;
    }

    if (!hasBlackPieces) {
        gameTimer->Stop();
        computerMoveTimer->Stop();
        if (parentFrame) {
            parentFrame->SetStatusText("Czerwony wygrywa! Czarny nie ma pionków!");
        }
        wxMessageBox("Czerwony wygrywa grę! Czarny gracz nie ma już pionków!",
            "Koniec gry", wxOK | wxICON_INFORMATION);
        return;
    }

    // Sprawdź wygraną przez brak ruchów (tylko jeśli nie kontynuuje bicia)
    if (!mustContinueJump && !HasValidMoves(currentPlayer)) {
        gameTimer->Stop();
        computerMoveTimer->Stop();
        wxString winner = (currentPlayer == 1) ? "Czarny" : "Czerwony";
        if (parentFrame) {
            parentFrame->SetStatusText(winner + " wygrywa! Przeciwnik nie ma ruchów!");
        }
        wxMessageBox(winner + " wygrywa grę! Przeciwnik nie ma dostępnych ruchów!",
            "Koniec gry", wxOK | wxICON_INFORMATION);
        return;
    }
}

// Obsługa kliknięcia myszą - wybór i ruch pionków dla gracza człowieka
void CheckerPanel::OnMouseClick(wxMouseEvent& event)
{
    if (timerPaused) return; // Nie pozwalaj na ruchy gdy timer jest zatrzymany

    // Sprawdź czy aktualny gracz to człowiek (nie komputer)
    if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
        (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
        return; // Komputer wykonuje ruch automatycznie
    }

    // Przelicz współrzędne kliknięcia na pozycję na planszy
    int x = event.GetX();
    int y = event.GetY();

    int col = (x - 10) / SQUARE_SIZE; // Kolumna na planszy
    int row = (y - 10) / SQUARE_SIZE; // Wiersz na planszy

    // Sprawdź czy kliknięcie jest w granicach planszy
    if (row < 0 || row >= BOARD_SIZE || col < 0 || col >= BOARD_SIZE) {
        return;
    }

    // Pobierz aktualnego gracza (człowieka)
    HumanPlayer* humanPlayer = nullptr;
    if (currentPlayer == 1 && redPlayer && !redPlayer->IsComputer()) {
        humanPlayer = static_cast<HumanPlayer*>(redPlayer);
    }
    else if (currentPlayer == 3 && blackPlayer && !blackPlayer->IsComputer()) {
        humanPlayer = static_cast<HumanPlayer*>(blackPlayer);
    }

    if (!humanPlayer) return;

    // Logika wyboru i ruchu pionka
    if (!humanPlayer->HasSelectedPiece()) {
        // Brak wybranego pionka - spróbuj wybrać pionek
        if (board[row][col] != 0 &&
            ((currentPlayer == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (currentPlayer == 3 && (board[row][col] == 3 || board[row][col] == 4)))) {
            humanPlayer->SetSelectedPiece(row, col); // Wybierz pionek
            Refresh(); // Odśwież wyświetlanie (podświetlenie)
        }
    }
    else {
        // Mamy wybrany pionek
        if (row == humanPlayer->GetSelectedRow() && col == humanPlayer->GetSelectedCol()) {
            // Kliknięto ten sam pionek - anuluj wybór
            humanPlayer->ClearSelection();
            Refresh();
        }
        else if (IsValidMove(humanPlayer->GetSelectedRow(), humanPlayer->GetSelectedCol(), row, col)) {
            // Poprawny ruch - wykonaj go
            CheckerMove move(humanPlayer->GetSelectedRow(), humanPlayer->GetSelectedCol(), row, col);

            MakeCheckerMove(move);      // Wykonaj ruch
            humanPlayer->ClearSelection(); // Wyczyść zaznaczenie
            CheckGameEnd();             // Sprawdź koniec gry

            // Jeśli następny gracz to komputer, zaplanuj jego ruch
            if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
                (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
                computerMoveTimer->Start(500, true); // Jednorazowy timer
            }

            Refresh();
        }
        else {
            // Niepoprawny ruch - spróbuj wybrać inny pionek
            if (board[row][col] != 0 &&
                ((currentPlayer == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                    (currentPlayer == 3 && (board[row][col] == 3 || board[row][col] == 4)))) {
                humanPlayer->SetSelectedPiece(row, col); // Wybierz nowy pionek
                Refresh();
            }
        }
    }
}

// Sprawdza czy ruch jest poprawny według reguł warcabów
bool CheckerPanel::IsValidMove(int fromRow, int fromCol, int toRow, int toCol) const
{
    // Sprawdź czy pole docelowe jest puste
    if (board[toRow][toCol] != 0) return false;

    // Sprawdź czy pole docelowe jest na ciemnym polu (tylko tam można stawiać pionki)
    if ((toRow + toCol) % 2 == 0) return false;

    int piece = board[fromRow][fromCol];
    int rowDiff = toRow - fromRow;   // Różnica wierszy
    int colDiff = toCol - fromCol;   // Różnica kolumn

    // Sprawdź czy ruch jest po przekątnej
    if (abs(rowDiff) != abs(colDiff)) return false;

    // Jeśli gracz musi kontynuować bicie, sprawdź czy to właściwy pionek
    if (mustContinueJump) {
        if (fromRow != continuingJumpRow || fromCol != continuingJumpCol) {
            return false; // Musi używać tego samego pionka do kontynuacji bicia
        }
        // Musi być skok (bicie) - co najmniej 2 pola
        if (abs(rowDiff) < 2) return false;
    }
    else {
        // Sprawdź czy są dostępne bicia dla gracza
        if (HasJumpsForPlayer(currentPlayer)) {
            // Jeśli są bicia dostępne, ruch musi być biciem
            if (abs(rowDiff) < 2) return false;
        }
    }

    // Sprawdź kierunek ruchu dla zwykłych pionków (damki mogą w każdym kierunku)
    if (piece == 1 && rowDiff < 0) return false; // Czerwone pionki idą w dół (dodatni kierunek)
    if (piece == 3 && rowDiff > 0) return false; // Czarne pionki idą w górę (ujemny kierunek)
    // Damki (2 i 4) mogą się poruszać we wszystkich kierunkach

    // Sprawdź typ ruchu
    int stepRow = (rowDiff > 0) ? 1 : -1; // Kierunek ruchu w wierszach
    int stepCol = (colDiff > 0) ? 1 : -1; // Kierunek ruchu w kolumnach

    // Zwykły ruch (o 1 pole) - wszystkie pionki mogą się poruszać tylko o 1 pole
    if (abs(rowDiff) == 1) {
        if (mustContinueJump || HasJumpsForPlayer(currentPlayer)) {
            return false; // Nie można wykonać zwykłego ruchu gdy są obowiązkowe bicia
        }
        return true;
    }

    // Skok (bicie) - zawsze o 2 pola dla wszystkich pionków
    if (abs(rowDiff) == 2) {
        int middleRow = fromRow + stepRow; // Wiersz pionka do zbicia
        int middleCol = fromCol + stepCol; // Kolumna pionka do zbicia
        int middlePiece = board[middleRow][middleCol];

        // Sprawdź czy jest pionek do przeskoczenia
        if (middlePiece != 0) {
            bool isOpponentPiece = false;

            // Sprawdź czy pionek pośredni należy do przeciwnika
            if ((piece == 1 || piece == 2)) {
                // Czerwony pionek/damka - przeciwnik to czarny (3 lub 4)
                if (middlePiece == 3 || middlePiece == 4) {
                    isOpponentPiece = true;
                }
            }
            else if ((piece == 3 || piece == 4)) {
                // Czarny pionek/damka - przeciwnik to czerwony (1 lub 2)
                if (middlePiece == 1 || middlePiece == 2) {
                    isOpponentPiece = true;
                }
            }

            return isOpponentPiece;
        }
    }

    return false;
}

// Wykonuje ruch na planszy i obsługuje logikę gry
bool CheckerPanel::MakeCheckerMove(const CheckerMove& move)
{
    // Sprawdź czy ruch jest poprawny
    if (!IsValidMove(move.fromRow, move.fromCol, move.toRow, move.toCol)) {
        return false;
    }

    bool wasJump = move.IsJump(); // Czy to było bicie

    // Wykonaj ruch
    if (move.path.size() <= 2) {
        // Zwykły ruch lub pojedyncze bicie
        MoveCheckerPiece(move.fromRow, move.fromCol, move.toRow, move.toCol);
        CheckForKing(move.toRow, move.toCol); // Sprawdź awansowanie na damkę
    }
    else {
        // Sekwencja bić (wielokrotne bicia)
        int currentPiece = board[move.fromRow][move.fromCol];
        board[move.fromRow][move.fromCol] = 0; // Usuń pionek z pozycji startowej

        // Wykonaj każdy skok w sekwencji
        for (size_t i = 1; i < move.path.size(); i++) {
            int fromRow = move.path[i - 1].first;
            int fromCol = move.path[i - 1].second;
            int toRow = move.path[i].first;
            int toCol = move.path[i].second;

            // Usuń przeskoczony pionek (jeśli to bicie)
            if (abs(toRow - fromRow) == 2) {
                int middleRow = fromRow + (toRow - fromRow) / 2;
                int middleCol = fromCol + (toCol - fromCol) / 2;
                CapturePiece(middleRow, middleCol);
            }

            // Przesuń pionek na końcową pozycję (tylko w ostatnim kroku)
            if (i == move.path.size() - 1) {
                board[toRow][toCol] = currentPiece;
                CheckForKing(toRow, toCol); // Sprawdź awansowanie na damkę
            }
        }
    }

    // Obsługa kontynuacji bicia
    if (wasJump) {
        // Sprawdź czy ten pionek może wykonać kolejne bicie
        if (HasJumpsForPiece(move.toRow, move.toCol)) {
            // Gracz musi kontynuować bicie tym samym pionkiem
            mustContinueJump = true;
            continuingJumpRow = move.toRow;
            continuingJumpCol = move.toCol;

            // Nie zmieniaj gracza - ten sam gracz kontynuuje
            if (parentFrame) {
                wxString playerName = (currentPlayer == 1) ? "czerwonego" : "czarnego";
                parentFrame->SetStatusText("Kontynuuj bicie - tura " + playerName + " gracza");
            }

            // Jeśli aktualny gracz to komputer, automatycznie zaplanuj kolejny ruch
            if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
                (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
                computerMoveTimer->Start(500, true); // Jednorazowy timer na kolejne bicie
            }
        }
        else {
            // Brak kolejnych bić - zmień gracza
            mustContinueJump = false;
            continuingJumpRow = -1;
            continuingJumpCol = -1;
            currentPlayer = (currentPlayer == 1) ? 3 : 1; // Przełącz gracza

            // Aktualizuj status
            if (parentFrame) {
                if (currentPlayer == 1) {
                    parentFrame->SetStatusText("Tura czerwonego gracza");
                }
                else {
                    parentFrame->SetStatusText("Tura czarnego gracza");
                }
            }

            CheckGameEnd(); // Sprawdź koniec gry tylko po zmianie gracza

            // Jeśli następny gracz to komputer, zaplanuj jego ruch
            if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
                (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
                computerMoveTimer->Start(500, true); // Jednorazowy timer
            }
        }
    }
    else {
        // Zwykły ruch - zmień gracza
        mustContinueJump = false;
        continuingJumpRow = -1;
        continuingJumpCol = -1;
        currentPlayer = (currentPlayer == 1) ? 3 : 1; // Przełącz gracza

        // Aktualizuj status
        if (parentFrame) {
            if (currentPlayer == 1) {
                parentFrame->SetStatusText("Tura czerwonego gracza");
            }
            else {
                parentFrame->SetStatusText("Tura czarnego gracza");
            }
        }

        CheckGameEnd(); // Sprawdź koniec gry tylko po zmianie gracza

        // Jeśli następny gracz to komputer, zaplanuj jego ruch
        if ((currentPlayer == 1 && redPlayer && redPlayer->IsComputer()) ||
            (currentPlayer == 3 && blackPlayer && blackPlayer->IsComputer())) {
            computerMoveTimer->Start(500, true); // Jednorazowy timer
        }
    }

    Refresh(); // Odśwież wyświetlanie planszy
    return true;
}

// Przesuwa pionek z jednego pola na drugie i obsługuje bicia
void CheckerPanel::MoveCheckerPiece(int fromRow, int fromCol, int toRow, int toCol)
{
    int piece = board[fromRow][fromCol];
    board[toRow][toCol] = piece;     // Przenieś pionek na nowe pole
    board[fromRow][fromCol] = 0;     // Wyczyść stare pole

    // Sprawdź czy to bicie (ruch o co najmniej 2 pola)
    if (abs(toRow - fromRow) >= 2) {
        int stepRow = (toRow > fromRow) ? 1 : -1; // Kierunek ruchu w wierszach
        int stepCol = (toCol > fromCol) ? 1 : -1; // Kierunek ruchu w kolumnach

        if (abs(toRow - fromRow) == 2) {
            // Zwykłe bicie (o 2 pola)
            int middleRow = fromRow + stepRow;
            int middleCol = fromCol + stepCol;
            CapturePiece(middleRow, middleCol); // Usuń zbity pionek
        }
    }
}

// Usuwa pionek z planszy (bicie)
void CheckerPanel::CapturePiece(int row, int col)
{
    board[row][col] = 0; // Ustaw pole jako puste
}

// Sprawdza czy pionek powinien zostać awansowany na damkę
void CheckerPanel::CheckForKing(int row, int col)
{
    // Czerwony pionek dochodzi do ostatniego rzędu (7) - awansuje na damkę
    if (board[row][col] == 1 && row == BOARD_SIZE - 1) {
        board[row][col] = 2; // Czerwona damka
    }

    // Czarny pionek dochodzi do pierwszego rzędu (0) - awansuje na damkę
    if (board[row][col] == 3 && row == 0) {
        board[row][col] = 4; // Czarna damka
    }
}

// Funkcja nieużywana - logika przeniesiona do MakeCheckerMove
void CheckerPanel::SwitchPlayer()
{
    // Ta funkcja nie jest już używana - logika przeniesiona do MakeCheckerMove
}

// Sprawdza czy gracz ma dostępne ruchy
bool CheckerPanel::HasValidMoves(int player)
{
    // Jeśli gracz musi kontynuować bicie, sprawdź tylko ten pionek
    if (mustContinueJump &&
        ((player == 1 && (board[continuingJumpRow][continuingJumpCol] == 1 || board[continuingJumpRow][continuingJumpCol] == 2)) ||
            (player == 3 && (board[continuingJumpRow][continuingJumpCol] == 3 || board[continuingJumpRow][continuingJumpCol] == 4)))) {
        return HasJumpsForPiece(continuingJumpRow, continuingJumpCol);
    }

    // Sprawdź czy są obowiązkowe bicia
    bool hasJumps = HasJumpsForPlayer(player);

    // Sprawdź wszystkie pola planszy
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Sprawdź czy to pionek aktualnego gracza
            if ((player == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (player == 3 && (board[row][col] == 3 || board[row][col] == 4))) {

                int piece = board[row][col];

                // Sprawdź wszystkie możliwe kierunki ruchu
                int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

                for (int d = 0; d < 4; d++) {
                    // Sprawdź kierunek ruchu dla zwykłych pionków (damki mogą w każdym kierunku)
                    if (piece == 1 && directions[d][0] < 0) continue; // Czerwone idą w dół
                    if (piece == 3 && directions[d][0] > 0) continue; // Czarne idą w górę

                    if (hasJumps) {
                        // Sprawdź skok (2 pola) - dla wszystkich pionków
                        int jumpRow = row + 2 * directions[d][0];
                        int jumpCol = col + 2 * directions[d][1];

                        if (jumpRow >= 0 && jumpRow < BOARD_SIZE && jumpCol >= 0 && jumpCol < BOARD_SIZE) {
                            if (board[jumpRow][jumpCol] == 0 && (jumpRow + jumpCol) % 2 == 1) {
                                int middleRow = row + directions[d][0];
                                int middleCol = col + directions[d][1];
                                int middlePiece = board[middleRow][middleCol];

                                if (middlePiece != 0) {
                                    // Sprawdź czy to pionek przeciwnika
                                    if ((piece == 1 || piece == 2) && (middlePiece == 3 || middlePiece == 4)) {
                                        return true;
                                    }
                                    if ((piece == 3 || piece == 4) && (middlePiece == 1 || middlePiece == 2)) {
                                        return true;
                                    }
                                }
                            }
                        }
                    }
                    else {
                        // Sprawdź zwykły ruch (1 pole) - dla wszystkich pionków
                        int newRow = row + directions[d][0];
                        int newCol = col + directions[d][1];

                        if (newRow >= 0 && newRow < BOARD_SIZE && newCol >= 0 && newCol < BOARD_SIZE) {
                            if (board[newRow][newCol] == 0 && (newRow + newCol) % 2 == 1) {
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }
    return false;
}

// Sprawdza czy konkretny pionek ma dostępne bicia
bool CheckerPanel::HasJumpsForPiece(int row, int col) const
{
    if (board[row][col] == 0) return false; // Puste pole

    int piece = board[row][col];

    // Sprawdź wszystkie możliwe kierunki skoku
    int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

    for (int d = 0; d < 4; d++) {
        // Sprawdź kierunek ruchu dla zwykłych pionków (damki mogą w każdym kierunku)
        if (piece == 1 && directions[d][0] < 0) continue; // Czerwone idą w dół
        if (piece == 3 && directions[d][0] > 0) continue; // Czarne idą w górę

        // Wszystkie pionki (włącznie z damkami) skaczą tylko o 2 pola
        int jumpRow = row + 2 * directions[d][0];
        int jumpCol = col + 2 * directions[d][1];

        if (jumpRow >= 0 && jumpRow < 8 && jumpCol >= 0 && jumpCol < 8) {
            if (board[jumpRow][jumpCol] == 0) { // Pole docelowe musi być puste
                int middleRow = row + directions[d][0];
                int middleCol = col + directions[d][1];
                int middlePiece = board[middleRow][middleCol];

                if (middlePiece != 0) { // Musi być pionek do zbicia
                    bool isOpponentPiece = false;

                    // Sprawdź czy to pionek przeciwnika
                    if ((piece == 1 || piece == 2) && (middlePiece == 3 || middlePiece == 4)) {
                        isOpponentPiece = true;
                    }
                    else if ((piece == 3 || piece == 4) && (middlePiece == 1 || middlePiece == 2)) {
                        isOpponentPiece = true;
                    }

                    if (isOpponentPiece) {
                        return true; // Znaleziono możliwe bicie
                    }
                }
            }
        }
    }

    return false;
}

// Sprawdza czy gracz ma dostępne bicia
bool CheckerPanel::HasJumpsForPlayer(int player) const
{
    // Sprawdź wszystkie pola planszy
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Sprawdź czy to pionek aktualnego gracza
            if ((player == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (player == 3 && (board[row][col] == 3 || board[row][col] == 4))) {

                if (HasJumpsForPiece(row, col)) {
                    return true; // Znaleziono pionek z możliwym biciem
                }
            }
        }
    }
    return false;
}

// Zwraca listę wszystkich możliwych bić dla konkretnego pionka
std::vector<CheckerMove> CheckerPanel::GetJumpsForPiece(int row, int col) const
{
    std::vector<CheckerMove> jumps;

    if (board[row][col] == 0) return jumps; // Puste pole

    int piece = board[row][col];

    // Sprawdź wszystkie możliwe kierunki skoku
    int directions[4][2] = { {-1, -1}, {-1, 1}, {1, -1}, {1, 1} };

    for (int d = 0; d < 4; d++) {
        // Sprawdź kierunek ruchu dla zwykłych pionków (damki mogą w każdym kierunku)
        if (piece == 1 && directions[d][0] < 0) continue; // Czerwone idą w dół
        if (piece == 3 && directions[d][0] > 0) continue; // Czarne idą w górę

        // Wszystkie pionki (włącznie z damkami) skaczą tylko o 2 pola
        int jumpRow = row + 2 * directions[d][0];
        int jumpCol = col + 2 * directions[d][1];

        if (jumpRow >= 0 && jumpRow < 8 && jumpCol >= 0 && jumpCol < 8) {
            if (board[jumpRow][jumpCol] == 0) { // Pole docelowe musi być puste
                int middleRow = row + directions[d][0];
                int middleCol = col + directions[d][1];
                int middlePiece = board[middleRow][middleCol];

                if (middlePiece != 0) { // Musi być pionek do zbicia
                    bool isOpponent = false;

                    // Sprawdź czy to pionek przeciwnika
                    if ((piece == 1 || piece == 2) && (middlePiece == 3 || middlePiece == 4)) {
                        isOpponent = true;
                    }
                    else if ((piece == 3 || piece == 4) && (middlePiece == 1 || middlePiece == 2)) {
                        isOpponent = true;
                    }

                    if (isOpponent) {
                        // Dodaj bicie do listy
                        jumps.push_back(CheckerMove(row, col, jumpRow, jumpCol));
                    }
                }
            }
        }
    }

    return jumps;
}

// Zwraca listę wszystkich możliwych bić dla gracza
std::vector<CheckerMove> CheckerPanel::GetJumpsForPlayer(int player) const
{
    std::vector<CheckerMove> jumps;

    // Sprawdź wszystkie pola planszy
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            // Sprawdź czy to pionek aktualnego gracza
            if ((player == 1 && (board[row][col] == 1 || board[row][col] == 2)) ||
                (player == 3 && (board[row][col] == 3 || board[row][col] == 4))) {

                // Pobierz wszystkie bicia dla tego pionka
                std::vector<CheckerMove> pieceJumps = GetJumpsForPiece(row, col);
                jumps.insert(jumps.end(), pieceJumps.begin(), pieceJumps.end());
            }
        }
    }

    return jumps;
}

// Kopiuje aktualny stan planszy do tablicy (dla algorytmu komputera)
void CheckerPanel::GetBoardCopy(int boardCopy[8][8]) const
{
    for (int row = 0; row < BOARD_SIZE; row++) {
        for (int col = 0; col < BOARD_SIZE; col++) {
            boardCopy[row][col] = board[row][col];
        }
    }
}

// Konstruktor głównego okna aplikacji
MainFrame::MainFrame(const wxString& title) : wxFrame(nullptr, wxID_ANY, title)
{
    // Utwórz menu
    wxMenuBar* menuBar = new wxMenuBar();
    wxMenu* gameMenu = new wxMenu();
    gameMenu->Append(ID_NewGame, "&Nowa Gra\tCtrl+N", "Rozpocznij nową grę");
    gameMenu->Append(ID_Reset, "&Reset\tCtrl+R", "Resetuj aktualną grę");
    gameMenu->AppendSeparator();
    gameMenu->Append(ID_Exit, "&Wyjście\tCtrl+Q", "Zamknij aplikację");
    menuBar->Append(gameMenu, "&Gra");
    SetMenuBar(menuBar);

    // Utwórz pasek stanu
    CreateStatusBar();
    SetStatusText("Tura czerwonego gracza");

    // Główny układ (sizer) - poziomy
    wxBoxSizer* mainSizer = new wxBoxSizer(wxHORIZONTAL);

    // Panel z planszą do gry
    checkerPanel = new CheckerPanel(this);
    checkerPanel->SetMinSize(wxSize(500, 500)); // Minimalna wielkość planszy

    // Panel z kontrolkami (po prawej stronie)
    wxPanel* controlPanel = new wxPanel(this);
    wxBoxSizer* controlSizer = new wxBoxSizer(wxVERTICAL); // Pionowy układ kontrolek

    // Timer dla czerwonego gracza
    redTimerLabel = new wxStaticText(controlPanel, wxID_ANY, "Czerwony gracz:");
    redTimerText = new wxStaticText(controlPanel, wxID_ANY, "10:00",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER);
    redTimerText->SetFont(wxFont(16, wxFONTFAMILY_MODERN, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    redTimerText->SetForegroundColour(wxColour(220, 20, 20)); // Czerwony kolor

    // Timer dla czarnego gracza
    blackTimerLabel = new wxStaticText(controlPanel, wxID_ANY, "Czarny gracz:");
    blackTimerText = new wxStaticText(controlPanel, wxID_ANY, "10:00",
        wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER);
    blackTimerText->SetFont(wxFont(16, wxFONTFAMILY_MODERN, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    blackTimerText->SetForegroundColour(wxColour(50, 50, 50)); // Czarny kolor

    // Wybór typu gracza (człowiek/komputer)
    wxStaticText* redPlayerLabel = new wxStaticText(controlPanel, wxID_ANY, "Czerwony:");
    wxArrayString redPlayerChoices;
    redPlayerChoices.Add("Człowiek");
    redPlayerChoices.Add("Komputer");
    redPlayerChoice = new wxChoice(controlPanel, ID_RedPlayerChoice, wxDefaultPosition, wxDefaultSize, redPlayerChoices);
    redPlayerChoice->SetSelection(0); // Domyślnie człowiek

    wxStaticText* blackPlayerLabel = new wxStaticText(controlPanel, wxID_ANY, "Czarny:");
    wxArrayString blackPlayerChoices;
    blackPlayerChoices.Add("Człowiek");
    blackPlayerChoices.Add("Komputer");
    blackPlayerChoice = new wxChoice(controlPanel, ID_BlackPlayerChoice, wxDefaultPosition, wxDefaultSize, blackPlayerChoices);
    blackPlayerChoice->SetSelection(0); // Domyślnie człowiek

    // Przyciski kontrolne
    resetButton = new wxButton(controlPanel, ID_Reset, "Reset Gry", wxDefaultPosition, wxSize(120, 30));
    pauseButton = new wxButton(controlPanel, ID_PauseResume, "Pauza", wxDefaultPosition, wxSize(120, 30));

    // Dodaj wszystkie elementy do układu kontrolek
    controlSizer->Add(redTimerLabel, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(redTimerText, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->AddSpacer(20);
    controlSizer->Add(blackTimerLabel, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(blackTimerText, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->AddSpacer(20);
    controlSizer->Add(redPlayerLabel, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(redPlayerChoice, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(blackPlayerLabel, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(blackPlayerChoice, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->AddSpacer(20);
    controlSizer->Add(resetButton, 0, wxALL | wxALIGN_CENTER, 5);
    controlSizer->Add(pauseButton, 0, wxALL | wxALIGN_CENTER, 5);

    controlPanel->SetSizer(controlSizer);

    // Dodaj panele do głównego układu
    mainSizer->Add(checkerPanel, 1, wxEXPAND | wxALL, 5);  // Plansza (rozciągliwa)
    mainSizer->Add(controlPanel, 0, wxEXPAND | wxALL, 5);  // Kontrolki (stała szerokość)

    SetSizer(mainSizer);
    SetMinSize(wxSize(750, 550)); // Minimalna wielkość okna

    Layout(); // Zastosuj układ
}

// Obsługa menu: Nowa gra
void MainFrame::OnNewGame(wxCommandEvent& event)
{
    checkerPanel->InitializeBoard();    // Zresetuj planszę
    redTimerText->SetLabel("10:00");    // Zresetuj timer czerwonego
    blackTimerText->SetLabel("10:00");  // Zresetuj timer czarnego
    pauseButton->SetLabel("Pauza");     // Zresetuj tekst przycisku pauzy
}

// Obsługa przycisku: Reset
void MainFrame::OnReset(wxCommandEvent& event)
{
    checkerPanel->InitializeBoard();    // Zresetuj planszę
    redTimerText->SetLabel("10:00");    // Zresetuj timer czerwonego
    blackTimerText->SetLabel("10:00");  // Zresetuj timer czarnego
    pauseButton->SetLabel("Pauza");     // Zresetuj tekst przycisku pauzy
}

// Obsługa przycisku: Pauza/Wznów
void MainFrame::OnPauseResume(wxCommandEvent& event)
{
    static bool isPaused = false; // Stan pauzy

    if (isPaused) {
        // Wznów grę
        checkerPanel->ResumeTimer();
        pauseButton->SetLabel("Pauza");
        isPaused = false;
    }
    else {
        // Zatrzymaj grę
        checkerPanel->PauseTimer();
        pauseButton->SetLabel("Wznów");
        isPaused = true;
    }
}

// Obsługa menu: Wyjście
void MainFrame::OnExit(wxCommandEvent& event)
{
    Close(true); // Zamknij aplikację
}

// Aktualizuj wyświetlanie timera czerwonego gracza
void MainFrame::UpdateRedTimer(const wxString& timeStr)
{
    if (redTimerText) {
        redTimerText->SetLabel(timeStr);
        redTimerText->Refresh(); // Wymuś odświeżenie
        redTimerText->Update();
    }
}

// Aktualizuj wyświetlanie timera czarnego gracza
void MainFrame::UpdateBlackTimer(const wxString& timeStr)
{
    if (blackTimerText) {
        blackTimerText->SetLabel(timeStr);
        blackTimerText->Refresh(); // Wymuś odświeżenie
        blackTimerText->Update();
    }
}

// Obsługa zmiany typu gracza (człowiek/komputer)
void MainFrame::OnPlayerTypeChange(wxCommandEvent& event)
{
    // Pobierz wybór typu gracza
    bool redIsComputer = (redPlayerChoice->GetSelection() == 1);   // 1 = Komputer
    bool blackIsComputer = (blackPlayerChoice->GetSelection() == 1); // 1 = Komputer

    // Utwórz nowych graczy odpowiedniego typu
    Player* newRedPlayer = redIsComputer ?
        static_cast<Player*>(new ComputerPlayer(1)) :  // Komputer
        static_cast<Player*>(new HumanPlayer(1));      // Człowiek

    Player* newBlackPlayer = blackIsComputer ?
        static_cast<Player*>(new ComputerPlayer(3)) :  // Komputer
        static_cast<Player*>(new HumanPlayer(3));      // Człowiek

    // Zamień graczy w panelu gry
    delete checkerPanel->redPlayer;    // Usuń starego gracza
    delete checkerPanel->blackPlayer;  // Usuń starego gracza
    checkerPanel->redPlayer = newRedPlayer;    // Ustaw nowego gracza
    checkerPanel->blackPlayer = newBlackPlayer; // Ustaw nowego gracza

    // Zresetuj grę z nowymi graczami
    checkerPanel->InitializeBoard();
}