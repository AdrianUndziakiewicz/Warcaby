#pragma once
#include "MainFrame.h" // Include dla struktury CheckerMove

// Klasa bazowa dla graczy
class Player {
public:
    Player(int playerType);
    virtual ~Player();

    // Metoda wirtualna do wykonania ruchu
    virtual CheckerMove GetMove(CheckerPanel* board) = 0;

    // Metoda do sprawdzenia czy gracz jest komputerem
    virtual bool IsComputer() const = 0;

    // Getter dla typu gracza
    int GetPlayerType() const { return playerType; }

protected:
    int playerType; // 1 = czerwony, 3 = czarny
};
