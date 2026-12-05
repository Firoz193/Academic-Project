#include <iostream>
#include <pthread.h>
#include <semaphore.h>
#include <vector>
#include <cstdlib>
#include <cerrno>
#include <sched.h>

using namespace std;

// Global shared variables
int totalTickets;                   // Total tickets
int totalShows;                     // Total shows
int remainingTickets;               // Unsold tickets

vector<int> availableSeats;         // Seats per show
vector<sem_t> showSemaphores;       // Semaphore for each show

// Mutex lock for shared data
pthread_mutex_t bookingMutex = PTHREAD_MUTEX_INITIALIZER;

// User thread information
struct User {
    int userId;                     // Unique user ID
};

// Function executed by each user thread
void* bookTicket(void* arg)
{
    User* user = (User*)arg;        // Get user information

    int userId = user->userId;      // Current user ID
    int startShow = userId % totalShows; // Starting show

    cout << "User " << userId << " started booking.\n";

    // Continue booking while tickets are available
    while (true)
    {
        // Check remaining tickets
        pthread_mutex_lock(&bookingMutex);

        bool ticketsAvailable = (remainingTickets > 0);

        pthread_mutex_unlock(&bookingMutex);

        if (!ticketsAvailable)
            break;

        bool booked = false;        // Booking status

        // Try all shows for available tickets
        for (int i = 0; i < totalShows; i++)
        {
            int showId = (startShow + i) % totalShows; // Show index

            // Try to acquire one ticket
            if (sem_trywait(&showSemaphores[showId]) == 0)
            {
                // Update shared booking data
                pthread_mutex_lock(&bookingMutex);

                availableSeats[showId]--;
                remainingTickets--;

                cout << "User " << userId
                     << " successfully booked a ticket for Show "
                     << showId + 1
                     << " | Remaining seats: "
                     << availableSeats[showId]
                     << " | Total tickets left: "
                     << remainingTickets << endl;

                pthread_mutex_unlock(&bookingMutex);

                booked = true;

                // Move to the next show
                startShow = (showId + 1) % totalShows;

                break;
            }
            // Handle semaphore errors
            else if (errno != EAGAIN)
            {
                perror("Semaphore error");
            }
        }

        // Yield CPU if no ticket is booked
        if (!booked)
        {
            sched_yield();
        }
    }

    cout << "User " << userId << " finished booking.\n";

    pthread_exit(NULL);             // Terminate thread
}


// Main function
int main(int argc, char* argv[])
{
    // Check command-line arguments
    if (argc != 4)
    {
        cout << "Usage: ./movie <users> <tickets> <shows>\n";
        return 1;
    }

    // Read input values
    int totalUsers = atoi(argv[1]); // Number of users
    totalTickets = atoi(argv[2]);   // Number of tickets
    totalShows = atoi(argv[3]);     // Number of shows

    // Validate input values
    if (totalUsers <= 0 || totalTickets < 0 || totalShows <= 0)
    {
        cout << "Invalid input!\n";
        cout << "Users and Shows must be positive.\n";
        cout << "Tickets cannot be negative.\n";
        return 1;
    }

    remainingTickets = totalTickets; // Initialize tickets

    // Allocate memory dynamically
    availableSeats.resize(totalShows);
    showSemaphores.resize(totalShows);

    // Distribute tickets among shows
    int baseTickets = totalTickets / totalShows; // Equal tickets
    int extraTickets = totalTickets % totalShows; // Extra tickets

    int initialized = 0;            // Initialized semaphore count

    // Initialize seats and semaphores
    for (int i = 0; i < totalShows; i++)
    {
        availableSeats[i] = baseTickets;

        // Distribute extra tickets
        if (i < extraTickets)
        {
            availableSeats[i]++;
        }

        // Initialize semaphore for each show
        if (sem_init(&showSemaphores[i], 0, availableSeats[i]) != 0)
        {
            perror("Semaphore initialization failed");

            // Destroy previously initialized semaphores
            for (int j = 0; j < initialized; j++)
            {
                sem_destroy(&showSemaphores[j]);
            }

            return 1;
        }

        initialized++;
    }

    // Display system information
    cout << "\n====================================\n";
    cout << "       STAR CINEPLEX SYSTEM\n";
    cout << "====================================\n";

    cout << "Total Users   : " << totalUsers << endl;
    cout << "Total Tickets : " << totalTickets << endl;
    cout << "Total Shows   : " << totalShows << endl;

    // Display initial show details
    cout << "\nInitial Show Details:\n";

    for (int i = 0; i < totalShows; i++)
    {
        cout << "Show " << i + 1
             << " : " << availableSeats[i]
             << " tickets\n";
    }

    cout << "\nBooking process started...\n\n";

    // Create user threads dynamically
    vector<pthread_t> threads(totalUsers); // Thread IDs
    vector<User> users(totalUsers);         // User data

    int createdThreads = 0;                 // Created thread count

    // Create a thread for each user
    for (int i = 0; i < totalUsers; i++)
    {
        users[i].userId = i + 1;             // Assign user ID

        if (pthread_create(&threads[i], NULL,
                           bookTicket, &users[i]) != 0)
        {
            perror("Thread creation failed");
            break;
        }

        createdThreads++;
    }

    // Wait for all created threads
    for (int i = 0; i < createdThreads; i++)
    {
        pthread_join(threads[i], NULL);
    }

    // Display final booking report
    cout << "\n====================================\n";
    cout << "          FINAL REPORT\n";
    cout << "====================================\n";

    // Display each show's booking detailsg
    for (int i = 0; i < totalShows; i++)
    {
        cout << "Show " << i + 1
             << " | Sold Tickets: "
             << (baseTickets + (i < extraTickets ? 1 : 0))
                - availableSeats[i]
             << " | Remaining Seats: "
             << availableSeats[i] << endl;
    }

    // Display total booking summary
    cout << "\nTotal Tickets Sold: "
         << totalTickets - remainingTickets << endl;

    cout << "Total Tickets Remaining: "
         << remainingTickets << endl;

    cout << "\nAll user threads have terminated.\n";
    cout << "Movie Ticketing System closed.\n";

    // Destroy all semaphores
    for (int i = 0; i < totalShows; i++)
    {
        sem_destroy(&showSemaphores[i]);
    }

    // Destroy mutex lock
    pthread_mutex_destroy(&bookingMutex);

    return 0;
}
