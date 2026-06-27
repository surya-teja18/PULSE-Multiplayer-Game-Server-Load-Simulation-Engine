#include "Utils.h"
#include "Logger.h"
#include <random>
#include <sstream>
#include <cstring>

#ifdef _MSC_VER
#pragma comment(lib, "ws2_32.lib")
#endif

namespace GameSimulator {

std::atomic<bool> g_keepRunning(true);

SocketSubsystem::SocketSubsystem() {
#ifdef _WIN32
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        Logger::getInstance().error("WSAStartup failed with error: " + std::to_string(result));
    } else {
        Logger::getInstance().debug("Winsock initialized successfully.");
    }
#endif
}

SocketSubsystem::~SocketSubsystem() {
#ifdef _WIN32
    WSACleanup();
    Logger::getInstance().debug("Winsock cleaned up.");
#endif
}

namespace Utils {

bool setNonBlocking(socket_t sock, bool nonBlocking) {
#ifdef _WIN32
    u_long mode = nonBlocking ? 1 : 0;
    return ioctlsocket(sock, FIONBIO, &mode) == 0;
#else
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags == -1) return false;
    flags = nonBlocking ? (flags | O_NONBLOCK) : (flags & ~O_NONBLOCK);
    return fcntl(sock, F_SETFL, flags) == 0;
#endif
}

void closeSocket(socket_t sock) {
    if (sock != INVALID_SOCKET_VAL) {
#ifdef _WIN32
        closesocket(sock);
#else
        close(sock);
#endif
    }
}

std::string getLastErrorString() {
#ifdef _WIN32
    int err = WSAGetLastError();
    char* s = nullptr;
    FormatMessageA(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, err, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPSTR)&s, 0, nullptr
    );
    std::string errorStr = "WSAGetLastError = " + std::to_string(err);
    if (s) {
        errorStr += " (" + std::string(s) + ")";
        LocalFree(s);
    }
    // Strip trailing newlines
    while (!errorStr.empty() && (errorStr.back() == '\n' || errorStr.back() == '\r')) {
        errorStr.pop_back();
    }
    return errorStr;
#else
    return std::string(strerror(errno)) + " (errno=" + std::to_string(errno) + ")";
#endif
}

std::string getRandomCommand() {
    static const std::vector<std::string> commands = {
        "MOVE", "PING", "JUMP", "CHAT", "LOGIN", "SHOOT", "LOGOUT"
    };
    int idx = getRandomInt(0, static_cast<int>(commands.size()) - 1);
    return commands[idx];
}

int getCommandDelay(const std::string& command, int baseDelayMs) {
    // Simulate proportional processing delays based on command type
    if (command == "MOVE") {
        return getRandomInt(1, baseDelayMs);
    } else if (command == "CHAT") {
        return getRandomInt(2, baseDelayMs * 3);
    } else if (command == "SHOOT") {
        return getRandomInt(2, baseDelayMs * 2);
    } else if (command == "JUMP") {
        return getRandomInt(1, baseDelayMs);
    } else if (command == "PING") {
        return 1; // Ping is fast
    } else if (command == "LOGIN") {
        return getRandomInt(5, baseDelayMs * 4);
    } else if (command == "LOGOUT") {
        return getRandomInt(3, baseDelayMs * 2);
    }
    return baseDelayMs;
}

int getRandomInt(int min, int max) {
    // Use thread_local random engine for lock-free concurrency safety
    thread_local std::random_device rd;
    thread_local std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(min, max);
    return dis(gen);
}

} // namespace Utils
} // namespace GameSimulator
