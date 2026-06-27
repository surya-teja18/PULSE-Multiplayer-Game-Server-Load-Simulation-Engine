#include "Config.h"
#include "Logger.h"
#include "Utils.h"
#include "Server.h"
#include "ClientSimulator.h"
#include "ReportGenerator.h"
#include "MetricsCollector.h"
#include <iostream>
#include <string>
#include <vector>
#include <thread>
#include <chrono>
#include <memory>
#include <csignal>

using namespace GameSimulator;

// Signal handler callback
void signalHandler(int signum) {
    std::cout << "\n[Signal] Interrupt signal (" << signum << ") received. Initiating graceful shutdown...\n";
    g_keepRunning = false;
}

// Print CLI helper
void printUsage() {
    std::cout << "=================================================================\n"
              << "                   GAME SERVER LOAD SIMULATOR                    \n"
              << "=================================================================\n"
              << "Usage: LoadSimulator [options]\n\n"
              << "Options:\n"
              << "  --server           Run in Server-only mode\n"
              << "  --client           Run in Client-only mode (requires running server)\n"
              << "  --host <ip>        Target server IP address (default: 127.0.0.1)\n"
              << "  --port <port>      Server TCP port (default: from config/config.json)\n"
              << "  --clients <N>      Number of simulated clients (default: from config/config.json)\n"
              << "  --requests <N>     Number of requests per client (default: from config/config.json)\n"
              << "  --threads <N>      Server thread pool size (default: from config/config.json)\n"
              << "  --delay <ms>       Base processing delay in ms (default: from config/config.json)\n"
              << "  --duration <sec>   Maximum simulation duration (default: 0 = unlimited)\n"
              << "  --output <folder>  Output folder for reports (default: from config/config.json)\n"
              << "  --help             Show this help screen\n"
              << "=================================================================\n";
}

int main(int argc, char* argv[]) {
    // Register signal handlers for clean terminal Ctrl+C shutdown
    std::signal(SIGINT, signalHandler);
    std::signal(SIGTERM, signalHandler);

    // Initialize Socket Subsystem (Winsock on Windows, no-op on POSIX)
    SocketSubsystem socketSubsystem;

    // Load configurations from config.json
    Config config;
    std::string configPath = "config/config.json";
    config.loadFromFile(configPath); // Will silently use hardcoded defaults if file not found

    // Initialize local overrides with configuration defaults
    bool runServer = true;
    bool runClient = true;
    std::string host = "127.0.0.1";
    int port = config.serverPort;
    int clients = config.clients;
    int requests = config.requestsPerClient;
    int threads = config.threadCount;
    int delay = config.delayMs;
    double maxDuration = 0.0;
    std::string outputFolder = config.outputFolder;

    // Parse overrides from command line arguments
    bool serverFlag = false;
    bool clientFlag = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printUsage();
            return 0;
        } else if (arg == "--server") {
            serverFlag = true;
        } else if (arg == "--client") {
            clientFlag = true;
        } else if (arg == "--host" && i + 1 < argc) {
            host = argv[++i];
        } else if (arg == "--port" && i + 1 < argc) {
            port = std::stoi(argv[++i]);
        } else if (arg == "--clients" && i + 1 < argc) {
            clients = std::stoi(argv[++i]);
        } else if (arg == "--requests" && i + 1 < argc) {
            requests = std::stoi(argv[++i]);
        } else if (arg == "--threads" && i + 1 < argc) {
            threads = std::stoi(argv[++i]);
        } else if (arg == "--delay" && i + 1 < argc) {
            delay = std::stoi(argv[++i]);
        } else if (arg == "--duration" && i + 1 < argc) {
            maxDuration = std::stod(argv[++i]);
        } else if (arg == "--output" && i + 1 < argc) {
            outputFolder = argv[++i];
        }
    }

    if (serverFlag && clientFlag) {
        std::cerr << "Error: Cannot run in both Server-only and Client-only modes simultaneously.\n";
        return 1;
    }

    if (serverFlag) {
        runServer = true;
        runClient = false;
    } else if (clientFlag) {
        runServer = false;
        runClient = true;
    }

    // Initialize Logger
    Logger& logger = Logger::getInstance();
    logger.init("simulator.log", LogLevel::INFO_LEVEL);

    logger.info("=================================================");
    logger.info("Starting Game Server Load Simulator Suite...");
    logger.info("=================================================");

    std::unique_ptr<Server> serverInstance;

    // 1. Launch Game Server if required
    if (runServer) {
        serverInstance = std::make_unique<Server>(port, threads, delay);
        if (!serverInstance->start()) {
            logger.error("Failed to start the Game Server!");
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }

    // 2. Launch Client Simulator if required
    if (runClient) {
        logger.info("Initializing simulator load generator...");
        logger.info("Target: " + host + ":" + std::to_string(port));
        logger.info("Clients: " + std::to_string(clients) + " | Requests/Client: " + std::to_string(requests));
        logger.info("Base delay: " + std::to_string(delay) + " ms | Max Duration: " + std::to_string(maxDuration) + " s");

        ClientSimulator simulator(host, port, clients, requests, delay, config.timeoutSec);
        
        // Execute simulation (blocks until done, timed out, or interrupted)
        simulator.runSimulation(maxDuration);

        // Generate and Print Performance Report
        ReportGenerator reporter;
        reporter.printConsoleReport();
        
        std::string reportPrefix = "simulation_report_" + std::to_string(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
        reporter.generateReports(outputFolder, reportPrefix);
    } else {
        // Server-only mode: loop until Ctrl+C signal is received
        logger.info("Running in Server-only mode. Press Ctrl+C to terminate...");
        while (g_keepRunning) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    }

    // 3. Graceful shutdown sequence
    if (serverInstance) {
        serverInstance->stop();
    }

    logger.info("Simulation suite finished successfully.");
    return 0;
}
