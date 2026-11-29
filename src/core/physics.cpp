#include "physics.h"
#include "switches.h"
#include "util.h"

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

bool isDirectlyConnected(int fromF, int fromR, int toF, int toR,
                         const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                         char& outConnType)
{
    outConnType = CONN_NONE;

    if (fromF < 1 || fromF > NUM_FLOORS ||
        toF < 1 || toF > NUM_FLOORS ||
        fromR < 1 || fromR > ROOMS_PER_FLOOR ||
        toR < 1 || toR > ROOMS_PER_FLOOR)
        return false;

    if (fromF == toF && fromR == toR) return false;

    // horizontal (same floor, adjacent rooms)
    if (fromF == toF)
    {
        if (horizontalConn == nullptr) return false;

        int idx;
        if (toR == fromR + 1)      idx = fromR - 1;
        else if (toR == fromR - 1) idx = toR - 1;
        else return false;

        outConnType = horizontalConn[fromF - 1][idx];
        if (outConnType == CONN_NONE || outConnType == CONN_SOLID_WALL)
        {
            outConnType = CONN_NONE;
            return false;
        }
        return true;
    }

    // stairs: S1 F1-R1 <-> F2-R1, S2 F2-R1 <-> F3-R1, S3 F4-R1 <-> F5-R1
    if ((fromF == 1 && fromR == 1 && toF == 2 && toR == 1) ||
        (fromF == 2 && fromR == 1 && toF == 1 && toR == 1) ||
        (fromF == 2 && fromR == 1 && toF == 3 && toR == 1) ||
        (fromF == 3 && fromR == 1 && toF == 2 && toR == 1) ||
        (fromF == 4 && fromR == 1 && toF == 5 && toR == 1) ||
        (fromF == 5 && fromR == 1 && toF == 4 && toR == 1))
    {
        outConnType = CONN_STAIRS;
        return true;
    }

    // Lift 1: rooms 2-3 on floors 1-2
    bool bothLift1Rooms = (fromR == 2 || fromR == 3) && (toR == 2 || toR == 3);
    if (bothLift1Rooms &&
        ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1)))
    {
        outConnType = CONN_LIFT1;
        return true;
    }

    // Lift 2: room 4 on floors 2, 4, 5
    if ((fromF == 2 && fromR == 4 && toF == 4 && toR == 4) ||
        (fromF == 4 && fromR == 4 && toF == 2 && toR == 4) ||
        (fromF == 4 && fromR == 4 && toF == 5 && toR == 4) ||
        (fromF == 5 && fromR == 4 && toF == 4 && toR == 4) ||
        (fromF == 2 && fromR == 4 && toF == 5 && toR == 4) ||
        (fromF == 5 && fromR == 4 && toF == 2 && toR == 4))
    {
        outConnType = CONN_LIFT2;
        return true;
    }

    return false;
}

bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                 int emergencyTripsLeft, bool lift2Operational)
{
    if (targetFloor < 1 || targetFloor > NUM_FLOORS ||
        targetRoom < 1 || targetRoom > ROOMS_PER_FLOOR)
        return false;

    if (inventory == nullptr || inventoryCount < 0 ||
        inventoryCount > MAX_INVENTORY_CAPACITY)
        return false;

    if (connType == CONN_DOOR || connType == CONN_WINDOW || connType == CONN_STAIRS)
        return true;

    // locked door between F3-R1 and F3-R2 needs Master Key
    if (connType == CONN_LOCKED_DOOR)
        return unlockFloor3Door(inventory, inventoryCount);

    // Lift 1: always works between floors 1-2
    if (connType == CONN_LIFT1)
    {
        if (targetRoom != 2 && targetRoom != 3) return false;
        if (targetFloor == 1) return canUseLift1(2, 1);
        if (targetFloor == 2) return canUseLift1(1, 2);
        return false;
    }

    // Lift 2: needs Fuse installed + Lift Pass, or emergency trips
    if (connType == CONN_LIFT2)
    {
        if (targetRoom != 4) return false;

        // We just need any valid pair of connected floors;
        // isDirectlyConnected already verified the floor pair is valid
        if (targetFloor == 2)
            return canUseLift2(4, 2, lift2Operational, emergencyTripsLeft);
        if (targetFloor == 4)
            return canUseLift2(2, 4, lift2Operational, emergencyTripsLeft);
        if (targetFloor == 5)
            return canUseLift2(4, 5, lift2Operational, emergencyTripsLeft);
        return false;
    }

    return false;
}

void applyResourceDelta(int& energy, int& time, int deltaEnergy, int deltaTime)
{
    energy = clampInt(energy + deltaEnergy, 0, MAX_ENERGY);
    time   = clampInt(time + deltaTime, 0, MAX_TIME);
}

void applyScoreDelta(int& score, int deltaScore)
{
    score = clampInt(score + deltaScore, 0, MAX_SCORE);
}

bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount, char itemSymbol)
{
    if (inventory == nullptr) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;
    if (itemSymbol == ENT_NONE) return false;

    for (int i = 0; i < inventoryCount; i++)
        if (inventory[i] == itemSymbol) return true;
    return false;
}

bool addItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol)
{
    if (inventory == nullptr) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;
    if (itemSymbol == ENT_NONE) return false;
    if (inventoryCount == MAX_INVENTORY_CAPACITY) return false;

    inventory[inventoryCount] = itemSymbol;
    inventoryCount++;
    return true;
}

bool removeItem(char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount, char itemSymbol)
{
    if (inventory == nullptr) return false;
    if (inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY) return false;
    if (itemSymbol == ENT_NONE) return false;

    int pos = -1;
    for (int i = 0; i < inventoryCount; i++)
    {
        if (inventory[i] == itemSymbol) { pos = i; break; }
    }
    if (pos == -1) return false;

    for (int i = pos; i < inventoryCount - 1; i++)
        inventory[i] = inventory[i + 1];
    inventoryCount--;
    inventory[inventoryCount] = ENT_NONE;
    return true;
}
