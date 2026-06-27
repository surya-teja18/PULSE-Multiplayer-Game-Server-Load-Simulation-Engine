#include "ClientSimulator.h"
#include "MetricsCollector.h"
#include "Logger.h"
#include "Utils.h"
#include <cstring>
#include <chrono>

namespace GameSimulator {

ClientSimulator::ClientSimulator(const std::string& host, int port, int clientCount, int requestsPerClient, int delayMs, int timeoutSec)
    : m_host(host),
      m_port(port),
      m_clientCount(clientCount),
      m_requestsPerClient(requestsPerClient),
      m_delayMs(delayMs),
      m_timeoutSec(timeoutSec),
      m_running(false) {}

ClientSimulator::~ClientSimulator() {
    stop();
}

void ClientSimulator::stop() {
    m_running = false;
}

void ClientSimulator::runSimulation(double maxDurationSec) {
    m_running = true;
    MetricsCollector::getInstance().startSimulation();

    Logger::getInstance().info("Starting Client Simulator with " + std::to_string(m_clientCount) + " concurrent threads...");
    
    m_clientThreads.reserve(m_clientCount);
    for (int i = 0; i < m_clientCount; ++i) {
        m_clientThreads.emplace_back(&ClientSimulator::clientThreadLoop, this, i + 1);
    }

    // Monitor threads completion and simulation duration
    auto start = std::chrono::high_resolution_clock::now();
    
    // Give threads a short moment to start and register connections
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    while (m_running) {
        // Stop if Ctrl+C or shutdown signal is received
        if (!g_keepRunning) {
            Logger::getInstance().info("Shutdown signal received. Cancelling clients...");
            stop();
            break;
        }

        // Stop if all active client connections drop to 0
        if (MetricsCollector::getInstance().getActiveConnections() == 0) {
            Logger::getInstance().debug("All client threads have completed their tasks.");
            break;
        }

        // Stop if simulation duration exceeds configured max limit
        if (maxDurationSec > 0.0) {
            auto now = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double> elapsed = now - start;
            if (elapsed.count() >= maxDurationSec) {
                Logger::getInstance().info("Simulation time limit reached (" + std::to_string(maxDurationSec) + "s). Stopping clients...");
                stop();
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    // Join all worker threads
    Logger::getInstance().debug("Waiting for all client threads to exit...");
    for (auto& t : m_clientThreads) {
        if (t.joinable()) {
            t.join();
        }
    }
    m_clientThreads.clear();
    m_running = false;
    
    MetricsCollector::getInstance().endSimulation();
    Logger::getInstance().info("Client Simulator simulation finished.");
}

void ClientSimulator::clientThreadLoop(int clientId) {
    MetricsCollector& mc = MetricsCollector::getInstance();
    mc.recordConnectionOpen();

    // 1. Create socket
    socket_t sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == INVALID_SOCKET_VAL) {
        Logger::getInstance().error("Client #" + std::to_string(clientId) + " socket creation failed: " + Utils::getLastErrorString());
        // Record all requests as failed since socket initialization failed
        for (int r = 0; r < m_requestsPerClient; ++r) {
            mc.recordRequest("CONNECT", 0.0, false);
        }
        mc.recordConnectionClose();
        return;
    }

    // 2. Set send and receive timeouts
#ifdef _WIN32
    DWORD timeout = m_timeoutSec * 1000;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, (const char*)&timeout, sizeof(timeout)) == SOCKET_ERROR_VAL ||
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, (const char*)&timeout, sizeof(timeout)) == SOCKET_ERROR_VAL) {
        Logger::getInstance().warn("Client #" + std::to_string(clientId) + " failed to set socket timeouts.");
    }
#else
    timeval tv;
    tv.tv_sec = m_timeoutSec;
    tv.tv_usec = 0;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) == SOCKET_ERROR_VAL ||
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv)) == SOCKET_ERROR_VAL) {
        Logger::getInstance().warn("Client #" + std::to_string(clientId) + " failed to set socket timeouts.");
    }
#endif

    // 3. Setup address structure and connect
    sockaddr_in serverAddr;
    std::memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(static_cast<uint16_t>(m_port));

#ifdef _WIN32
    InetPtonA(AF_INET, m_host.c_str(), &serverAddr.sin_addr);
#else
    inet_pton(AF_INET, m_host.c_str(), &serverAddr.sin_addr);
#endif

    if (connect(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR_VAL) {
        Logger::getInstance().warn("Client #" + std::to_string(clientId) + " failed to connect to " + m_host + ":" + std::to_string(m_port) + " - " + Utils::getLastErrorString());
        for (int r = 0; r < m_requestsPerClient; ++r) {
            mc.recordRequest("CONNECT", 0.0, false);
        }
        Utils::closeSocket(sock);
        mc.recordConnectionClose();
        return;
    }

    Logger::getInstance().debug("Client #" + std::to_string(clientId) + " connected to server.");

    // 4. Send gameplay requests loop
    char recvBuffer[1024];
    for (int r = 0; r < m_requestsPerClient && m_running; ++r) {
        // Add random spread factor to prevent synchronized lock-stepping across clients
        int jitteredDelay = Utils::getRandomInt(m_delayMs / 2, m_delayMs * 3 / 2);
        std::this_thread::sleep_for(std::chrono::milliseconds(jitteredDelay));

        if (!m_running) break;

        std::string command = Utils::getRandomCommand();
        std::string payload = command + "\n";

        auto start = std::chrono::high_resolution_clock::now();

        // Send request
        int sent = send(sock, payload.c_str(), static_cast<int>(payload.size()), 0);
        if (sent == SOCKET_ERROR_VAL) {
            Logger::getInstance().warn("Client #" + std::to_string(clientId) + " send error: " + Utils::getLastErrorString());
            mc.recordRequest(command, 0.0, false);
            break;
        }

        // Receive response
        int received = recv(sock, recvBuffer, sizeof(recvBuffer) - 1, 0);
        auto end = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double, std::milli> elapsed = end - start;

        if (received <= 0) {
            // Connection closed or timeout
            if (received == 0) {
                Logger::getInstance().warn("Client #" + std::to_string(clientId) + " connection closed by server on command: " + command);
            } else {
                Logger::getInstance().warn("Client #" + std::to_string(clientId) + " recv timeout or error: " + Utils::getLastErrorString() + " on command: " + command);
            }
            mc.recordRequest(command, elapsed.count(), false);
            break;
        } else {
            recvBuffer[received] = '\0';
            std::string response(recvBuffer);
            
            // Validate response signature
            bool isSuccess = (response.find("OK") != std::string::npos);
            mc.recordRequest(command, elapsed.count(), isSuccess);
        }
    }

    // 5. Clean up connection
    Logger::getInstance().debug("Client #" + std::to_string(clientId) + " disconnecting.");
    Utils::closeSocket(sock);
    mc.recordConnectionClose();
}

} // namespace GameSimulator
