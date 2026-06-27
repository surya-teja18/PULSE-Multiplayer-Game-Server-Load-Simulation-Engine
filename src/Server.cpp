#include "Server.h"
#include "Logger.h"
#include <iostream>
#include <sstream>
#include <cstring>
#include <algorithm>
#include <cctype>

namespace GameSimulator {

Server::Server(int port, int threadCount, int baseDelayMs) 
    : m_port(port),
      m_baseDelayMs(baseDelayMs),
      m_running(false),
      m_listenSock(INVALID_SOCKET_VAL),
      m_threadPool(threadCount) {}

Server::~Server() {
    stop();
}

bool Server::start() {
    if (m_running) return true;

    // 1. Create Listening Socket
    m_listenSock = socket(AF_INET, SOCK_STREAM, 0);
    if (m_listenSock == INVALID_SOCKET_VAL) {
        Logger::getInstance().error("Failed to create server listening socket: " + Utils::getLastErrorString());
        return false;
    }

    // 2. Set SO_REUSEADDR socket option to prevent address reuse blocks on fast restarts
    int opt = 1;
#ifdef _WIN32
    if (setsockopt(m_listenSock, SOL_SOCKET, SO_REUSEADDR, (const char*)&opt, sizeof(opt)) == SOCKET_ERROR_VAL) {
#else
    if (setsockopt(m_listenSock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == SOCKET_ERROR_VAL) {
#endif
        Logger::getInstance().warn("Failed to set SO_REUSEADDR: " + Utils::getLastErrorString());
    }

    // 3. Bind address details
    sockaddr_in address;
    std::memset(&address, 0, sizeof(address));
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(static_cast<uint16_t>(m_port));

    if (bind(m_listenSock, (struct sockaddr*)&address, sizeof(address)) == SOCKET_ERROR_VAL) {
        Logger::getInstance().error("Failed to bind server socket to port " + std::to_string(m_port) + ": " + Utils::getLastErrorString());
        Utils::closeSocket(m_listenSock);
        m_listenSock = INVALID_SOCKET_VAL;
        return false;
    }

    // 4. Start listening for incoming connections
    if (listen(m_listenSock, SOMAXCONN) == SOCKET_ERROR_VAL) {
        Logger::getInstance().error("Failed to listen on server socket: " + Utils::getLastErrorString());
        Utils::closeSocket(m_listenSock);
        m_listenSock = INVALID_SOCKET_VAL;
        return false;
    }

    m_running = true;
    m_listenThread = std::thread(&Server::listenLoop, this);
    Logger::getInstance().info("Game Server started on port " + std::to_string(m_port) + ". Listening for connections...");
    return true;
}

void Server::stop() {
    bool expected = true;
    if (m_running.compare_exchange_strong(expected, false)) {
        Logger::getInstance().info("Stopping Game Server...");
        
        // Wait for listener thread to finish
        if (m_listenThread.joinable()) {
            m_listenThread.join();
        }

        // Close listening socket
        Utils::closeSocket(m_listenSock);
        m_listenSock = INVALID_SOCKET_VAL;

        // Close all active client sockets
        {
            std::lock_guard<std::mutex> lock(m_clientsMutex);
            for (socket_t sd : m_clients) {
                Utils::closeSocket(sd);
            }
            m_clients.clear();
        }

        m_threadPool.shutdown();
        Logger::getInstance().info("Game Server stopped.");
    }
}

void Server::listenLoop() {
    // Make listening socket non-blocking for event checking
    Utils::setNonBlocking(m_listenSock, true);

    while (m_running) {
        fd_set readfds;
        FD_ZERO(&readfds);

        // Add listening socket to select monitoring set
        FD_SET(m_listenSock, &readfds);
        socket_t max_sd = m_listenSock;

        {
            std::lock_guard<std::mutex> lock(m_clientsMutex);
            for (socket_t sd : m_clients) {
                FD_SET(sd, &readfds);
                if (sd > max_sd) {
                    max_sd = sd;
                }
            }
        }

        // 100ms timeout for select, allowing periodic checks on stop flag
        timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 100000; 

        int activity = select(static_cast<int>(max_sd + 1), &readfds, nullptr, nullptr, &tv);

        if (activity < 0) {
            if (m_running) {
                Logger::getInstance().error("select error in Game Server loop: " + Utils::getLastErrorString());
            }
            continue;
        }

        if (activity == 0) {
            continue; // Timeout
        }

        // Check if there is an incoming connection on listening socket
        if (FD_ISSET(m_listenSock, &readfds)) {
            sockaddr_in clientAddr;
            int addrLen = sizeof(clientAddr);
#ifdef _WIN32
            socket_t newSock = accept(m_listenSock, (struct sockaddr*)&clientAddr, &addrLen);
#else
            socket_t newSock = accept(m_listenSock, (struct sockaddr*)&clientAddr, (socklen_t*)&addrLen);
#endif
            if (newSock != INVALID_SOCKET_VAL) {
                Utils::setNonBlocking(newSock, true);
                {
                    std::lock_guard<std::mutex> lock(m_clientsMutex);
                    m_clients.push_back(newSock);
                }
                Logger::getInstance().debug("New client connection accepted, socket fd: " + std::to_string(newSock));
            } else {
                Logger::getInstance().warn("accept failed: " + Utils::getLastErrorString());
            }
        }

        // Check readability of all client sockets
        {
            std::lock_guard<std::mutex> lock(m_clientsMutex);
            for (auto it = m_clients.begin(); it != m_clients.end(); ) {
                socket_t sd = *it;
                if (FD_ISSET(sd, &readfds)) {
                    char buffer[1024];
                    int valread = recv(sd, buffer, sizeof(buffer) - 1, 0);
                    
                    if (valread <= 0) {
#ifdef _WIN32
                        int err = WSAGetLastError();
                        if (valread == SOCKET_ERROR_VAL && err == WSAEWOULDBLOCK) {
                            it++;
                            continue; // No data currently available
                        }
#else
                        if (valread < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) {
                            it++;
                            continue; // No data currently available
                        }
#endif
                        // Connection closed or error
                        Logger::getInstance().debug("Client disconnected, socket fd: " + std::to_string(sd));
                        Utils::closeSocket(sd);
                        it = m_clients.erase(it);
                    } else {
                        buffer[valread] = '\0';
                        std::string request(buffer);
                        
                        // Handle multiple newline-delimited requests in buffer
                        std::stringstream ss(request);
                        std::string commandLine;
                        while (std::getline(ss, commandLine, '\n')) {
                            // Trim carriage return
                            if (!commandLine.empty() && commandLine.back() == '\r') {
                                commandLine.pop_back();
                            }
                            // Clean whitespace
                            commandLine.erase(commandLine.begin(), std::find_if(commandLine.begin(), commandLine.end(), [](unsigned char ch) {
                                return !std::isspace(ch);
                            }));
                            commandLine.erase(std::find_if(commandLine.rbegin(), commandLine.rend(), [](unsigned char ch) {
                                return !std::isspace(ch);
                            }).base(), commandLine.end());

                            if (!commandLine.empty()) {
                                processClientRequest(sd, commandLine);
                            }
                        }
                        it++;
                    }
                } else {
                    it++;
                }
            }
        }
    }
}

void Server::processClientRequest(socket_t clientSock, const std::string& command) {
    // Process request asynchronously using the ThreadPool
    m_threadPool.enqueue([this, clientSock, command]() {
        Logger::getInstance().debug("Processing command: [" + command + "] on socket fd: " + std::to_string(clientSock));

        // 1. Simulate processing delay
        int delay = Utils::getCommandDelay(command, m_baseDelayMs);
        if (delay > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(delay));
        }

        // 2. Format response
        std::string response = "OK " + command + "\n";

        // 3. Send response back
        int result = send(clientSock, response.c_str(), static_cast<int>(response.size()), 0);
        if (result == SOCKET_ERROR_VAL) {
            Logger::getInstance().warn("Failed to send response to client socket fd: " + std::to_string(clientSock) + " - " + Utils::getLastErrorString());
        }
    });
}

} // namespace GameSimulator
