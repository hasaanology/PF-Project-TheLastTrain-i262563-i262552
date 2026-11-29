#include "simulator.h"
#include "physics.h"
#include "switches.h"
#include "logger.h"
#include "viewer_iface.h"
#include "level.h"
#include "util.h"
#include <iostream>
#include <fstream>
#include <string>
#include <cctype>
using namespace std;


// Emergency Access Card: number of emergency trips on Lift 2
static const int EMERGENCY_TRIPS_GIVEN = 3;

// Output file of the final report
static const char* SUMMARY_FILE = "./out/game_summary.txt";

// Save file used by the "save" command (same file that main_core.cpp loads)
static const char* SAVE_FILE = "./out/savegame.txt";

// Every item symbol of the game (same as state.h)
static const char ITEM_SYMBOLS[] = "<)\\4*~;(!%$27^@&";

// Names of the 20 rooms (row = floor - 1, column = room - 1)
static const char* ROOM_NAMES[NUM_FLOORS][ROOMS_PER_FLOOR] = {
    { "Entrance Lobby", "Reception", "Waiting Area", "Utility Room" },
    { "Lounge", "Archive", "Lab", "Meeting Room" },
    { "Stairwell Annex", "Security Vestibule", "Animal Room", "Control Room" },
    { "First Aid Station", "Medical Room", "Maintenance Corridor", "Office" },
    { "Security Room", "Train Boarding Platform", "Storage Room", "Observation Deck" }
};

bool checkEndConditions(int energy, int time, const bool objectives[NUM_OBJECTIVES])
{
    if (objectives[OBJ_MISSION_WON])
    {
        return true;
    }

    if (objectives[OBJ_MISSION_FAILED])
    {
        return true;
    }

    if (energy <= 0 || time <= 0)
    {
        return true;
    }

    return false;
}

bool handleMoveCommand(int targetFloor, int targetRoom,
                       int& currentFloor, int& currentRoom,
                       int& energy, int& time,
                       const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                       const char inventory[MAX_INVENTORY_CAPACITY], int inventoryCount,
                       int& emergencyTripsLeft, bool lift2Operational)
{
    // Does the room exist?
    if (targetFloor < 1 || targetFloor > NUM_FLOORS ||
        targetRoom < 1 || targetRoom > ROOMS_PER_FLOOR)
    {
        cout << " That room does not exist. Floors are 1-" << NUM_FLOORS
             << " and rooms are 1-" << ROOMS_PER_FLOOR << "." << endl;
        return false;
    }

    if (targetFloor == currentFloor && targetRoom == currentRoom)
    {
        cout << " You are already in that room." << endl;
        return false;
    }

    // Is there a door, window, staircase or lift between the two rooms?
    char connType = CONN_NONE;
    if (!isDirectlyConnected(currentFloor, currentRoom, targetFloor, targetRoom,
                             horizontalConn, connType))
    {
        // Say why the player cannot go there
        int difference = targetRoom - currentRoom;
        if (targetFloor == currentFloor && (difference == 1 || difference == -1))
        {
            int leftRoom = (currentRoom < targetRoom) ? currentRoom : targetRoom;

            if (horizontalConn[currentFloor - 1][leftRoom - 1] == CONN_SOLID_WALL)
            {
                cout << " A solid wall blocks the way. There is no passage." << endl;
            }
            else
            {
                cout << " There is no door between those two rooms." << endl;
            }
        }
        else
        {
            cout << " You cannot go there directly from here. Type 'look' to see your exits." << endl;
        }
        return false;
    }

    // Is the way open (Master Key for the locked door, Lift 2 working)?
    if (!canTraverse(targetFloor, targetRoom, connType, inventory, inventoryCount,
                     emergencyTripsLeft, lift2Operational))
    {
        if (connType == CONN_LOCKED_DOOR)
        {
            cout << " The door is locked. You need the Master Key." << endl;
        }
        else if (connType == CONN_LIFT2)
        {
            cout << " Lift 2 is out of order. Install the Fuse in the Control Panel and carry the" << endl;
            cout << " Lift Pass (or use an emergency trip from the Emergency Access Card)." << endl;
        }
        else
        {
            cout << " You cannot pass there." << endl;
        }
        return false;
    }

    // Cost of the move
    int energyCost = COST_MOVE_ORDINARY_ENERGY;     // door and staircase
    int timeCost = COST_MOVE_ORDINARY_TIME;

    if (connType == CONN_WINDOW)
    {
        energyCost = COST_MOVE_WINDOW_ENERGY;
        timeCost = COST_MOVE_WINDOW_TIME;
    }
    else if (connType == CONN_LIFT1 || connType == CONN_LIFT2)
    {
        energyCost = COST_MOVE_LIFT_ENERGY;
        timeCost = COST_MOVE_LIFT_TIME;
    }

    applyResourceDelta(energy, time, energyCost, timeCost);

    // A Lift 2 trip made while the lift is not repaired uses one emergency trip
    bool emergencyTrip = (connType == CONN_LIFT2 && !lift2Operational);
    if (emergencyTrip)
    {
        emergencyTripsLeft--;
    }

    currentFloor = targetFloor;
    currentRoom = targetRoom;

    // Tell the player what happened
    if (connType == CONN_WINDOW)
    {
        cout << " You climb through the window";
    }
    else if (connType == CONN_STAIRS)
    {
        cout << " You take the staircase";
    }
    else if (connType == CONN_LIFT1)
    {
        cout << " You ride Lift 1";
    }
    else if (connType == CONN_LIFT2)
    {
        cout << " You ride Lift 2";
    }
    else if (connType == CONN_LOCKED_DOOR)
    {
        cout << " You unlock the door with the Master Key and walk through";
    }
    else
    {
        cout << " You walk through the door";
    }
    cout << " to F" << currentFloor << "-R" << currentRoom
         << " (" << ROOM_NAMES[currentFloor - 1][currentRoom - 1] << ")." << endl;

    if (emergencyTrip)
    {
        cout << " Emergency trip used. Emergency trips left: " << emergencyTripsLeft << endl;
    }
    cout << " Cost: " << -energyCost << " Energy, " << -timeCost << " Time." << endl;

    return true;
}


bool handleInspectCommand(int currentFloor, int currentRoom,
                          int& energy, int& time,
                          const char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int entityCount,
                          bool objectives[NUM_OBJECTIVES], int& score)
{
    if (currentFloor < 1 || currentFloor > NUM_FLOORS ||
        currentRoom < 1 || currentRoom > ROOMS_PER_FLOOR)
    {
        return false;
    }

    // Never read more entities than a room can hold
    if (entityCount < 0)
    {
        entityCount = 0;
    }
    if (entityCount > MAX_ENTITIES_PER_ROOM)
    {
        entityCount = MAX_ENTITIES_PER_ROOM;
    }

    applyResourceDelta(energy, time, COST_INSPECT_ENERGY, COST_INSPECT_TIME);

    cout << " You search F" << currentFloor << "-R" << currentRoom << " carefully..." << endl;
    renderRoomDetails(currentFloor, currentRoom, roomEntities, entityCount);

    // Look for clue digits that were not found before
    for (int i = 0; i < entityCount; ++i)
    {
        char symbol = roomEntities[currentFloor - 1][currentRoom - 1][i];
        int clueIndex = -1;

        if (symbol == ENT_CLUE_4)
        {
            clueIndex = OBJ_CLUE_4;
        }
        else if (symbol == ENT_CLUE_2)
        {
            clueIndex = OBJ_CLUE_2;
        }
        else if (symbol == ENT_CLUE_7)
        {
            clueIndex = OBJ_CLUE_7;
        }

        if (clueIndex != -1 && !objectives[clueIndex])
        {
            objectives[clueIndex] = true;
            applyScoreDelta(score, SCORE_CLUE_FOUND);
            cout << " You found clue digit " << symbol << " of the cabinet code! (+"
                 << SCORE_CLUE_FOUND << " points)" << endl;
        }
    }

    cout << " Cost: " << -COST_INSPECT_ENERGY << " Energy, " << -COST_INSPECT_TIME << " Time." << endl;
    return true;
}

bool handleCollectCommand(char itemSymbol, int currentFloor, int currentRoom,
                          int& energy, int& time, int& score,
                          char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                          int& entityCount,
                          char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                          bool objectives[NUM_OBJECTIVES])
{
    if (currentFloor < 1 || currentFloor > NUM_FLOORS ||
        currentRoom < 1 || currentRoom > ROOMS_PER_FLOOR ||
        entityCount < 0 || entityCount > MAX_ENTITIES_PER_ROOM)
    {
        return false;
    }

    char* room = roomEntities[currentFloor - 1][currentRoom - 1];

    // Is the item in this room?
    int position = -1;
    for (int i = 0; i < entityCount; ++i)
    {
        if (room[i] == itemSymbol)
        {
            position = i;
            break;
        }
    }

    if (position == -1)
    {
        cout << " There is no " << getEntityName(itemSymbol) << " in this room." << endl;
        cout << " (Use 'inspect' to see what is here.)" << endl;
        return false;
    }

    // Things that can never be picked up
    if (itemSymbol == ENT_CLUE_4 || itemSymbol == ENT_CLUE_2 || itemSymbol == ENT_CLUE_7)
    {
        cout << " Clue digits are found by inspecting the room. You cannot pick them up." << endl;
        return false;
    }
    if (itemSymbol == ENT_CONTROL_PANEL)
    {
        cout << " The Control Panel is fixed to the wall. Use the Fuse on it." << endl;
        return false;
    }
    if (itemSymbol == ENT_PASSENGER)
    {
        cout << " The injured passenger cannot be carried. Use the Medical Kit on them." << endl;
        return false;
    }
    if (itemSymbol == ENT_CAT && !hasItem(inventory, inventoryCount, ENT_CAT_CARRIER))
    {
        cout << " The cat hides from you. You need the Cat Carrier to secure it." << endl;
        return false;
    }
    if (itemSymbol == ENT_CABINET_TRAIN_KEY && !objectives[OBJ_CABINET_UNLOCKED])
    {
        cout << " The cabinet is locked. Open it with:  unlock <code>" << endl;
        return false;
    }

    // ---- items that work at once ----
    if (itemSymbol == ENT_ENERGY_PACK)
    {
        applyResourceDelta(energy, time, BONUS_ENERGY_PACK, 0);
        cout << " You use an Energy Pack: +" << BONUS_ENERGY_PACK << " Energy." << endl;
    }
    else if (itemSymbol == ENT_EMERGENCY_TOOLKIT)
    {
        applyResourceDelta(energy, time, BONUS_EMERGENCY_TOOLKIT, 0);
        cout << " You use the Emergency Toolkit: +" << BONUS_EMERGENCY_TOOLKIT << " Energy." << endl;
    }
    else if (itemSymbol == ENT_OBSERVATION_TOKEN)
    {
        applyResourceDelta(energy, time, 0, BONUS_OBSERVATION_TOKEN);
        cout << " You use the Observation Token: +" << BONUS_OBSERVATION_TOKEN << " Time." << endl;
    }
    // ---- the cat ----
    else if (itemSymbol == ENT_CAT)
    {
        applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        objectives[OBJ_CAT_SECURED] = true;
        applyScoreDelta(score, SCORE_SECURE_CAT);
        cout << " The cat walks into the Cat Carrier. Cat secured! (+" << SCORE_SECURE_CAT
             << " points)" << endl;
        cout << " Cost: " << -COST_ITEM_PICKUP_ENERGY << " Energy, " << -COST_ITEM_PICKUP_TIME
             << " Time." << endl;
    }
    // ---- normal items that go into the inventory ----
    else
    {
        if (!addItem(inventory, inventoryCount, itemSymbol))
        {
            cout << " Your inventory is full." << endl;
            return false;
        }

        applyResourceDelta(energy, time, COST_ITEM_PICKUP_ENERGY, COST_ITEM_PICKUP_TIME);
        if (itemSymbol == ENT_CABINET_TRAIN_KEY)
        {
            cout << " You take the Train Key out of the cabinet." << endl;
        }
        else
        {
            cout << " You pick up the " << getEntityName(itemSymbol) << "." << endl;
        }

        if (itemSymbol == ENT_MASTER_KEY)
        {
            objectives[OBJ_MASTER_KEY] = true;
            applyScoreDelta(score, SCORE_KEY_COLLECT);
            cout << " (+" << SCORE_KEY_COLLECT << " points)" << endl;
        }
        else if (itemSymbol == ENT_FUSE)
        {
            objectives[OBJ_FUSE_COLLECTED] = true;
        }
        else if (itemSymbol == ENT_LIFT_PASS)
        {
            objectives[OBJ_LIFT_PASS] = true;
            applyScoreDelta(score, SCORE_LIFT_PASS);
            cout << " (+" << SCORE_LIFT_PASS << " points)" << endl;
        }
        else if (itemSymbol == ENT_CAT_CARRIER)
        {
            objectives[OBJ_CAT_CARRIER] = true;
        }
        else if (itemSymbol == ENT_CABINET_TRAIN_KEY)
        {
            objectives[OBJ_TRAIN_KEY] = true;
            applyScoreDelta(score, SCORE_TRAIN_KEY);
            cout << " (+" << SCORE_TRAIN_KEY << " points)" << endl;
        }

        cout << " Cost: " << -COST_ITEM_PICKUP_ENERGY << " Energy, " << -COST_ITEM_PICKUP_TIME
             << " Time." << endl;
    }

    // Take the item out of the room: move every later item one place to the left
    for (int i = position; i < entityCount - 1; ++i)
    {
        room[i] = room[i + 1];
    }
    room[entityCount - 1] = ENT_NONE;
    entityCount--;

    return true;
}

bool handleUseCommand(char itemSymbol, int currentFloor, int currentRoom,
                      int& energy, int& time, int& score,
                      char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                      bool objectives[NUM_OBJECTIVES])
{
    if (!hasItem(inventory, inventoryCount, itemSymbol))
    {
        cout << " You are not carrying a " << getEntityName(itemSymbol) << "." << endl;
        return false;
    }

    // ---------------- the Fuse ----------------
    if (itemSymbol == ENT_FUSE)
    {
        if (currentFloor != 3 || currentRoom != 4)
        {
            cout << " The Fuse belongs in the Control Panel in F3-R4." << endl;
            return false;
        }

        if (!installFuseControlPanel(inventory, inventoryCount, objectives, score))
        {
            cout << " The Fuse cannot be installed." << endl;
            return false;
        }

        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        objectives[OBJ_LIFT2_ACTIVE] = true;    // Lift 2 now works (the Lift Pass is also needed)
        cout << " You insert the Fuse into the Control Panel. Lift 2 is repaired! (+"
             << SCORE_INSTALL_FUSE << " points)" << endl;
        cout << " Lift 2 now needs the Lift Pass. Emergency trips are no longer possible." << endl;
        cout << " Cost: " << -COST_ITEM_USE_ENERGY << " Energy, " << -COST_ITEM_USE_TIME
             << " Time." << endl;
        return true;
    }

    // ---------------- the Medical Kit ----------------
    if (itemSymbol == ENT_MEDICAL_KIT)
    {
        if (currentFloor != 4 || currentRoom != 1)
        {
            cout << " There is nobody to treat here. The injured passenger is in F4-R1." << endl;
            return false;
        }

        if (objectives[OBJ_PASSENGER_RESCUED])
        {
            cout << " The passenger has already been rescued." << endl;
            return false;
        }

        removeItem(inventory, inventoryCount, ENT_MEDICAL_KIT);
        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        objectives[OBJ_PASSENGER_RESCUED] = true;
        applyScoreDelta(score, SCORE_RESCUE_PASSENGER);
        cout << " You treat the injured passenger. Passenger rescued! (+"
             << SCORE_RESCUE_PASSENGER << " points)" << endl;
        cout << " Cost: " << -COST_ITEM_USE_ENERGY << " Energy, " << -COST_ITEM_USE_TIME
             << " Time." << endl;
        return true;
    }

    // ---------------- the Train Key ----------------
    if (itemSymbol == ENT_CABINET_TRAIN_KEY)
    {
        if (currentFloor != 5 || currentRoom != 2)
        {
            cout << " The Train Key is used in the Train Boarding Platform (F5-R2)." << endl;
            return false;
        }

        if (!objectives[OBJ_PASSENGER_RESCUED] || !objectives[OBJ_CAT_SECURED])
        {
            cout << " You cannot leave yet:" << endl;
            if (!objectives[OBJ_PASSENGER_RESCUED])
            {
                cout << "   - the injured passenger is not rescued" << endl;
            }
            if (!objectives[OBJ_CAT_SECURED])
            {
                cout << "   - the cat is not secured" << endl;
            }
            return false;
        }

        applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
        objectives[OBJ_TRAIN_PREPARED] = true;
        applyScoreDelta(score, SCORE_PREPARE_TRAIN);
        objectives[OBJ_MISSION_WON] = true;
        applyScoreDelta(score, SCORE_MISSION_VICTORY);
        cout << " You start the engine with the Train Key and everybody boards!" << endl;
        cout << " Train prepared and boarded! (+" << SCORE_PREPARE_TRAIN << " points)" << endl;
        cout << " Mission victory bonus! (+" << SCORE_MISSION_VICTORY << " points)" << endl;
        cout << " Cost: " << -COST_ITEM_USE_ENERGY << " Energy, " << -COST_ITEM_USE_TIME
             << " Time." << endl;
        return true;
    }

    // ---------------- other items ----------------
    if (itemSymbol == ENT_MASTER_KEY)
    {
        cout << " The Master Key opens the locked door between F3-R1 and F3-R2 by itself" << endl;
        cout << " when you walk through it. Just keep it in your inventory." << endl;
    }
    else
    {
        cout << " You cannot use the " << getEntityName(itemSymbol) << " like that." << endl;
    }
    return false;
}
bool handleUnlockCabinetCommand(const char* code, int currentFloor, int currentRoom,
                                bool objectives[NUM_OBJECTIVES], int& score,
                                char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                                int& entityCount)
{
    if (currentFloor != 5 || currentRoom != 1)
    {
        cout << " There is no cabinet here. The security cabinet is in F5-R1." << endl;
        return false;
    }

    if (entityCount < 0 || entityCount > MAX_ENTITIES_PER_ROOM)
    {
        return false;
    }

    // Is the cabinet (or the Train Key inside it) still in the room?
    bool cabinetHere = false;
    for (int i = 0; i < entityCount; ++i)
    {
        if (roomEntities[currentFloor - 1][currentRoom - 1][i] == ENT_CABINET_TRAIN_KEY)
        {
            cabinetHere = true;
        }
    }

    if (!cabinetHere)
    {
        cout << " The cabinet is empty. The Train Key has been taken." << endl;
        return false;
    }

    if (objectives[OBJ_CABINET_UNLOCKED])
    {
        cout << " The cabinet is already open. Collect the Train Key." << endl;
        return false;
    }

    if (!objectives[OBJ_CLUE_4] || !objectives[OBJ_CLUE_2] || !objectives[OBJ_CLUE_7])
    {
        cout << " The cabinet has a 3-digit lock. You have not found all three clue digits yet." << endl;
        cout << " Inspect more rooms." << endl;
        return false;
    }

    if (!verifyCabinetCode(code, objectives))
    {
        cout << " Wrong code. The cabinet stays locked." << endl;
        return false;
    }

    objectives[OBJ_CABINET_UNLOCKED] = true;
    applyScoreDelta(score, SCORE_CABINET_UNLOCK);
    cout << " Click! The cabinet opens and the Train Key is inside. (+"
         << SCORE_CABINET_UNLOCK << " points)" << endl;
    cout << " Collect it with:  collect train key" << endl;
    return true;
}


void runSimulation(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    // The player must already stand in a real room (main_core.cpp makes sure of it)
    if (playerFloor < 1 || playerFloor > NUM_FLOORS ||
        playerRoom < 1 || playerRoom > ROOMS_PER_FLOOR)
    {
        cout << " Error: the player is not in a valid room. The game cannot start." << endl;
        return;
    }

    string itemSymbols = ITEM_SYMBOLS;

    // Short names the player may type instead of the full item name
    const int NUM_ALIASES = 11;
    const char* aliasNames[NUM_ALIASES] = {
        "TRAINKEY", "CARD", "KIT", "PACK", "TOKEN", "TOOLKIT", "PASS", "CARRIER",
        "PASSENGER", "PANEL", "CABINET"
    };
    const char aliasSymbols[NUM_ALIASES] = {
        ENT_CABINET_TRAIN_KEY, ENT_EMERGENCY_CARD, ENT_MEDICAL_KIT, ENT_ENERGY_PACK,
        ENT_OBSERVATION_TOKEN, ENT_EMERGENCY_TOOLKIT, ENT_LIFT_PASS, ENT_CAT_CARRIER,
        ENT_PASSENGER, ENT_CONTROL_PANEL, ENT_CABINET_TRAIN_KEY
    };

    bool running = true;
    bool firstTurn = true;

    cout << endl;
    cout << " Type 'help' to see all commands." << endl;
    renderDashboard(playerFloor, playerRoom, energy, time, score,
                    inventory, inventoryCount, emergencyTripsLeft);

    while (running)
    {
        // ---------------- is the game over? ----------------
        if (checkEndConditions(energy, time, objectives))
        {
            bool victory = objectives[OBJ_MISSION_WON];
            if (!victory)
            {
                objectives[OBJ_MISSION_FAILED] = true;
            }

            cout << endl;
            cout << "===========================================" << endl;
            if (victory)
            {
                cout << "   VICTORY! The last train leaves with" << endl;
                cout << "   everybody on board." << endl;
            }
            else
            {
                cout << "   MISSION FAILED" << endl;
                if (energy <= 0 && time <= 0)
                {
                    cout << "   Your Energy and Time both ran out." << endl;
                }
                else if (energy <= 0)
                {
                    cout << "   You ran out of Energy." << endl;
                }
                else
                {
                    cout << "   You ran out of Time." << endl;
                }
            }
            cout << "===========================================" << endl;
            cout << " Final score : " << score << endl;
            cout << " Energy left : " << energy << endl;
            cout << " Time left   : " << time << endl;

            renderObjectivesChecklist(objectives);

            writeGameSummaryReport(SUMMARY_FILE, score, energy, time, objectives, victory);

            // Say "written" only when the report file really exists
            ifstream reportCheck(SUMMARY_FILE);
            if (reportCheck.is_open())
            {
                cout << " The final report was written to " << SUMMARY_FILE << endl;
                reportCheck.close();
            }
            else
            {
                cout << " The final report could not be written. Does the 'out' folder exist?" << endl;
            }

            running = false;
            break;
        }

        // ---------------- read one command ----------------
        string input;
        if (firstTurn)
        {
            input = "look";         // show the starting room automatically
            firstTurn = false;
        }
        else
        {
            cout << endl << "F" << playerFloor << "-R" << playerRoom << " > ";
            if (!getline(cin, input))
            {
                cout << endl << " Input closed. Leaving the game." << endl;
                break;
            }
        }

        // Remove '\r' and spaces around the input
        if (!input.empty() && input[input.length() - 1] == '\r')
        {
            input.erase(input.length() - 1);
        }
        size_t inputStart = input.find_first_not_of(" \t");
        if (inputStart == string::npos)
        {
            continue;               // empty line
        }
        input = input.substr(inputStart, input.find_last_not_of(" \t") - inputStart + 1);

        // Split into command word and argument
        string command = input;
        string argument = "";
        size_t spacePosition = input.find_first_of(" \t");
        if (spacePosition != string::npos)
        {
            command = input.substr(0, spacePosition);
            argument = input.substr(spacePosition + 1);
            size_t argumentStart = argument.find_first_not_of(" \t");
            if (argumentStart == string::npos)
            {
                argument = "";
            }
            else
            {
                argument = argument.substr(argumentStart);
            }
        }

        for (int i = 0; i < (int)command.length(); ++i)
        {
            command[i] = (char)tolower((unsigned char)command[i]);
        }

        string argumentUpper = argument;
        for (int i = 0; i < (int)argumentUpper.length(); ++i)
        {
            argumentUpper[i] = (char)toupper((unsigned char)argumentUpper[i]);
        }

        bool actionDone = false;    // true when the command used Energy / Time

        // ---------------- help ----------------
        if (command == "help")
        {
            printHeader("COMMANDS");
            cout << " look               show this room and your exits" << endl;
            cout << " move <room>        go to a connected room, e.g. move F3-R2 or move 3 2" << endl;
            cout << " inspect            search the room (finds clue digits)" << endl;
            cout << " collect <item>     pick up an item, e.g. collect master key" << endl;
            cout << "                    (you can also type the item number or its symbol)" << endl;
            cout << " use <item>         use an item you carry, e.g. use fuse" << endl;
            cout << " unlock <code>      try a code on the cabinet in F5-R1" << endl;
            cout << " status             Energy, Time, score and inventory" << endl;
            cout << " objectives         the mission checklist" << endl;
            cout << " map                the building map" << endl;
            cout << " save               save the game" << endl;
            cout << " quit               leave the game" << endl;
            cout << "------------------------" << endl;
        }
        // ---------------- status / map / objectives ----------------
        else if (command == "status")
        {
            renderDashboard(playerFloor, playerRoom, energy, time, score,
                            inventory, inventoryCount, emergencyTripsLeft);
        }
        else if (command == "map")
        {
            renderAsciiBuilding(playerFloor, playerRoom);
        }
        else if (command == "objectives")
        {
            renderObjectivesChecklist(objectives);
        }
        // ---------------- look ----------------
        else if (command == "look")
        {
            cout << " You are in F" << playerFloor << "-R" << playerRoom << " ("
                 << ROOM_NAMES[playerFloor - 1][playerRoom - 1] << ")." << endl;
            cout << " Exits:" << endl;

            bool lift2Works = objectives[OBJ_LIFT2_ACTIVE] &&
                              hasItem(inventory, inventoryCount, ENT_LIFT_PASS);
            bool anyExit = false;

            for (int tf = 1; tf <= NUM_FLOORS; ++tf)
            {
                for (int tr = 1; tr <= ROOMS_PER_FLOOR; ++tr)
                {
                    char connType = CONN_NONE;
                    if (isDirectlyConnected(playerFloor, playerRoom, tf, tr, horizontalConn, connType))
                    {
                        anyExit = true;
                        cout << "   F" << tf << "-R" << tr << " ("
                             << ROOM_NAMES[tf - 1][tr - 1] << ") - ";

                        if (connType == CONN_DOOR)
                        {
                            cout << "door";
                        }
                        else if (connType == CONN_WINDOW)
                        {
                            cout << "window";
                        }
                        else if (connType == CONN_LOCKED_DOOR)
                        {
                            if (hasItem(inventory, inventoryCount, ENT_MASTER_KEY))
                            {
                                cout << "locked door (you have the Master Key)";
                            }
                            else
                            {
                                cout << "locked door (needs the Master Key)";
                            }
                        }
                        else if (connType == CONN_STAIRS)
                        {
                            cout << "staircase";
                        }
                        else if (connType == CONN_LIFT1)
                        {
                            cout << "Lift 1";
                        }
                        else if (connType == CONN_LIFT2)
                        {
                            if (lift2Works)
                            {
                                cout << "Lift 2";
                            }
                            else if (emergencyTripsLeft > 0)
                            {
                                cout << "Lift 2 (emergency trip, " << emergencyTripsLeft << " left)";
                            }
                            else
                            {
                                cout << "Lift 2 (out of order)";
                            }
                        }
                        cout << endl;
                    }
                }
            }

            if (!anyExit)
            {
                cout << "   none" << endl;
            }
            cout << " (Use 'inspect' to search the room for items and clues.)" << endl;
        }
        // ---------------- inspect ----------------
        else if (command == "inspect")
        {
            actionDone = handleInspectCommand(playerFloor, playerRoom, energy, time,
                                              roomEntities, entityCounts[playerFloor - 1][playerRoom - 1],
                                              objectives, score);
        }
        // ---------------- move ----------------
        else if (command == "move" || command == "go")
        {
            // Read the digits of the target, e.g. "F3-R2", "3 2" or "3-2"
            string digits = "";
            bool targetOk = !argumentUpper.empty();

            for (int i = 0; i < (int)argumentUpper.length(); ++i)
            {
                char ch = argumentUpper[i];
                if (isdigit((unsigned char)ch))
                {
                    digits = digits + ch;
                }
                else if (ch != 'F' && ch != 'R' && ch != '-' && ch != ',' && ch != ' ')
                {
                    targetOk = false;
                }
            }

            if (!targetOk || digits.length() != 2)
            {
                cout << " Where to? Example:  move F3-R2   or   move 3 2" << endl;
            }
            else
            {
                int targetFloor = digits[0] - '0';
                int targetRoom = digits[1] - '0';
                bool lift2Operational = objectives[OBJ_LIFT2_ACTIVE] &&
                                        hasItem(inventory, inventoryCount, ENT_LIFT_PASS);

                actionDone = handleMoveCommand(targetFloor, targetRoom, playerFloor, playerRoom,
                                               energy, time, horizontalConn, inventory,
                                               inventoryCount, emergencyTripsLeft, lift2Operational);
            }
        }
        // ---------------- collect / use ----------------
        else if (command == "collect" || command == "use")
        {
            char itemSymbol = ENT_NONE;

            // Remove the spaces of the typed name:  "master key" -> "MASTERKEY"
            string typed = "";
            bool onlyDigits = true;
            for (int i = 0; i < (int)argumentUpper.length(); ++i)
            {
                if (argumentUpper[i] != ' ')
                {
                    typed = typed + argumentUpper[i];
                    if (!isdigit((unsigned char)argumentUpper[i]))
                    {
                        onlyDigits = false;
                    }
                }
            }

            if (typed.empty())
            {
                cout << " Which item? Example:  " << command << " master key" << endl;
            }
            else if (onlyDigits)
            {
                // A number: item number in the room (collect) or in the inventory (use)
                int number = 0;
                if (typed.length() <= 3)
                {
                    number = stoi(typed);
                }

                if (command == "collect")
                {
                    int roomCount = entityCounts[playerFloor - 1][playerRoom - 1];
                    if (number >= 1 && number <= roomCount)
                    {
                        itemSymbol = roomEntities[playerFloor - 1][playerRoom - 1][number - 1];
                    }
                }
                else
                {
                    if (number >= 1 && number <= inventoryCount)
                    {
                        itemSymbol = inventory[number - 1];
                    }
                }

                if (itemSymbol == ENT_NONE)
                {
                    cout << " There is no item with number " << typed << "." << endl;
                }
            }
            else
            {
                // A symbol, a short name or the full item name
                if (typed.length() == 1 && itemSymbols.find(typed[0]) != string::npos)
                {
                    itemSymbol = typed[0];
                }

                for (int a = 0; a < NUM_ALIASES; ++a)
                {
                    if (typed == aliasNames[a])
                    {
                        itemSymbol = aliasSymbols[a];
                    }
                }

                for (int s = 0; s < (int)itemSymbols.length(); ++s)
                {
                    string fullName = getEntityName(itemSymbols[s]);
                    string fullNameUpper = "";
                    for (int i = 0; i < (int)fullName.length(); ++i)
                    {
                        if (fullName[i] != ' ')
                        {
                            fullNameUpper = fullNameUpper + (char)toupper((unsigned char)fullName[i]);
                        }
                    }

                    if (typed == fullNameUpper)
                    {
                        itemSymbol = itemSymbols[s];
                    }
                }

                if (itemSymbol == ENT_NONE)
                {
                    cout << " I do not know an item called '" << argument << "'." << endl;
                }
            }

            if (itemSymbol != ENT_NONE)
            {
                if (command == "collect")
                {
                    actionDone = handleCollectCommand(itemSymbol, playerFloor, playerRoom,
                                                      energy, time, score, roomEntities,
                                                      entityCounts[playerFloor - 1][playerRoom - 1],
                                                      inventory, inventoryCount, objectives);

                    // The Emergency Access Card gives emergency trips on Lift 2,
                    // but only while the Fuse is not installed yet
                    if (actionDone && itemSymbol == ENT_EMERGENCY_CARD)
                    {
                        if (objectives[OBJ_FUSE_INSTALLED])
                        {
                            cout << " Lift 2 is already repaired, so the card is not needed." << endl;
                        }
                        else
                        {
                            emergencyTripsLeft = EMERGENCY_TRIPS_GIVEN;
                            cout << " The card allows " << EMERGENCY_TRIPS_GIVEN
                                 << " emergency trips on Lift 2." << endl;
                        }
                    }
                }
                else
                {
                    actionDone = handleUseCommand(itemSymbol, playerFloor, playerRoom,
                                                  energy, time, score, inventory,
                                                  inventoryCount, objectives);

                    if (actionDone && itemSymbol == ENT_FUSE)
                    {
                        emergencyTripsLeft = 0;     // emergency trips end when Lift 2 is repaired
                    }

                    // The rescued passenger is no longer in the room
                    if (actionDone && itemSymbol == ENT_MEDICAL_KIT)
                    {
                        char* medicalRoom = roomEntities[3][0];         // F4-R1
                        int medicalCount = entityCounts[3][0];

                        for (int i = 0; i < medicalCount; ++i)
                        {
                            if (medicalRoom[i] == ENT_PASSENGER)
                            {
                                for (int j = i; j < medicalCount - 1; ++j)
                                {
                                    medicalRoom[j] = medicalRoom[j + 1];
                                }
                                medicalRoom[medicalCount - 1] = ENT_NONE;
                                entityCounts[3][0] = medicalCount - 1;
                                break;
                            }
                        }
                    }
                }
            }
        }
        // ---------------- unlock ----------------
        else if (command == "unlock")
        {
            if (argument.empty())
            {
                cout << " Which code? Example:  unlock 123" << endl;
            }
            else
            {
                actionDone = handleUnlockCabinetCommand(argument.c_str(), playerFloor, playerRoom,
                                                        objectives, score, roomEntities,
                                                        entityCounts[playerFloor - 1][playerRoom - 1]);

                // Entering the code is a puzzle action: it costs Energy and Time
                if (actionDone)
                {
                    applyResourceDelta(energy, time, COST_ITEM_USE_ENERGY, COST_ITEM_USE_TIME);
                    cout << " Cost: " << -COST_ITEM_USE_ENERGY << " Energy, "
                         << -COST_ITEM_USE_TIME << " Time." << endl;
                }
            }
        }
        // ---------------- save ----------------
        else if (command == "save")
        {
            if (saveGameStateToFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                                    inventory, inventoryCount, objectives, emergencyTripsLeft,
                                    roomEntities, entityCounts))
            {
                cout << " Game saved to " << SAVE_FILE << endl;
            }
            else
            {
                cout << " The game could not be saved. Does the 'out' folder exist?" << endl;
            }
        }
        // ---------------- quit ----------------
        else if (command == "quit" || command == "exit")
        {
            string answer = "";
            cout << " Save the game before quitting? (y/n): ";
            if (getline(cin, answer) && !answer.empty() && (answer[0] == 'y' || answer[0] == 'Y'))
            {
                if (saveGameStateToFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                                        inventory, inventoryCount, objectives, emergencyTripsLeft,
                                        roomEntities, entityCounts))
                {
                    cout << " Game saved to " << SAVE_FILE << endl;
                }
                else
                {
                    cout << " The game could not be saved." << endl;
                }
            }
            cout << " Leaving the game. See you!" << endl;
            running = false;
        }
        // ---------------- anything else ----------------
        else
        {
            cout << " Unknown command '" << command << "'. Type 'help' to see all commands." << endl;
        }

        // Show the numbers after every action that used Energy or Time
        if (actionDone)
        {
            cout << " [Energy " << energy << " | Time " << time << " | Score " << score << "]" << endl;
        }
    }
}