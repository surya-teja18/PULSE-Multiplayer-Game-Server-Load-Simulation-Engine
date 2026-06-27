#pragma once
#include <atomic>
#include <string>
#include <vector>
#include <thread>

namespace GameSimulator {

class ClientSimulator {
public:
    // Configure client load generator
    ClientSimulator(const std::string& host, int port, int clientCount, int requestsPerClient, int delayMs, int timeoutSec);
    ~ClientSimulator();

    // Start simulation running N concurrent client threads, with an optional maximum execution duration limit
    void runSimulation(double maxDurationSec = 0.0);
    
    // Stop the simulation and cancel all client loops immediately
    void stop();

    // Disable copy
    ClientSimulator(const ClientSimulator&) = delete;
    ClientSimulator& operator=(const ClientSimulator&) = delete;

private:
    // Core loop executed by each individual simulated client thread
    void clientThreadLoop(int clientId);

    std::string m_host;
    int m_port;
    int m_clientCount;
    int m_requestsPerClient;
    int m_delayMs;
    int m_timeoutSec;
    
    std::atomic<bool> m_running;
    std::vector<std::thread> m_clientThreads;
};

} // namespace GameSimulator
