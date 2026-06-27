#include "MetricsCollector.h"
#include <algorithm>
#include <cmath>

namespace GameSimulator {

MetricsCollector& MetricsCollector::getInstance() {
    static MetricsCollector instance;
    return instance;
}

MetricsCollector::MetricsCollector() {
    reset();
}

void MetricsCollector::startSimulation() {
    std::lock_guard<std::mutex> lock(m_mutex);
    reset();
    m_startTime = std::chrono::high_resolution_clock::now();
    m_running = true;
}

void MetricsCollector::endSimulation() {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_running) {
        m_endTime = std::chrono::high_resolution_clock::now();
        m_running = false;
    }
}

void MetricsCollector::reset() {
    m_totalRequests = 0;
    m_successfulRequests = 0;
    m_failedRequests = 0;
    m_activeConnections = 0;
    m_peakConnections = 0;
    m_connectionsOpened = 0;
    m_connectionsClosed = 0;
    
    m_records.clear();
    m_sortedLatencies.clear();
    m_latenciesSorted = false;
    
    m_startTime = std::chrono::high_resolution_clock::now();
    m_endTime = m_startTime;
    m_running = false;
}

void MetricsCollector::recordRequest(const std::string& command, double latencyMs, bool success) {
    m_totalRequests++;
    if (success) {
        m_successfulRequests++;
    } else {
        m_failedRequests++;
    }

    std::lock_guard<std::mutex> lock(m_mutex);
    m_records.push_back({command, latencyMs, success, std::chrono::system_clock::now()});
    m_latenciesSorted = false;
}

void MetricsCollector::recordConnectionOpen() {
    m_connectionsOpened++;
    size_t current = ++m_activeConnections;
    
    // Lock-free Peak Concurrent Connection tracking using atomic compare-exchange loop
    size_t peak = m_peakConnections.load();
    while (current > peak && !m_peakConnections.compare_exchange_weak(peak, current)) {
        // Repeated if m_peakConnections was modified by another thread in the interim
    }
}

void MetricsCollector::recordConnectionClose() {
    m_connectionsClosed++;
    // Use CAS loop or check to ensure m_activeConnections never underflows
    size_t current = m_activeConnections.load();
    while (current > 0 && !m_activeConnections.compare_exchange_weak(current, current - 1)) {
        // Repeat until successful or active reaches 0
    }
}

size_t MetricsCollector::getTotalRequests() const { return m_totalRequests.load(); }
size_t MetricsCollector::getSuccessfulRequests() const { return m_successfulRequests.load(); }
size_t MetricsCollector::getFailedRequests() const { return m_failedRequests.load(); }
size_t MetricsCollector::getConnectionsOpened() const { return m_connectionsOpened.load(); }
size_t MetricsCollector::getConnectionsClosed() const { return m_connectionsClosed.load(); }
size_t MetricsCollector::getPeakConnections() const { return m_peakConnections.load(); }
size_t MetricsCollector::getActiveConnections() const { return m_activeConnections.load(); }

double MetricsCollector::getDurationSeconds() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto end = m_running ? std::chrono::high_resolution_clock::now() : m_endTime;
    std::chrono::duration<double> diff = end - m_startTime;
    return diff.count();
}

double MetricsCollector::getAverageLatency() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_records.empty()) return 0.0;
    
    double sum = 0.0;
    for (const auto& record : m_records) {
        sum += record.latencyMs;
    }
    return sum / m_records.size();
}

double MetricsCollector::getMinLatency() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_records.empty()) return 0.0;
    
    double minVal = m_records.front().latencyMs;
    for (const auto& record : m_records) {
        if (record.latencyMs < minVal) {
            minVal = record.latencyMs;
        }
    }
    return minVal;
}

double MetricsCollector::getMaxLatency() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_records.empty()) return 0.0;
    
    double maxVal = m_records.front().latencyMs;
    for (const auto& record : m_records) {
        if (record.latencyMs > maxVal) {
            maxVal = record.latencyMs;
        }
    }
    return maxVal;
}

void MetricsCollector::sortLatenciesIfNeeded() {
    if (m_latenciesSorted) return;
    
    m_sortedLatencies.clear();
    m_sortedLatencies.reserve(m_records.size());
    for (const auto& record : m_records) {
        m_sortedLatencies.push_back(record.latencyMs);
    }
    std::sort(m_sortedLatencies.begin(), m_sortedLatencies.end());
    m_latenciesSorted = true;
}

double MetricsCollector::getPercentileLatency(double percentile) {
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_records.empty()) return 0.0;
    
    sortLatenciesIfNeeded();
    
    // Nearest-rank percentile calculation
    size_t idx = static_cast<size_t>(std::ceil((percentile / 100.0) * m_sortedLatencies.size())) - 1;
    if (idx >= m_sortedLatencies.size()) {
        idx = m_sortedLatencies.size() - 1;
    }
    return m_sortedLatencies[idx];
}

double MetricsCollector::getMedianLatency() {
    return getPercentileLatency(50.0);
}

double MetricsCollector::getThroughput() const {
    double duration = getDurationSeconds();
    if (duration <= 0.0) return 0.0;
    return static_cast<double>(m_totalRequests.load()) / duration;
}

double MetricsCollector::getSuccessRate() const {
    size_t total = m_totalRequests.load();
    if (total == 0) return 0.0;
    return (static_cast<double>(m_successfulRequests.load()) / total) * 100.0;
}

double MetricsCollector::getFailureRate() const {
    size_t total = m_totalRequests.load();
    if (total == 0) return 0.0;
    return (static_cast<double>(m_failedRequests.load()) / total) * 100.0;
}

std::vector<RequestRecord> MetricsCollector::getRawRecords() {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_records; // Return copy for thread safety
}

} // namespace GameSimulator
