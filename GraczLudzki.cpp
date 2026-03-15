#include "GraczLudzki.hpp"

HumanPlayer::HumanPlayer(int playerType) : Player(playerType), pieceSelected(false), selectedRow(-1), selectedCol(-1) {
}

HumanPlayer::~HumanPlayer() {
}

CheckerMove HumanPlayer::GetMove(CheckerPanel* board) {
    // Gracz ludzki nie u¿ywa tej metody bezpoœrednio - ruchy s¹ obs³ugiwane przez zdarzenia myszy
    return CheckerMove();
}

void HumanPlayer::SetSelectedPiece(int row, int col) {
    selectedRow = row;
    selectedCol = col;
    pieceSelected = true;
}

void HumanPlayer::ClearSelection() {
    pieceSelected = false;
    selectedRow = -1;
    selectedCol = -1;
}

bool HumanPlayer::HasSelectedPiece() const {
    return pieceSelected;
}

int HumanPlayer::GetSelectedRow() const {
    return selectedRow;
}

int HumanPlayer::GetSelectedCol() const {
    return selectedCol;
}
