#pragma once
#include <atomic>
#include <thread>
#include <mutex>
#include <vector>
#include <string>
#include "Utils.h"
#include "ThreadPool.h"

namespace GameSimulator {

class Server {
public:
    // Create TCP Server bound to a specific port and with thread count for request processing
    Server(int port, int threadCount, int baseDelayMs);
    ~Server();

    // Start listening thread
    bool start();

    // Stop listening thread and close all connections
    void stop();

    // Disable copy
    Server(const Server&) = delete;
    Server& operator=(const Server&) = delete;

private:
    // The main Reactor/Select listening thread loop
    void listenLoop();

    // Processes a single client command using the ThreadPool
    void processClientRequest(socket_t clientSock, const std::string& command);

    int m_port;
    int m_baseDelayMs;
    std::atomic<bool> m_running;

    socket_t m_listenSock;
    std::thread m_listenThread;

    ThreadPool m_threadPool;
    std::mutex m_clientsMutex;
    std::vector<socket_t> m_clients;
};

} // namespace GameSimulator
