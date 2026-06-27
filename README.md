# Game Server Load Simulator

A high-performance, concurrent, cross-platform TCP Load Simulator built in modern C++17. This project is designed to simulate hundreds of concurrent virtual game clients sending gameplay commands to a TCP game server, measuring server throughput, latency distributions, and socket error behaviors under extreme load scenarios.

---

## 1. Project Overview & Resume Description

### Resume Action Points
* **Game Server Load Simulator (C++)**: Engineered a high-performance C++17 load simulator capable of generating 1,000+ concurrent TCP client connections to benchmark server throughput and measure response latencies down to microsecond precision.
* **Reactor Networking Architecture**: Built a multi-threaded TCP server leveraging an event-multiplexing `select()` Reactor loop to process connection lifecycles in a single thread, offloading gameplay processing to a thread-safe, work-stealing Thread Pool.
* **Analytical Telemetry**: Integrated thread-safe telemetry mechanisms using lock-free `std::atomic` Compare-and-Swap (CAS) counters and mutex-guarded latency vectors, generating detailed console dashboards and exporting JSON/CSV reports (P50, P95, P99, Throughput).

---

## 2. Architecture & Design

### Process Architecture Diagram
```mermaid
graph TD
    CLI[main.cpp CLI Entry] --> Config[Config Loader]
    CLI --> Server[TCP Server]
    CLI --> Simulator[ClientSimulator]
    
    subgraph TCP Server
        Server --> SelectLoop[select Multiplexer Thread]
        SelectLoop --> ClientList[Client Sockets Vector]
        SelectLoop -->|Offload requests| TP[ThreadPool]
        TP -->|Worker Threads 1...N| ProcessCmd[Process Command + Sleep]
        ProcessCmd -->|Send Response| ClientSocket[TCP Socket]
    end

    subgraph Client Simulator
        Simulator -->|Spawn client threads| ClientThreads[Client Thread 1...M]
        ClientThreads -->|Establish socket| ClientSocket
        ClientThreads -->|Send commands + Wait| ClientSocket
        ClientThreads -->|Collect latency| Metrics[MetricsCollector Singleton]
    end

    Metrics --> Reporter[ReportGenerator]
    Reporter -->|TXT Report| Txt[reports/summary.txt]
    Reporter -->|JSON Report| Json[reports/summary.json]
    Reporter -->|CSV Summary| CsvSum[reports/summary.csv]
    Reporter -->|CSV Raw Data| CsvRaw[reports/summary_raw.csv]
```

### Key Components
1. **Socket Subsystem (`Utils.h` / `Utils.cpp`)**: Platform-abstracted network socket layer wrapping Windows Winsock2 and Linux/POSIX sockets. Employs RAII to initialize and close socket frameworks automatically.
2. **ThreadPool (`ThreadPool.h` / `ThreadPool.cpp`)**: A task-queue-backed worker thread pool that accepts callable tasks via variadic templates, returning `std::future` objects to propagate results or exceptions across thread boundaries.
3. **MetricsCollector (`MetricsCollector.h` / `MetricsCollector.cpp`)**: A centralized collector tracking connection bounds, successes, and request execution times. Utilizes `std::atomic` for counters and a mutex-guarded cache-sorted vector for percentiles.
4. **ReportGenerator (`ReportGenerator.h` / `ReportGenerator.cpp`)**: Formats and exports data in JSON, CSV, and summary TXT structures for graph mapping.
5. **Server (`Server.h` / `Server.cpp`)**: Asynchronous TCP server utilizing a `select()` Reactor loop to handle connection acceptances and network read events in a single thread.
6. **ClientSimulator (`ClientSimulator.h` / `ClientSimulator.cpp`)**: Spawns multiple client threads simulating gameplay patterns with random delay spreads (jitter) to prevent step-lock synchronization.

---

## 3. Technologies Used
* **Standard**: C++17
* **Concurrency**: `std::thread`, `std::mutex`, `std::condition_variable`, `std::atomic`, `std::future`
* **Sockets**: Windows Winsock2 (`ws2_32`) / POSIX Sockets
* **STL Containers**: `std::vector`, `std::queue`, `std::string`, `std::unique_ptr`
* **C++17 Features**: `<filesystem>` directory management, `<chrono>` high-resolution clocks, `std::invoke_result_t` type deductions.

---

## 4. Directory Structure
```
GameServerLoadSimulator/
├── CMakeLists.txt            # CMake build configuration
├── README.md                 # Project manual & documentation
├── config/
│   └── config.json           # Default JSON configurations
├── include/
│   ├── Config.h              # JSON Configuration parser
│   ├── Logger.h              # Thread-safe Logger
│   ├── Utils.h               # Sockets & Random helpers
│   ├── ThreadPool.h          # Worker ThreadPool
│   ├── MetricsCollector.h    # Performance tracker
│   ├── ReportGenerator.h     # Exporters (JSON, CSV, TXT)
│   ├── Server.h              # TCP Server
│   └── ClientSimulator.h     # Load Simulator
├── src/
│   ├── main.cpp              # Entry point
│   ├── Logger.cpp            # Logger implementations
│   ├── Utils.cpp             # Sockets/Random implementations
│   ├── ThreadPool.cpp        # ThreadPool workers
│   ├── MetricsCollector.cpp  # Latency & state metrics
│   ├── ReportGenerator.cpp   # File writing formats
│   ├── Server.cpp            # Reactor socket loop
│   └── ClientSimulator.cpp   # Simulated client threads
└── reports/                  # Generated CSV, JSON, TXT reports
```

---

## 5. How to Build & Run

### Prerequisites
* **Windows**: A GCC compiler (MinGW-w64 with POSIX threads support) and CMake.
* **macOS / Linux**: GCC/Clang, Make, and CMake.

### Build Instructions
Prepend your compiler path to the environment PATH if it is not registered, then run:
```powershell
# Generate CMake build files
cmake -B build -S . -G "MinGW Makefiles"

# Compile the target in Debug or Release mode
cmake --build build --config Release
```

### Running the Simulator
The binary supports running the server, client, or both (integration mode) depending on CLI parameters:

```bash
# Run both Server & Clients in a combined integration test (loads config/config.json)
./build/bin/LoadSimulator

# Run Server in standalone daemon mode
./build/bin/LoadSimulator --server --port 8080 --threads 8

# Run Client Simulator against an external server
./build/bin/LoadSimulator --client --host 127.0.0.1 --port 8080 --clients 500 --requests 100 --delay 10
```

---

## 6. Telemetry & Metrics Explained
* **Throughput (Requests/Sec)**: Total requests processed divided by simulation duration.
* **Min/Avg/Max Latency**: Bounds and averages of round-trip times (RTT) from command transmission to response reception.
* **P50 (Median)**: The latency value under which 50% of the requests fell.
* **P95 / P99 (Percentiles)**: Crucial tail-latency indicators, showing the latency ceiling for 95% and 99% of requests. Evaluates worst-case server response times.

---

## 7. Deep-Dive Interview Questions

### Q1: Why is `select()` or `poll()` preferred over spawning a new thread for every client connection in a production TCP game server?
* **A**: A thread-per-connection approach scales poorly ($O(N)$ threads). Each thread consumes a significant memory stack (typically 1MB-8MB on Windows/Linux). With 1,000+ connections, thread context-switching overhead wastes CPU cycles, and lock contention rises. A Reactor pattern using `select()` multiplexes multiple sockets onto a single thread, conserving memory and CPU, while offloading computation tasks to a worker pool.

### Q2: How did you implement lock-free metrics collection for connections?
* **A**: For peak concurrent connections, we used `std::atomic<size_t>` and a CAS (Compare-And-Swap) loop:
  ```cpp
  size_t peak = m_peakConnections.load();
  while (current > peak && !m_peakConnections.compare_exchange_weak(peak, current)) {
      // Loop re-evaluates 'peak' if another thread updated it concurrently.
  }
  ```
  This guarantees that peak updates are atomic and thread-safe without invoking mutex locks, reducing hot-path lock contention.

### Q3: What is "client synchronization" in load testing, and how did you prevent it?
* **A**: When many clients run concurrently, they can align their request intervals due to OS thread scheduling, causing massive traffic bursts (step-locking). We solved this by adding **jitter** (random deviations of $\pm 50\%$ from the base delay time) to each client's inter-request sleep, distributing traffic evenly.

---

## 8. Future Improvements
* **Epoll (Linux) & IOCP (Windows) Integration**: Replace `select()` with native system multiplexers to scale to 50,000+ connections.
* **Websocket Protocol**: Support HTML5 clients.
* **SQLite Persistence**: Store historical telemetry.
