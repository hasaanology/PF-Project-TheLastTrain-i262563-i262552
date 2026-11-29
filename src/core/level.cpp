#include "level.h"
#include "util.h"
#include <iostream>
#include <fstream>
#include <string>
#include <cctype>
using namespace std;

bool loadBuildingMap(const char* filename,
                     char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                     int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    if (filename == nullptr || horizontalConn == nullptr ||
        roomEntities == nullptr || entityCounts == nullptr)
        return false;

    // zero out all arrays
    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++)
            horizontalConn[f][c] = CONN_NONE;

        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            entityCounts[f][r] = 0;
            for (int e = 0; e < MAX_ENTITIES_PER_ROOM; e++)
                roomEntities[f][r][e] = ENT_NONE;
        }
    }

    ifstream buildingFile(filename);
    if (!buildingFile.is_open()) return false;

    string line;
    int roomPositions[NUM_FLOORS][ROOMS_PER_FLOOR];
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            roomPositions[f][r] = -1;

    int pendingFloor = -1;

    // expected entities per room (for validation after parsing)
    char expectedEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM] = {
        { {ENT_NONE}, {ENT_MASTER_KEY}, {ENT_NONE}, {ENT_ENERGY_PACK} },
        { {ENT_NONE}, {ENT_NONE}, {ENT_EMERGENCY_TOOLKIT}, {ENT_NONE} },
        { {ENT_NONE}, {ENT_CLUE_4, ENT_FUSE}, {ENT_CAT}, {ENT_CONTROL_PANEL, ENT_LIFT_PASS} },
        { {ENT_PASSENGER}, {ENT_MEDICAL_KIT, ENT_EMERGENCY_CARD}, {ENT_CLUE_2}, {ENT_NONE} },
        { {ENT_CLUE_7, ENT_CABINET_TRAIN_KEY}, {ENT_NONE}, {ENT_CAT_CARRIER}, {ENT_OBSERVATION_TOKEN} }
    };

    bool floorLineFound[NUM_FLOORS] = { false };

    while (getline(buildingFile, line))
    {
        if (line.length() >= MAX_LINE_LEN) { buildingFile.close(); return false; }
        if (line.empty()) continue;

        // parse entity row for the floor whose label line was just read
        if (pendingFloor != -1)
        {
            for (int room = 0; room < ROOMS_PER_FLOOR; room++)
            {
                int startPos = roomPositions[pendingFloor][room];
                int endPos;

                if (room < ROOMS_PER_FLOOR - 1)
                {
                    endPos = roomPositions[pendingFloor][room + 1];
                }
                else
                {
                    // find the right wall of the last room
                    size_t rightWall = line.find('|', static_cast<size_t>(startPos));
                    if (rightWall == string::npos) { buildingFile.close(); return false; }
                    endPos = static_cast<int>(rightWall);
                }

                if (startPos < 0 || startPos >= static_cast<int>(line.length()) ||
                    endPos > static_cast<int>(line.length()) || endPos < startPos)
                {
                    buildingFile.close();
                    return false;
                }

                for (int i = startPos; i < endPos; i++)
                {
                    char ch = line[i];
                    if (isspace(static_cast<unsigned char>(ch)) || ch == '|') continue;

                    switch (ch)
                    {
                        case ENT_MASTER_KEY: case ENT_ENERGY_PACK: case ENT_EMERGENCY_TOOLKIT:
                        case ENT_CLUE_4: case ENT_FUSE: case ENT_CAT: case ENT_CONTROL_PANEL:
                        case ENT_LIFT_PASS: case ENT_PASSENGER: case ENT_MEDICAL_KIT:
                        case ENT_EMERGENCY_CARD: case ENT_CLUE_2: case ENT_CLUE_7:
                        case ENT_CABINET_TRAIN_KEY: case ENT_CAT_CARRIER: case ENT_OBSERVATION_TOKEN:
                            break;
                        default:
                            buildingFile.close(); return false;
                    }

                    if (entityCounts[pendingFloor][room] >= MAX_ENTITIES_PER_ROOM)
                    {
                        buildingFile.close(); return false;
                    }

                    int idx = entityCounts[pendingFloor][room];
                    roomEntities[pendingFloor][room][idx] = ch;
                    entityCounts[pendingFloor][room]++;
                }
            }
            pendingFloor = -1;
        }

        // look for floor label lines (e.g. "F5-R1 ... F5-R4")
        for (int floor = 1; floor <= NUM_FLOORS; floor++)
        {
            for (int r = 0; r < ROOMS_PER_FLOOR; r++)
                roomPositions[floor - 1][r] = -1;

            int foundRooms = 0;
            for (int room = 1; room <= ROOMS_PER_FLOOR; room++)
            {
                string label = "F" + to_string(floor) + "-R" + to_string(room);
                size_t pos = line.find(label);
                if (pos != string::npos)
                {
                    roomPositions[floor - 1][room - 1] = static_cast<int>(pos);
                    foundRooms++;
                }
            }

            if (foundRooms == 0) continue;
            if (foundRooms != ROOMS_PER_FLOOR) continue;

            // validate: labels appear exactly once and in order
            for (int r = 0; r < ROOMS_PER_FLOOR; r++)
            {
                string label = "F" + to_string(floor) + "-R" + to_string(r + 1);
                int pos = roomPositions[floor - 1][r];
                if (pos < 0) { buildingFile.close(); return false; }

                size_t second = line.find(label, static_cast<size_t>(pos + label.length()));
                if (second != string::npos) { buildingFile.close(); return false; }

                if (r > 0 && roomPositions[floor - 1][r] <= roomPositions[floor - 1][r - 1])
                {
                    buildingFile.close(); return false;
                }
            }

            if (floorLineFound[floor - 1]) { buildingFile.close(); return false; }
            if (pendingFloor != -1) { buildingFile.close(); return false; }

            floorLineFound[floor - 1] = true;

            // parse horizontal connections between adjacent rooms
            for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++)
            {
                int start = roomPositions[floor - 1][c] + 5;
                int end = roomPositions[floor - 1][c + 1];
                char connSymbol = CONN_NONE;
                int connCount = 0;

                for (int i = start; i < end; i++)
                {
                    char ch = line[i];
                    if (isspace(static_cast<unsigned char>(ch))) continue;

                    if (ch == 'D' || ch == 'W' || ch == '#')
                    {
                        connSymbol = ch;
                        connCount++;
                    }
                    else if (ch == 'L')
                    {
                        // "L1" / "L2" are lift markers, not locked-door
                        if (i + 1 < end && (line[i + 1] == '1' || line[i + 1] == '2'))
                            i++;
                        else
                        {
                            connSymbol = CONN_LOCKED_DOOR;
                            connCount++;
                        }
                    }
                    else
                    {
                        buildingFile.close(); return false;
                    }
                }
                if (connCount > 1) { buildingFile.close(); return false; }
                horizontalConn[floor - 1][c] = connSymbol;
            }
            pendingFloor = floor - 1;
        }
    }

    if (buildingFile.bad()) { buildingFile.close(); return false; }
    for (int f = 0; f < NUM_FLOORS; f++)
        if (!floorLineFound[f]) { buildingFile.close(); return false; }
    if (pendingFloor != -1) { buildingFile.close(); return false; }

    // validate connections match the spec
    char expectedConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1] = {
        {CONN_WINDOW, CONN_NONE, CONN_DOOR},
        {CONN_DOOR, CONN_NONE, CONN_DOOR},
        {CONN_LOCKED_DOOR, CONN_WINDOW, CONN_DOOR},
        {CONN_WINDOW, CONN_SOLID_WALL, CONN_DOOR},
        {CONN_DOOR, CONN_DOOR, CONN_WINDOW}
    };
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++)
            if (horizontalConn[f][c] != expectedConn[f][c])
            {
                buildingFile.close(); return false;
            }

    // validate entity counts and symbols
    int expectedCounts[NUM_FLOORS][ROOMS_PER_FLOOR] = {
        {0, 1, 0, 1}, {0, 0, 1, 0}, {0, 2, 1, 2}, {1, 2, 1, 0}, {2, 0, 1, 1}
    };

    for (int f = 0; f < NUM_FLOORS; f++)
    {
        for (int r = 0; r < ROOMS_PER_FLOOR; r++)
        {
            if (entityCounts[f][r] != expectedCounts[f][r])
            {
                cout << "Error: Incorrect number of entities in a room." << endl;
                buildingFile.close(); return false;
            }

            bool matched[MAX_ENTITIES_PER_ROOM] = { false };
            for (int e = 0; e < entityCounts[f][r]; e++)
            {
                bool found = false;
                for (int x = 0; x < expectedCounts[f][r]; x++)
                {
                    if (roomEntities[f][r][e] == expectedEntities[f][r][x] && !matched[x])
                    {
                        matched[x] = true;
                        found = true;
                        break;
                    }
                }
                if (!found)
                {
                    cout << "Error: Incorrect entity found in a room." << endl;
                    buildingFile.close(); return false;
                }
            }
        }
    }

    // F1-R4 has 1 energy pack in the file; add a second one (spec says two)
    int packCount = 0;
    for (int e = 0; e < entityCounts[0][3]; e++)
        if (roomEntities[0][3][e] == ENT_ENERGY_PACK) packCount++;
    if (packCount != 1) { buildingFile.close(); return false; }
    if (entityCounts[0][3] >= MAX_ENTITIES_PER_ROOM) { buildingFile.close(); return false; }

    roomEntities[0][3][entityCounts[0][3]] = ENT_ENERGY_PACK;
    entityCounts[0][3]++;

    buildingFile.close();
    return true;
}

bool loadInitialState(const char* filename,
                      int& playerFloor, int& playerRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft)
{
    if (filename == nullptr || inventory == nullptr || objectives == nullptr)
        return false;

    ifstream inputFile(filename);
    if (!inputFile.is_open()) return false;

    bool found[17] = { false };

    playerFloor = 0;
    playerRoom = 0;
    energy = INITIAL_ENERGY;
    time = INITIAL_TIME;
    score = INITIAL_SCORE;
    inventoryCount = 0;
    emergencyTripsLeft = 0;

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; i++) inventory[i] = ENT_NONE;
    for (int i = 0; i < NUM_OBJECTIVES; i++) objectives[i] = false;

    string validSymbols = "<)\\4*~;(!%$27^@&";
    string line;

    while (getline(inputFile, line))
    {
        char lineBuffer[MAX_LINE_LEN];
        if (line.length() >= MAX_LINE_LEN) { inputFile.close(); return false; }

        // strip BOM
        if (line.length() >= 3 &&
            static_cast<unsigned char>(line[0]) == 0xEF &&
            static_cast<unsigned char>(line[1]) == 0xBB &&
            static_cast<unsigned char>(line[2]) == 0xBF)
            line.erase(0, 3);

        int i = 0;
        while (line[i] != '\0') { lineBuffer[i] = line[i]; i++; }
        lineBuffer[i] = '\0';
        trimWhitespace(lineBuffer);
        line = lineBuffer;

        if (line.empty() || line[0] == '#') continue;

        size_t colonPos = line.find(':');
        if (colonPos == string::npos) { inputFile.close(); return false; }

        string key = line.substr(0, colonPos);
        string value = line.substr(colonPos + 1);

        // trim key
        i = 0;
        while (key[i] != '\0') { lineBuffer[i] = key[i]; i++; }
        lineBuffer[i] = '\0';
        trimWhitespace(lineBuffer);
        key = lineBuffer;

        // trim value
        i = 0;
        while (value[i] != '\0') { lineBuffer[i] = value[i]; i++; }
        lineBuffer[i] = '\0';
        trimWhitespace(lineBuffer);
        value = lineBuffer;

        // uppercase both
        for (int c = 0; c < static_cast<int>(key.length()); c++)
            key[c] = static_cast<char>(toupper(static_cast<unsigned char>(key[c])));
        for (int c = 0; c < static_cast<int>(value.length()); c++)
            value[c] = static_cast<char>(toupper(static_cast<unsigned char>(value[c])));

        // parse numeric values
        bool isNumberKey = (key == "INITIAL_ENERGY" || key == "INITIAL_TIME" ||
                            key == "INITIAL_SCORE" || key == "MAX_ENERGY" || key == "MAX_TIME");
        int number = 0;
        bool numberOk = false;
        if (isNumberKey && value.length() > 0 && value.length() <= 9)
        {
            numberOk = true;
            for (int d = 0; d < static_cast<int>(value.length()); d++)
            {
                if (value[d] < '0' || value[d] > '9') numberOk = false;
                else number = number * 10 + (value[d] - '0');
            }
        }

        // parse yes/no values
        bool isYesNoKey = (key == "PASSENGER_RESCUED" || key == "CAT_RESCUED" ||
                           key == "CABINET_UNLOCKED" || key == "TRAIN_KEY_COLLECTED" ||
                           key == "FUSE_INSTALLED" || key == "LIFT_PASS_COLLECTED" ||
                           key == "TRAIN_PREPARED" || key == "PLAYER_AT_TRAIN");
        bool yesNoValue = false;
        bool yesNoOk = false;
        if (isYesNoKey)
        {
            if (value == "YES") { yesNoValue = true; yesNoOk = true; }
            else if (value == "NO") { yesNoValue = false; yesNoOk = true; }
        }

        // --- process each setting ---

        if (key == "GAME_STATUS")
        {
            if (found[0] || value != "NOT_STARTED") { inputFile.close(); return false; }
            found[0] = true;
        }
        else if (key == "START_ROOM")
        {
            if (found[1]) { inputFile.close(); return false; }
            if (value == "PLAYER_SELECTS")
            {
                playerFloor = 0;
                playerRoom = 0;
            }
            else if (value.length() == 5 &&
                     value[0] == 'F' && value[2] == '-' && value[3] == 'R' &&
                     isdigit(static_cast<unsigned char>(value[1])) &&
                     isdigit(static_cast<unsigned char>(value[4])))
            {
                int sf = value[1] - '0', sr = value[4] - '0';
                if (sf < 1 || sf > NUM_FLOORS || sr < 1 || sr > ROOMS_PER_FLOOR)
                { inputFile.close(); return false; }
                playerFloor = sf;
                playerRoom = sr;
            }
            else { inputFile.close(); return false; }
            found[1] = true;
        }
        else if (key == "INITIAL_ENERGY")
        {
            if (found[2] || !numberOk || number > MAX_ENERGY) { inputFile.close(); return false; }
            energy = number;
            found[2] = true;
        }
        else if (key == "INITIAL_TIME")
        {
            if (found[3] || !numberOk || number > MAX_TIME) { inputFile.close(); return false; }
            time = number;
            found[3] = true;
        }
        else if (key == "INITIAL_SCORE")
        {
            if (found[4] || !numberOk || number > 520) { inputFile.close(); return false; }
            score = number;
            found[4] = true;
        }
        else if (key == "MAX_ENERGY")
        {
            if (found[5] || !numberOk || number == 0) { inputFile.close(); return false; }
            found[5] = true;
        }
        else if (key == "MAX_TIME")
        {
            if (found[6] || !numberOk || number == 0) { inputFile.close(); return false; }
            found[6] = true;
        }
        else if (key == "INITIAL_INVENTORY")
        {
            if (found[7] || value.empty()) { inputFile.close(); return false; }
            if (value != "NONE")
            {
                for (int s = 0; s < static_cast<int>(value.length()); s++)
                {
                    char sym = value[s];
                    if (sym == ' ' || sym == ',') continue;
                    if (validSymbols.find(sym) == string::npos ||
                        inventoryCount >= MAX_INVENTORY_CAPACITY)
                    { inputFile.close(); return false; }
                    inventory[inventoryCount++] = sym;
                }
            }
            found[7] = true;
        }
        else if (key == "PASSENGER_RESCUED")
        {
            if (found[8] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_PASSENGER_RESCUED] = yesNoValue;
            found[8] = true;
        }
        else if (key == "CAT_RESCUED")
        {
            if (found[9] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_CAT_SECURED] = yesNoValue;
            found[9] = true;
        }
        else if (key == "CLUES_COLLECTED")
        {
            if (found[10]) { inputFile.close(); return false; }
            if (value != "NONE")
            {
                int cluesRead = 0;
                for (int c = 0; c < static_cast<int>(value.length()); c++)
                {
                    char ch = value[c];
                    if (ch == ' ' || ch == ',') continue;

                    if      (ch == '4' && !objectives[OBJ_CLUE_4]) { objectives[OBJ_CLUE_4] = true; cluesRead++; }
                    else if (ch == '2' && !objectives[OBJ_CLUE_2]) { objectives[OBJ_CLUE_2] = true; cluesRead++; }
                    else if (ch == '7' && !objectives[OBJ_CLUE_7]) { objectives[OBJ_CLUE_7] = true; cluesRead++; }
                    else { inputFile.close(); return false; }
                }
                if (cluesRead == 0) { inputFile.close(); return false; }
            }
            found[10] = true;
        }
        else if (key == "CABINET_UNLOCKED")
        {
            if (found[11] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_CABINET_UNLOCKED] = yesNoValue;
            found[11] = true;
        }
        else if (key == "TRAIN_KEY_COLLECTED")
        {
            if (found[12] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_TRAIN_KEY] = yesNoValue;
            found[12] = true;
        }
        else if (key == "FUSE_INSTALLED")
        {
            if (found[13] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_FUSE_INSTALLED] = yesNoValue;
            found[13] = true;
        }
        else if (key == "LIFT_PASS_COLLECTED")
        {
            if (found[14] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_LIFT_PASS] = yesNoValue;
            found[14] = true;
        }
        else if (key == "TRAIN_PREPARED")
        {
            if (found[15] || !yesNoOk) { inputFile.close(); return false; }
            objectives[OBJ_TRAIN_PREPARED] = yesNoValue;
            found[15] = true;
        }
        else if (key == "PLAYER_AT_TRAIN")
        {
            if (found[16] || !yesNoOk) { inputFile.close(); return false; }
            if (yesNoValue) { inputFile.close(); return false; }
            found[16] = true;
        }
        else
        {
            inputFile.close(); return false;
        }
    }

    if (inputFile.bad()) { inputFile.close(); return false; }
    inputFile.close();

    for (int i = 0; i < 17; i++)
        if (!found[i]) return false;

    return true;
}

bool validateStartingRoom(int startFloor, int startRoom,
                          const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1])
{
    if (horizontalConn == nullptr) return false;
    if (startFloor < 1 || startFloor > NUM_FLOORS) return false;
    if (startRoom < 1 || startRoom > ROOMS_PER_FLOOR) return false;

    // validate connection symbols
    for (int f = 0; f < NUM_FLOORS; f++)
        for (int c = 0; c < ROOMS_PER_FLOOR - 1; c++)
        {
            char s = horizontalConn[f][c];
            if (s != CONN_NONE && s != CONN_DOOR && s != CONN_WINDOW &&
                s != CONN_LOCKED_DOOR && s != CONN_SOLID_WALL)
                return false;
        }

    // BFS to check if F5-R2 (the train) is reachable
    bool visited[NUM_FLOORS][ROOMS_PER_FLOOR] = { false };
    int queueFloor[TOTAL_ROOMS];
    int queueRoom[TOTAL_ROOMS];
    int front = 0, rear = 0;

    queueFloor[rear] = startFloor;
    queueRoom[rear] = startRoom;
    rear++;
    visited[startFloor - 1][startRoom - 1] = true;

    while (front < rear)
    {
        int cf = queueFloor[front];
        int cr = queueRoom[front];
        front++;

        if (cf == NUM_FLOORS && cr == 2) return true;  // reached the train

        int fi = cf - 1, ri = cr - 1;

        // check left neighbor
        if (cr > 1)
        {
            char conn = horizontalConn[fi][ri - 1];
            if ((conn == CONN_DOOR || conn == CONN_WINDOW || conn == CONN_LOCKED_DOOR) &&
                !visited[fi][ri - 1])
            {
                visited[fi][ri - 1] = true;
                queueFloor[rear] = cf;
                queueRoom[rear] = cr - 1;
                rear++;
            }
        }

        // check right neighbor
        if (cr < ROOMS_PER_FLOOR)
        {
            char conn = horizontalConn[fi][ri];
            if ((conn == CONN_DOOR || conn == CONN_WINDOW || conn == CONN_LOCKED_DOOR) &&
                !visited[fi][ri + 1])
            {
                visited[fi][ri + 1] = true;
                queueFloor[rear] = cf;
                queueRoom[rear] = cr + 1;
                rear++;
            }
        }

        // staircases (all at room 1)
        // S1: F1-R1 <-> F2-R1
        if (cf == 1 && cr == 1 && !visited[1][0])
        { visited[1][0] = true; queueFloor[rear] = 2; queueRoom[rear] = 1; rear++; }
        else if (cf == 2 && cr == 1 && !visited[0][0])
        { visited[0][0] = true; queueFloor[rear] = 1; queueRoom[rear] = 1; rear++; }

        // S2: F2-R1 <-> F3-R1
        if (cf == 2 && cr == 1 && !visited[2][0])
        { visited[2][0] = true; queueFloor[rear] = 3; queueRoom[rear] = 1; rear++; }
        else if (cf == 3 && cr == 1 && !visited[1][0])
        { visited[1][0] = true; queueFloor[rear] = 2; queueRoom[rear] = 1; rear++; }

        // S3: F4-R1 <-> F5-R1
        if (cf == 4 && cr == 1 && !visited[4][0])
        { visited[4][0] = true; queueFloor[rear] = 5; queueRoom[rear] = 1; rear++; }
        else if (cf == 5 && cr == 1 && !visited[3][0])
        { visited[3][0] = true; queueFloor[rear] = 4; queueRoom[rear] = 1; rear++; }

        // Lift 1: rooms 2 and 3 on floors 1 <-> 2
        if (cf == 1 && (cr == 2 || cr == 3))
        {
            for (int lr = 2; lr <= 3; lr++)
                if (!visited[1][lr - 1])
                { visited[1][lr - 1] = true; queueFloor[rear] = 2; queueRoom[rear] = lr; rear++; }
        }
        else if (cf == 2 && (cr == 2 || cr == 3))
        {
            for (int lr = 2; lr <= 3; lr++)
                if (!visited[0][lr - 1])
                { visited[0][lr - 1] = true; queueFloor[rear] = 1; queueRoom[rear] = lr; rear++; }
        }

        // Lift 2: room 4 on floors 2, 4, 5
        if (cf == 2 && cr == 4)
        {
            if (!visited[3][3]) { visited[3][3] = true; queueFloor[rear] = 4; queueRoom[rear] = 4; rear++; }
            if (!visited[4][3]) { visited[4][3] = true; queueFloor[rear] = 5; queueRoom[rear] = 4; rear++; }
        }
        else if (cf == 4 && cr == 4)
        {
            if (!visited[1][3]) { visited[1][3] = true; queueFloor[rear] = 2; queueRoom[rear] = 4; rear++; }
            if (!visited[4][3]) { visited[4][3] = true; queueFloor[rear] = 5; queueRoom[rear] = 4; rear++; }
        }
        else if (cf == 5 && cr == 4)
        {
            if (!visited[1][3]) { visited[1][3] = true; queueFloor[rear] = 2; queueRoom[rear] = 4; rear++; }
            if (!visited[3][3]) { visited[3][3] = true; queueFloor[rear] = 4; queueRoom[rear] = 4; rear++; }
        }
    }

    return false;
}

const char* getEntityName(char entitySymbol)
{
    switch (entitySymbol)
    {
        case ENT_MASTER_KEY:        return "Master Key";
        case ENT_ENERGY_PACK:       return "Energy Pack";
        case ENT_EMERGENCY_TOOLKIT: return "Emergency Toolkit";
        case ENT_CLUE_4:            return "Clue Digit 4";
        case ENT_FUSE:              return "Fuse";
        case ENT_CAT:               return "Cat";
        case ENT_CONTROL_PANEL:     return "Control Panel";
        case ENT_LIFT_PASS:         return "Lift Pass";
        case ENT_PASSENGER:         return "Injured Passenger";
        case ENT_MEDICAL_KIT:       return "Medical Kit";
        case ENT_EMERGENCY_CARD:    return "Emergency Access Card";
        case ENT_CLUE_2:            return "Clue Digit 2";
        case ENT_CLUE_7:            return "Clue Digit 7";
        case ENT_CABINET_TRAIN_KEY: return "Cabinet / Train Key";
        case ENT_CAT_CARRIER:       return "Cat Carrier";
        case ENT_OBSERVATION_TOKEN: return "Observation Token";
        default:                    return "Unknown Entity";
    }
}
