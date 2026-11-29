#include "physics.h"
#include "switches.h"
#include "util.h"



// Maximum possible score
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

    // Validate floor and room numbers
    if (fromF < 1 || fromF > NUM_FLOORS ||
        toF < 1 || toF > NUM_FLOORS ||
        fromR < 1 || fromR > ROOMS_PER_FLOOR ||
        toR < 1 || toR > ROOMS_PER_FLOOR)
    {
        return false;
    }

    // A room cannot connect to itself
    if (fromF == toF && fromR == toR)
    {
        return false;
    }

    // Check horizontal connections
    if (fromF == toF)
    {
        if (horizontalConn == nullptr)
        {
            return false;
        }

        int connectionIndex;

        if (toR == fromR + 1)
        {
            connectionIndex = fromR - 1;
        }
        else if (toR == fromR - 1)
        {
            connectionIndex = toR - 1;
        }
        else
        {
            return false;
        }

        outConnType = horizontalConn[fromF - 1][connectionIndex];

        if (outConnType == CONN_NONE ||
            outConnType == CONN_SOLID_WALL)
        {
            outConnType = CONN_NONE;
            return false;
        }

        return true;
    }

    // Check stairs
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

       // Check Lift 1: rooms 2 and 3 of floor 1 <-> rooms 2 and 3 of floor 2
    bool bothInLift1Rooms = (fromR == 2 || fromR == 3) &&
                            (toR == 2 || toR == 3);

    if (bothInLift1Rooms &&
        ((fromF == 1 && toF == 2) || (fromF == 2 && toF == 1)))
    {
        outConnType = CONN_LIFT1;
        return true;
    }

    // Check Lift 2
    if ((fromF == 2 && fromR == 4 && toF == 4 && toR == 4) ||
        (fromF == 4 && fromR == 4 && toF == 2 && toR == 4) ||
        (fromF == 4 && fromR == 4 && toF == 5 && toR == 4) ||
        (fromF == 5 && fromR == 4 && toF == 4 && toR == 4))
    {
        outConnType = CONN_LIFT2;
        return true;
    }

    return false;
}

bool canTraverse(int targetFloor, int targetRoom, char connType,
                 const char inventory[MAX_INVENTORY_CAPACITY],
                 int inventoryCount,
                 int emergencyTripsLeft,
                 bool lift2Operational)
{
    // Validate destination
    if (targetFloor < 1 || targetFloor > NUM_FLOORS ||
        targetRoom < 1 || targetRoom > ROOMS_PER_FLOOR)
    {
        return false;
    }

    // Validate inventory
    if (inventory == nullptr ||
        inventoryCount < 0 ||
        inventoryCount > MAX_INVENTORY_CAPACITY)
    {
        return false;
    }

    // Ordinary door
    if (connType == CONN_DOOR)
    {
        return true;
    }

    // Window
    if (connType == CONN_WINDOW)
    {
        return true;
    }

    // Locked door requires Master Key
    if (connType == CONN_LOCKED_DOOR)
    {
        return unlockFloor3Door(inventory, inventoryCount);
    }

    // Stairs
    if (connType == CONN_STAIRS)
    {
        return true;
    }

    // Lift 1 connects floors 1 and 2 at room 3
    if (connType == CONN_LIFT1)
    {
        if (targetRoom != 2 && targetRoom != 3)        {
            return false;
        }

        if (targetFloor == 1)
        {
            return canUseLift1(1, 2);
        }

        if (targetFloor == 2)
        {
            return canUseLift1(2, 1);
        }

        return false;
    }

    // Lift 2 connects floors 2, 4 and 5 at room 4
    if (connType == CONN_LIFT2)
    {
        if (targetRoom != 4)
        {
            return false;
        }

        if (targetFloor == 2)
        {
            return canUseLift2(2, 4, lift2Operational,
                               emergencyTripsLeft);
        }

        if (targetFloor == 4)
        {
            return canUseLift2(4, 2, lift2Operational,
                               emergencyTripsLeft);
        }

        if (targetFloor == 5)
        {
            return canUseLift2(5, 2, lift2Operational,
                               emergencyTripsLeft);
        }

        return false;
    }

    // Unknown connection type
    return false;
}


void applyResourceDelta(int& energy, int& time,
                        int deltaEnergy, int deltaTime)
{
    energy = clampInt(energy + deltaEnergy, 0, MAX_ENERGY);

    time = clampInt(time + deltaTime, 0, MAX_TIME);
}




void applyScoreDelta(int& score, int deltaScore)
{
    score = clampInt(score + deltaScore, 0, MAX_SCORE);
}



bool hasItem(const char inventory[MAX_INVENTORY_CAPACITY],
             int inventoryCount, char itemSymbol)
{
    if (inventory == nullptr)
    {
        return false;
    }

    if (inventoryCount < 0 ||
        inventoryCount > MAX_INVENTORY_CAPACITY)
    {
        return false;
    }

    if (itemSymbol == ENT_NONE)
    {
        return false;
    }

    for (int i = 0; i < inventoryCount; i++)
    {
        if (inventory[i] == itemSymbol)
        {
            return true;
        }
    }

    return false;
}
bool addItem(char inventory[MAX_INVENTORY_CAPACITY],
             int& inventoryCount, char itemSymbol)
{
    if (inventory == nullptr)
    {
        return false;
    }

    if (inventoryCount < 0 ||
        inventoryCount > MAX_INVENTORY_CAPACITY)
    {
        return false;
    }

    if (itemSymbol == ENT_NONE)
    {
        return false;
    }

    // Check whether inventory is full
    if (inventoryCount == MAX_INVENTORY_CAPACITY)
    {
        return false;
    }

    inventory[inventoryCount] = itemSymbol;
    inventoryCount++;

    return true;
}

bool removeItem(char inventory[MAX_INVENTORY_CAPACITY],
                int& inventoryCount, char itemSymbol)
{
    if (inventory == nullptr)
    {
        return false;
    }

    if (inventoryCount < 0 ||
        inventoryCount > MAX_INVENTORY_CAPACITY)
    {
        return false;
    }

    if (itemSymbol == ENT_NONE)
    {
        return false;
    }

    // Find the item
    int itemPosition = -1;

    for (int i = 0; i < inventoryCount; i++)
    {
        if (inventory[i] == itemSymbol)
        {
            itemPosition = i;
            break;
        }
    }

    // Item was not found
    if (itemPosition == -1)
    {
        return false;
    }

    // Shift remaining items one position to the left
    for (int i = itemPosition; i < inventoryCount - 1; i++)
    {
        inventory[i] = inventory[i + 1];
    }

    // Reduce inventory count
    inventoryCount--;

    // Clear the unused position
    inventory[inventoryCount] = ENT_NONE;

    return true;
}
