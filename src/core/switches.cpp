#include "switches.h"
#include <cstring>

static const int MAX_EMERGENCY_TRIPS = 3;

static const int MAX_SCORE =
    SCORE_KEY_COLLECT +
    3 * SCORE_CLUE_FOUND +
    SCORE_CABINET_UNLOCK +
    SCORE_TRAIN_KEY +
    SCORE_RESCUE_PASSENGER +
    SCORE_SECURE_CAT +
    SCORE_INSTALL_FUSE +
    SCORE_LIFT_PASS +
    SCORE_PREPARE_TRAIN +
    SCORE_MISSION_VICTORY;

bool canUseLift1(int fromFloor, int toFloor)
{
    if (fromFloor < 1 || fromFloor > NUM_FLOORS) return false;
    if (toFloor < 1 || toFloor > NUM_FLOORS) return false;

    // Lift 1 connects floors 1 and 2 only
    return (fromFloor == 1 && toFloor == 2) ||
           (fromFloor == 2 && toFloor == 1);
}

bool canUseLift2(int fromFloor, int toFloor,
                 bool lift2Operational, int emergencyTripsLeft)
{
    if (fromFloor < 1 || fromFloor > NUM_FLOORS) return false;
    if (toFloor < 1 || toFloor > NUM_FLOORS) return false;
    if (emergencyTripsLeft < 0 || emergencyTripsLeft > MAX_EMERGENCY_TRIPS) return false;

    // Lift 2 connects floors 2, 4, and 5 (bypasses floor 3)
    bool connected =
        (fromFloor == 2 && toFloor == 4) || (fromFloor == 4 && toFloor == 2) ||
        (fromFloor == 2 && toFloor == 5) || (fromFloor == 5 && toFloor == 2) ||
        (fromFloor == 4 && toFloor == 5) || (fromFloor == 5 && toFloor == 4);

    if (!connected) return false;
    if (lift2Operational) return true;

    // emergency trip required when not repaired
    return emergencyTripsLeft > 0;
}

bool unlockFloor3Door(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount)
{
    if (inventory == nullptr) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;

    for (int i = 0; i < inventoryCount; i++)
    {
        if (inventory[i] == ENT_MASTER_KEY) return true;
    }
    return false;
}

bool installFuseControlPanel(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                             bool objectives[NUM_OBJECTIVES], int& score)
{
    if (inventory == nullptr || objectives == nullptr) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;
    if (score < 0 || score > MAX_SCORE - SCORE_INSTALL_FUSE) return false;
    if (objectives[OBJ_FUSE_INSTALLED]) return false;
    if (!objectives[OBJ_FUSE_COLLECTED]) return false;

    // find the Fuse in inventory
    int pos = -1;
    for (int i = 0; i < inventoryCount; i++)
    {
        if (inventory[i] == ENT_FUSE) { pos = i; break; }
    }
    if (pos == -1) return false;

    // remove it
    for (int i = pos; i < inventoryCount - 1; i++)
        inventory[i] = inventory[i + 1];
    inventoryCount--;
    inventory[inventoryCount] = ENT_NONE;

    objectives[OBJ_FUSE_INSTALLED] = true;
    score += SCORE_INSTALL_FUSE;
    return true;
}

bool verifyCabinetCode(const char* enteredCode, const bool objectives[NUM_OBJECTIVES])
{
    if (enteredCode == nullptr || objectives == nullptr) return false;
    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7])
        return false;
    return strcmp(enteredCode, "427") == 0;
}
