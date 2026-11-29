#include "simulator.h"
#include "level.h"
#include "logger.h"
#include "viewer_iface.h"
#include "util.h"
#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
using namespace std;

// File names used by the game
static const char* MAP_FILE = "./data/building.txt";
static const char* INIT_STATE_FILE = "./data/initial-state.txt";
static const char* SAVE_FILE = "./out/savegame.txt";

// Read one line typed by the player. Returns false if the input was closed.
static bool readLine(const char* prompt, string& answer)
{
    cout << prompt;

    if (!getline(cin, answer))
    {
        cout << endl << "No input received. Closing the game." << endl;
        return false;
    }

    // Remove the '\r' that Windows may add at the end of a line
    if (!answer.empty() && answer[answer.length() - 1] == '\r')
    {
        answer.erase(answer.length() - 1);
    }

    return true;
}


// Show the title and the mission text
static void printTitle()
{
    cout << "===========================================" << endl;
    cout << "           THE LAST TRAIN                  " << endl;
    cout << "===========================================" << endl;
    cout << " Rescue the injured passenger and the cat," << endl;
    cout << " open the cabinet for the Train Key, repair" << endl;
    cout << " Lift 2 and board the train before your" << endl;
    cout << " Energy or Time reaches 0." << endl;
    cout << "===========================================" << endl;
    cout << endl;
}
static int askMenuChoice()
{
    while (true)
    {
        cout << endl;
        cout << "-------------- MAIN MENU --------------" << endl;
        cout << " 1. New Game" << endl;
        cout << " 2. Load Game" << endl;
        cout << " 3. Quit" << endl;
        cout << "---------------------------------------" << endl;

        string answer;
        if (!readLine(" Choose 1, 2 or 3: ", answer))
        {
            return 0;
        }

        if (answer == "1" || answer == "2" || answer == "3")
        {
            return answer[0] - '0';
        }

        cout << " Please type 1, 2 or 3." << endl;
    }
}
static bool resetGame(int& playerFloor, int& playerRoom,
               int& energy, int& time, int& score,
               char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
               bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
               char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
               char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
               int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    if (!loadBuildingMap(MAP_FILE, horizontalConn, roomEntities, entityCounts))
    {
        cout << "Error: Could not load " << MAP_FILE << endl;
        cout << "Tip: run the game from the project folder (the one that contains data/)." << endl;
        return false;
    }

    if (!loadInitialState(INIT_STATE_FILE, playerFloor, playerRoom, energy, time, score,
                          inventory, inventoryCount, objectives, emergencyTripsLeft))
    {
        cout << "Error: Could not load " << INIT_STATE_FILE << endl;
        return false;
    }

    return true;
}


// Try to load the saved game. Returns true if it worked.
static bool loadSavedGame(int& playerFloor, int& playerRoom,
                   int& energy, int& time, int& score,
                   char inventory[MAX_INVENTORY_CAPACITY], int& inventoryCount,
                   bool objectives[NUM_OBJECTIVES], int& emergencyTripsLeft,
                   char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM],
                   int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR])
{
    // Is there a save file at all?
    ifstream saveCheck(SAVE_FILE);
    if (!saveCheck.is_open())
    {
        cout << " No saved game was found. Choose New Game instead." << endl;
        return false;
    }
    saveCheck.close();

    if (!loadGameStateFromFile(SAVE_FILE, playerFloor, playerRoom, energy, time, score,
                               inventory, inventoryCount, objectives, emergencyTripsLeft,
                               roomEntities, entityCounts))
    {
        cout << " The saved game is damaged and could not be loaded." << endl;
        return false;
    }

    cout << " Saved game loaded. Welcome back!" << endl;
    return true;
}


// Let the player choose the starting room.
// Returns false only if the input was closed.
static bool chooseStartRoom(const char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1],
                     int& playerFloor, int& playerRoom)
{
    renderAsciiBuilding(0, 0);
    cout << endl;
    cout << "Choose your starting room." << endl;

    while (true)
    {
        string line;
        if (!readLine("Enter floor and room, for example 3 2 : ", line))
        {
            return false;
        }

        // Read two numbers from the line
        istringstream numbers(line);
        int chosenFloor = 0;
        int chosenRoom = 0;

        if (!(numbers >> chosenFloor >> chosenRoom))
        {
            cout << "Please enter two numbers." << endl;
        }
        else if (chosenFloor < 1 || chosenFloor > NUM_FLOORS ||
                 chosenRoom < 1 || chosenRoom > ROOMS_PER_FLOOR)
        {
            cout << "That room does not exist. Floors are 1-" << NUM_FLOORS
                 << " and rooms are 1-" << ROOMS_PER_FLOOR << "." << endl;
        }
        else if (!validateStartingRoom(chosenFloor, chosenRoom, horizontalConn))
        {
            cout << "The train cannot be reached from F" << chosenFloor << "-R"
                 << chosenRoom << ". Choose another room." << endl;
        }
        else
        {
            playerFloor = chosenFloor;
            playerRoom = chosenRoom;
            cout << "You start in room F" << playerFloor << "-R" << playerRoom << "." << endl;
            cout << endl;
            return true;
        }
    }
}

// Ask "Play again?". Returns true only if the player typed y.
static bool askPlayAgain()
{
    while (true)
    {
        string answer;
        cout << endl;
        if (!readLine("Play again? (y/n): ", answer))
        {
            return false;
        }

        if (answer == "y" || answer == "Y")
        {
            return true;
        }

        if (answer == "n" || answer == "N")
        {
            return false;
        }

        cout << "Please type y or n." << endl;
    }
}


int main()
{
    // ---------------- Player state ----------------
    int playerFloor = 0;            // 0 means "start room not chosen yet"
    int playerRoom = 0;
    int energy = INITIAL_ENERGY;
    int time = INITIAL_TIME;
    int score = INITIAL_SCORE;

    char inventory[MAX_INVENTORY_CAPACITY];
    int inventoryCount = 0;
    int emergencyTripsLeft = 0;

    for (int i = 0; i < MAX_INVENTORY_CAPACITY; ++i)
    {
        inventory[i] = ENT_NONE;
    }

    // ---------------- Objective state ----------------
    bool objectives[NUM_OBJECTIVES] = { false };

    // ---------------- Building: connections and items ----------------
    char horizontalConn[NUM_FLOORS][ROOMS_PER_FLOOR - 1];
    char roomEntities[NUM_FLOORS][ROOMS_PER_FLOOR][MAX_ENTITIES_PER_ROOM];
    int entityCounts[NUM_FLOORS][ROOMS_PER_FLOOR] = { 0 };

    printTitle();

    // ---------------- Menu and play-again loop ----------------
    bool keepPlaying = true;

    while (keepPlaying)
    {
        int choice = askMenuChoice();

        // 3 = Quit, 0 = input closed
        if (choice == 0 || choice == 3)
        {
            break;
        }

        // Start from a clean game every time
        if (!resetGame(playerFloor, playerRoom, energy, time, score,
                       inventory, inventoryCount, objectives, emergencyTripsLeft,
                       horizontalConn, roomEntities, entityCounts))
        {
            return 1;
        }

        if (choice == 2)
        {
            // Load Game: if it fails, go back to the menu
            if (!loadSavedGame(playerFloor, playerRoom, energy, time, score,
                               inventory, inventoryCount, objectives, emergencyTripsLeft,
                               roomEntities, entityCounts))
            {
                continue;
            }
            cout << endl;
        }
        else
        {
            // New Game: the player chooses the starting room
            if (!chooseStartRoom(horizontalConn, playerFloor, playerRoom))
            {
                break;
            }
        }

        cout << "===========================================" << endl;
        cout << " SIMULATION STARTED" << endl;
        cout << "===========================================" << endl;

        runSimulation(playerFloor, playerRoom, energy, time, score,
                      inventory, inventoryCount, objectives, emergencyTripsLeft,
                      horizontalConn, roomEntities, entityCounts);

        keepPlaying = askPlayAgain();
    }

    cout << endl;
    cout << "Game finished. Thank you for playing THE LAST TRAIN!" << endl;

    return 0;
}