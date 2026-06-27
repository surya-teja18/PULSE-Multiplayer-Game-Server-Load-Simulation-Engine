#pragma once
#include <vector>
#include <string>
#include <mutex>
#include <chrono>
#include <atomic>

namespace GameSimulator {

// Struct to store a detailed record of a single request
struct RequestRecord {
    std::string command;
    double latencyMs;
    bool success;
    std::chrono::system_clock::time_point timestamp;
};

class MetricsCollector {
public:
    static MetricsCollector& getInstance();

    // Disable copy constructors and assignment
    MetricsCollector(const MetricsCollector&) = delete;
    MetricsCollector& operator=(const MetricsCollector&) = delete;

    void startSimulation();
    void endSimulation();

    // Records a completed client gameplay request
    void recordRequest(const std::string& command, double latencyMs, bool success);
    
    // Connection tracking
    void recordConnectionOpen();
    void recordConnectionClose();

    // Reset statistics
    void reset();

    // Metrics calculations
    size_t getTotalRequests() const;
    size_t getSuccessfulRequests() const;
    size_t getFailedRequests() const;
    
    double getAverageLatency() const;
    double getMinLatency() const;
    double getMaxLatency() const;
    double getMedianLatency();
    double getPercentileLatency(double percentile);

    size_t getConnectionsOpened() const;
    size_t getConnectionsClosed() const;
    size_t getPeakConnections() const;
    size_t getActiveConnections() const;
    double getDurationSeconds() const;
    double getThroughput() const; 
    double getSuccessRate() const;
    double getFailureRate() const;

    // Get copies of raw request records
    std::vector<RequestRecord> getRawRecords();

private:
    MetricsCollector();
    ~MetricsCollector() = default;

    mutable std::mutex m_mutex;
    
    // High-performance atomic counters for hot paths
    std::atomic<size_t> m_totalRequests{0};
    std::atomic<size_t> m_successfulRequests{0};
    std::atomic<size_t> m_failedRequests{0};
    std::atomic<size_t> m_activeConnections{0};
    std::atomic<size_t> m_peakConnections{0};
    std::atomic<size_t> m_connectionsOpened{0};
    std::atomic<size_t> m_connectionsClosed{0};

    // Simulation timing parameters
    std::chrono::high_resolution_clock::time_point m_startTime;
    std::chrono::high_resolution_clock::time_point m_endTime;
    bool m_running = false;

    // Detailed request record lists (guarded by m_mutex)
    std::vector<RequestRecord> m_records;
    std::vector<double> m_sortedLatencies;
    bool m_latenciesSorted = false;

    void sortLatenciesIfNeeded();
};

} // namespace GameSimulator
