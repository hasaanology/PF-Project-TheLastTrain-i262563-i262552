#include "logger.h"
#include <iostream>
#include <fstream>
#include <iomanip>
#include <string>
#include <cctype>
using namespace std;

static const int MAX_EMERGENCY_TRIPS = 3;

static const int MAX_POSSIBLE_SCORE =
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

static const char VALID_SYMBOLS[] = "<)\\4*~;(!%$27^@&";

static const char* OBJECTIVE_KEYS[NUM_OBJECTIVES] = {
    "OBJ_MASTER_KEY", "OBJ_CLUE_4", "OBJ_CLUE_2", "OBJ_CLUE_7",
    "OBJ_CABINET_UNLOCKED", "OBJ_TRAIN_KEY", "OBJ_FUSE_COLLECTED",
    "OBJ_FUSE_INSTALLED", "OBJ_LIFT_PASS", "OBJ_LIFT2_ACTIVE",
    "OBJ_PASSENGER_RESCUED", "OBJ_CAT_CARRIER", "OBJ_CAT_SECURED",
    "OBJ_TRAIN_PREPARED", "OBJ_MISSION_WON", "OBJ_MISSION_FAILED"
};

static const char* OBJECTIVE_NAMES[NUM_OBJECTIVES] = {
    "Master Key collected",
    "Clue digit 4 found",
    "Clue digit 2 found",
    "Clue digit 7 found",
    "Cabinet unlocked (code 427)",
    "Train Key acquired",
    "Fuse collected",
    "Fuse installed at Control Panel",
    "Lift Pass collected",
    "Lift 2 active",
    "Injured passenger rescued",
    "Cat Carrier collected",
    "Cat secured",
    "Train prepared and boarded",
    "Mission won",
    "Mission failed"
};

static const int OBJECTIVE_POINTS[NUM_OBJECTIVES] = {
    SCORE_KEY_COLLECT,
    SCORE_CLUE_FOUND,
    SCORE_CLUE_FOUND,
    SCORE_CLUE_FOUND,
    SCORE_CABINET_UNLOCK,
    SCORE_TRAIN_KEY,
    0,
    SCORE_INSTALL_FUSE,
    SCORE_LIFT_PASS,
    0,
    SCORE_RESCUE_PASSENGER,
    0,
    SCORE_SECURE_CAT,
    SCORE_PREPARE_TRAIN,
    0,
    0
};

bool saveGameStateToFile(const char* filename,
                         int playerFloor, int playerRoom,
                         int energy, int time, int score,
                         const char inventory[MAX_INVENTORY_CAPACITY],
                         int inventoryCount,
                         const bool objectives[NUM_OBJECTIVES],
                         int emergencyTripsLeft,
                         const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                         const int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    if (filename == nullptr || inventory == nullptr || objectives == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr)
        return false;

    if (playerFloor < 1 || playerFloor > NUM_FLOORS ||
        playerRoom < 1 || playerRoom > ROOMS_PER_FLOOR ||
        inventoryCount < 0 || inventoryCount > MAX_INVENTORY_CAPACITY ||
        energy < 0 || energy > MAX_ENERGY ||
        time < 0 || time > MAX_TIME ||
        score < 0 || score > MAX_POSSIBLE_SCORE ||
        emergencyTripsLeft < 0 || emergencyTripsLeft > MAX_EMERGENCY_TRIPS)
        return false;

    string validSymbols = VALID_SYMBOLS;

    for (int i = 0; i < inventoryCount; i++)
    {
        if (validSymbols.find(inventory[i]) == string::npos)
            return false;
    }

    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            if (entityCounts[f][r] < 0 || entityCounts[f][r] > MAX_ENTITIES_PER_ROOM)
                return false;

            for (int i = 0; i < entityCounts[f][r]; i++)
            {
                if (validSymbols.find(roomEntities[f][r][i]) == string::npos)
                    return false;
            }
        }
    }

    ofstream file(filename);
    if (!file.is_open()) return false;

    file << "THE LAST TRAIN SAVE FILE" << endl;
    file << "PLAYER_FLOOR: " << playerFloor << endl;
    file << "PLAYER_ROOM: " << playerRoom << endl;
    file << "ENERGY: " << energy << endl;
    file << "TIME: " << time << endl;
    file << "SCORE: " << score << endl;
    file << "EMERGENCY_TRIPS_LEFT: " << emergencyTripsLeft << endl;
    file << "INVENTORY_COUNT: " << inventoryCount << endl;

    file << "INVENTORY:";
    if (inventoryCount == 0) file << " NONE";
    for (int i = 0; i < inventoryCount; i++) file << " " << inventory[i];
    file << endl;

    for (int i = 0; i < NUM_OBJECTIVES; i++)
    {
        file << OBJECTIVE_KEYS[i] << ": " << (objectives[i] ? "YES" : "NO") << endl;
    }

    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            int count = entityCounts[f][r];
            file << "ROOM_F" << (f + 1) << "_R" << (r + 1) << ":";
            if (count == 0) file << " NONE";
            for (int i = 0; i < count; i++) file << " " << roomEntities[f][r][i];
            file << endl;
        }
    }

    file.close();
    return !file.fail();
}

bool loadGameStateFromFile(const char* filename,
                           int& playerFloor, int& playerRoom,
                           int& energy, int& time, int& score,
                           char inventory[MAX_INVENTORY_CAPACITY],
                           int& inventoryCount,
                           bool objectives[NUM_OBJECTIVES],
                           int& emergencyTripsLeft,
                           char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                           int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    if (filename == nullptr || inventory == nullptr || objectives == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr)
        return false;

    ifstream file(filename);
    if (!file.is_open()) return false;

    const int NUMBER_KEYS = 7;
    const char* numberKeys[NUMBER_KEYS] = {
        "PLAYER_FLOOR", "PLAYER_ROOM", "ENERGY", "TIME",
        "SCORE", "EMERGENCY_TRIPS_LEFT", "INVENTORY_COUNT"
    };

    int numberValues[NUMBER_KEYS] = { 0 };
    bool numberFound[NUMBER_KEYS] = { false };

    char loadedInventory[MAX_INVENTORY_CAPACITY];
    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) loadedInventory[i] = ENT_NONE;
    int loadedInventorySymbols = 0;
    bool inventoryFound = false;

    bool loadedObjectives[NUM_OBJECTIVES] = { false };
    bool objectiveFound[NUM_OBJECTIVES] = { false };

    char loadedEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int loadedCounts[NUM_FLOORS][ROOMS_PER_FLOOR] = { 0 };
    bool roomFound[NUM_FLOORS][ROOMS_PER_FLOOR] = { false };

    for (int f = 0; f < NUM_FLOORS; f++)
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            for (int i = 0; i < MAX_ENTITIES_PER_ROOM; i++)
                loadedEntities[f][r][i] = ENT_NONE;

    bool headerFound = false;
    string validSymbols = VALID_SYMBOLS;

    const int LIST_SIZE = (MAX_INVENTORY_CAPACITY > MAX_ENTITIES_PER_ROOM)
                          ? MAX_INVENTORY_CAPACITY : MAX_ENTITIES_PER_ROOM;

    string line;
    while (getline(file, line))
    {
        if (!line.empty() && line[line.length() - 1] == '\r')
            line.erase(line.length() - 1);

        size_t start = line.find_first_not_of(" \t");
        if (start == string::npos) continue;
        size_t end = line.find_last_not_of(" \t");
        line = line.substr(start, end - start + 1);

        if (line == "THE LAST TRAIN SAVE FILE")
        {
            if (headerFound) return false;
            headerFound = true;
            continue;
        }
        if (!headerFound) return false;

        size_t colon = line.find(':');
        if (colon == string::npos) return false;

        string key = line.substr(0, colon);
        string value = line.substr(colon + 1);

        size_t keyStart = key.find_first_not_of(" \t");
        if (keyStart == string::npos) return false;
        key = key.substr(keyStart, key.find_last_not_of(" \t") - keyStart + 1);

        size_t valStart = value.find_first_not_of(" \t");
        if (valStart == string::npos) value = "";
        else value = value.substr(valStart, value.find_last_not_of(" \t") - valStart + 1);

        for (int i = 0; i < (int)key.length(); i++)
            key[i] = (char)toupper((unsigned char)key[i]);
        for (int i = 0; i < (int)value.length(); i++)
            value[i] = (char)toupper((unsigned char)value[i]);

        int numberIndex = -1;
        for (int i = 0; i < NUMBER_KEYS; i++)
        {
            if (key == numberKeys[i]) { numberIndex = i; break; }
        }

        int objectiveIndex = -1;
        for (int i = 0; i < NUM_OBJECTIVES; i++)
        {
            if (key == OBJECTIVE_KEYS[i]) { objectiveIndex = i; break; }
        }

        bool isInventoryKey = (key == "INVENTORY");

        int roomFloorIdx = -1;
        int roomIdx = -1;
        if (key.length() == 10 &&
            key.substr(0, 6) == "ROOM_F" && isdigit((unsigned char)key[6]) &&
            key.substr(7, 2) == "_R" && isdigit((unsigned char)key[9]))
        {
            int f = key[6] - '0';
            int r = key[9] - '0';
            if (f >= 1 && f <= NUM_FLOORS && r >= 1 && r <= ROOMS_PER_FLOOR)
            {
                roomFloorIdx = f - 1;
                roomIdx = r - 1;
            }
        }

        if (numberIndex >= 0)
        {
            if (numberFound[numberIndex]) return false;

            bool validNum = (value.length() > 0 && value.length() <= 9);
            for (int i = 0; i < (int)value.length(); i++)
            {
                if (!isdigit((unsigned char)value[i])) validNum = false;
            }
            if (!validNum) return false;

            numberValues[numberIndex] = stoi(value);
            numberFound[numberIndex] = true;
        }
        else if (objectiveIndex >= 0)
        {
            if (objectiveFound[objectiveIndex]) return false;

            if (value == "YES")      loadedObjectives[objectiveIndex] = true;
            else if (value == "NO")  loadedObjectives[objectiveIndex] = false;
            else return false;

            objectiveFound[objectiveIndex] = true;
        }
        else if (isInventoryKey || roomIdx >= 0)
        {
            if (isInventoryKey && inventoryFound) return false;
            if (!isInventoryKey && roomFound[roomFloorIdx][roomIdx]) return false;

            int listLimit = isInventoryKey ? MAX_INVENTORY_CAPACITY : MAX_ENTITIES_PER_ROOM;
            char list[LIST_SIZE];
            int listCount = 0;

            if (value != "NONE")
            {
                for (int i = 0; i < (int)value.length(); i++)
                {
                    char ch = value[i];
                    if (ch == ' ' || ch == '\t') continue;
                    if (validSymbols.find(ch) == string::npos || listCount >= listLimit)
                        return false;
                    list[listCount++] = ch;
                }
            }

            if (isInventoryKey)
            {
                for (int i = 0; i < listCount; i++) loadedInventory[i] = list[i];
                loadedInventorySymbols = listCount;
                inventoryFound = true;
            }
            else
            {
                for (int i = 0; i < listCount; i++)
                    loadedEntities[roomFloorIdx][roomIdx][i] = list[i];
                loadedCounts[roomFloorIdx][roomIdx] = listCount;
                roomFound[roomFloorIdx][roomIdx] = true;
            }
        }
        else
        {
            return false;
        }
    }

    if (file.bad() || !headerFound || !inventoryFound) return false;

    for (int i = 0; i < NUMBER_KEYS; i++)
        if (!numberFound[i]) return false;
    for (int i = 0; i < NUM_OBJECTIVES; i++)
        if (!objectiveFound[i]) return false;
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            if (!roomFound[f][r]) return false;

    int floorVal = numberValues[0];
    int roomVal  = numberValues[1];
    int energyVal = numberValues[2];
    int timeVal   = numberValues[3];
    int scoreVal  = numberValues[4];
    int tripsVal  = numberValues[5];
    int invCountVal = numberValues[6];

    if (floorVal < 1 || floorVal > NUM_FLOORS ||
        roomVal < 1 || roomVal > ROOMS_PER_FLOOR)
        return false;
    if (energyVal < 0 || energyVal > MAX_ENERGY) return false;
    if (timeVal < 0 || timeVal > MAX_TIME) return false;
    if (scoreVal < 0 || scoreVal > MAX_POSSIBLE_SCORE) return false;
    if (tripsVal < 0 || tripsVal > MAX_EMERGENCY_TRIPS) return false;
    if (invCountVal < 0 || invCountVal > MAX_INVENTORY_CAPACITY ||
        invCountVal != loadedInventorySymbols)
        return false;

    playerFloor = floorVal;
    playerRoom  = roomVal;
    energy = energyVal;
    time   = timeVal;
    score  = scoreVal;
    emergencyTripsLeft = tripsVal;
    inventoryCount = invCountVal;

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++)
        inventory[i] = loadedInventory[i];
    for (int i = 0; i < NUM_OBJECTIVES; i++)
        objectives[i] = loadedObjectives[i];
    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            entityCounts[f][r] = loadedCounts[f][r];
            for (int i = 0; i < MAX_ENTITIES_PER_ROOM; i++)
                roomEntities[f][r][i] = loadedEntities[f][r][i];
        }
    }

    return true;
}

void writeGameSummaryReport(const char* filename,
                            int score, int remainingEnergy, int remainingTime,
                            const bool objectives[NUM_OBJECTIVES],
                            bool victory)
{
    if (filename == nullptr || objectives == nullptr)
    {
        cout << "Warning: cannot write summary report (missing arguments)." << endl;
        return;
    }

    ofstream file(filename);
    if (!file.is_open())
    {
        cout << "Warning: could not write the summary report to " << filename << endl;
        return;
    }

    file << "===========================================" << endl;
    file << "        THE LAST TRAIN - GAME SUMMARY" << endl;
    file << "===========================================" << endl;
    file << endl;

    file << "FINAL RESULT" << endl;
    if (victory)
    {
        file << "  Result           : VICTORY" << endl;
    }
    else
    {
        file << "  Result           : DEFEAT" << endl;
        if (remainingEnergy <= 0 && remainingTime <= 0)
            file << "  Reason           : Energy and Time both reached 0" << endl;
        else if (remainingEnergy <= 0)
            file << "  Reason           : Energy reached 0" << endl;
        else if (remainingTime <= 0)
            file << "  Reason           : Time reached 0" << endl;
        else
            file << "  Reason           : Mission ended before it was completed" << endl;
    }

    file << "  Final score      : " << score << " / " << MAX_POSSIBLE_SCORE << endl;
    file << "  Remaining energy : " << remainingEnergy << endl;
    file << "  Remaining time   : " << remainingTime << endl;
    file << endl;

    file << "OBJECTIVE CHECKLIST" << endl;

    int doneCount = 0;
    int expectedScore = 0;

    for (int i = 0; i < OBJ_MISSION_WON; i++)
    {
        if (objectives[i])
        {
            file << "  [X] ";
            doneCount++;
            expectedScore += OBJECTIVE_POINTS[i];
        }
        else
        {
            file << "  [ ] ";
        }

        if (OBJECTIVE_POINTS[i] > 0)
            file << left << setw(34) << OBJECTIVE_NAMES[i] << "(+" << OBJECTIVE_POINTS[i] << ")" << endl;
        else
            file << OBJECTIVE_NAMES[i] << endl;
    }

    if (victory)
    {
        file << "  [X] " << left << setw(34) << "Full mission victory bonus"
             << "(+" << SCORE_MISSION_VICTORY << ")" << endl;
        expectedScore += SCORE_MISSION_VICTORY;
    }
    else
    {
        file << "  [ ] " << left << setw(34) << "Full mission victory bonus"
             << "(+" << SCORE_MISSION_VICTORY << ")" << endl;
    }

    file << endl;
    file << "  Objectives completed : " << doneCount << " / " << OBJ_MISSION_WON << endl;
    file << endl;

    file << "SESSION AUDIT" << endl;
    file << "  Score expected from the objectives : " << expectedScore << endl;
    file << "  Score reported by the game         : " << score << endl;
    file << "  Score check     : " << (expectedScore == score ? "PASSED" : "MISMATCH") << endl;

    file << "  Resource check  : ";
    if (remainingEnergy >= 0 && remainingEnergy <= MAX_ENERGY &&
        remainingTime >= 0 && remainingTime <= MAX_TIME)
        file << "PASSED (Energy and Time are within their valid limits)" << endl;
    else
        file << "OUT OF RANGE" << endl;

    file << "  Result check    : ";
    if (victory && !objectives[OBJ_TRAIN_PREPARED])
        file << "INCONSISTENT (victory without the train prepared)" << endl;
    else if (victory && (remainingEnergy < 0 || remainingTime < 0))
        file << "INCONSISTENT (victory with negative Energy or Time)" << endl;
    else
        file << "PASSED" << endl;

    file << endl;
    file << "===========================================" << endl;
    file << "                END OF REPORT" << endl;
    file << "===========================================" << endl;

    file.close();
    if (file.fail())
        cout << "Warning: an error occurred while writing the summary report." << endl;
}
