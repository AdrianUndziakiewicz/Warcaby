#pragma once
#include "Gracz.hpp"

class HumanPlayer : public Player {
public:
    HumanPlayer(int playerType);
    virtual ~HumanPlayer();

    // Implementacja metody GetMove dla gracza ludzkiego
    virtual CheckerMove GetMove(CheckerPanel* board) override;

    // Implementacja metody IsComputer
    virtual bool IsComputer() const override { return false; }

    // Metody do obs³ugi wyboru pionka i pola docelowego
    void SetSelectedPiece(int row, int col);
    void ClearSelection();
    bool HasSelectedPiece() const;
    int GetSelectedRow() const;
    int GetSelectedCol() const;

private:
    bool pieceSelected;
    int selectedRow;
    int selectedCol;
};
