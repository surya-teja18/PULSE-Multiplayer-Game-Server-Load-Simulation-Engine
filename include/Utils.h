#pragma once
#include <string>
#include <vector>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET socket_t;
#define INVALID_SOCKET_VAL INVALID_SOCKET
#define SOCKET_ERROR_VAL SOCKET_ERROR
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
typedef int socket_t;
#define INVALID_SOCKET_VAL -1
#define SOCKET_ERROR_VAL -1
#endif

#include <atomic>

namespace GameSimulator {

extern std::atomic<bool> g_keepRunning;

// RAII wrapper to initialize and clean up Windows Sockets (Winsock).
// On non-Windows platforms, it is a no-op.
class SocketSubsystem {
public:
    SocketSubsystem();
    ~SocketSubsystem();

    // Disable copy
    SocketSubsystem(const SocketSubsystem&) = delete;
    SocketSubsystem& operator=(const SocketSubsystem&) = delete;
};

namespace Utils {
    // Make a socket non-blocking or blocking
    bool setNonBlocking(socket_t sock, bool nonBlocking);

    // Close socket in a cross-platform manner
    void closeSocket(socket_t sock);

    // Returns a human-readable string representation of the last socket error
    std::string getLastErrorString();

    // Generate random gameplay commands
    std::string getRandomCommand();

    // Returns simulated execution delay for specific commands
    int getCommandDelay(const std::string& command, int baseDelayMs);

    // Thread-safe random integer generator
    int getRandomInt(int min, int max);
}

} // namespace GameSimulator
