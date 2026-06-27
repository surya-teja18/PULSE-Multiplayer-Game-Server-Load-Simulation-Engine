#include "ReportGenerator.h"
#include "MetricsCollector.h"
#include "Logger.h"
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <map>
#include <algorithm>

namespace fs = std::filesystem;

namespace GameSimulator {

void ReportGenerator::printConsoleReport() const {
    MetricsCollector& mc = MetricsCollector::getInstance();
    
    std::cout << "\n\033[35m==================================================\033[0m\n";
    std::cout << "\033[1;35m             GAME SERVER LOAD REPORT              \033[0m\n";
    std::cout << "\033[35m==================================================\033[0m\n";
    std::cout << std::left << std::setw(30) << "Simulation Duration:" << std::fixed << std::setprecision(3) << mc.getDurationSeconds() << " seconds\n";
    std::cout << std::left << std::setw(30) << "Peak Connections:" << mc.getPeakConnections() << "\n";
    std::cout << std::left << std::setw(30) << "Connections Opened:" << mc.getConnectionsOpened() << "\n";
    std::cout << std::left << std::setw(30) << "Connections Closed:" << mc.getConnectionsClosed() << "\n";
    std::cout << std::left << std::setw(30) << "Total Requests:" << mc.getTotalRequests() << "\n";
    std::cout << std::left << std::setw(30) << "Successful Requests:" << "\033[32m" << mc.getSuccessfulRequests() << "\033[0m (" << std::fixed << std::setprecision(2) << mc.getSuccessRate() << "%)\n";
    std::cout << std::left << std::setw(30) << "Failed Requests:" << "\033[31m" << mc.getFailedRequests() << "\033[0m (" << std::fixed << std::setprecision(2) << mc.getFailureRate() << "%)\n";
    std::cout << std::left << std::setw(30) << "Throughput:" << std::fixed << std::setprecision(2) << mc.getThroughput() << " requests/sec\n";
    std::cout << "\033[36m--------------------------------------------------\033[0m\n";
    std::cout << "\033[1;36m             LATENCY STATISTICS (ms)              \033[0m\n";
    std::cout << "\033[36m--------------------------------------------------\033[0m\n";
    std::cout << std::left << std::setw(30) << "Minimum Latency:" << std::fixed << std::setprecision(2) << mc.getMinLatency() << " ms\n";
    std::cout << std::left << std::setw(30) << "Average Latency:" << std::fixed << std::setprecision(2) << mc.getAverageLatency() << " ms\n";
    std::cout << std::left << std::setw(30) << "Median Latency (P50):" << std::fixed << std::setprecision(2) << mc.getMedianLatency() << " ms\n";
    std::cout << std::left << std::setw(30) << "95th Percentile (P95):" << std::fixed << std::setprecision(2) << mc.getPercentileLatency(95.0) << " ms\n";
    std::cout << std::left << std::setw(30) << "99th Percentile (P99):" << std::fixed << std::setprecision(2) << mc.getPercentileLatency(99.0) << " ms\n";
    std::cout << std::left << std::setw(30) << "Maximum Latency:" << std::fixed << std::setprecision(2) << mc.getMaxLatency() << " ms\n";
    std::cout << "\033[35m==================================================\033[0m\n\n";
}

bool ReportGenerator::generateReports(const std::string& outputFolder, const std::string& filenamePrefix) const {
    try {
        if (!outputFolder.empty() && !fs::exists(outputFolder)) {
            fs::create_directories(outputFolder);
        }
    } catch (const std::exception& e) {
        Logger::getInstance().error("Failed to create report directory: " + outputFolder + " - " + e.what());
        return false;
    }

    std::string base = outputFolder.empty() ? filenamePrefix : outputFolder + "/" + filenamePrefix;
    
    bool txtOk = writeTxtReport(base + ".txt");
    bool jsonOk = writeJsonReport(base + ".json");
    bool csvOk = writeCsvReport(base + ".csv");
    bool graphOk = writeGraphCsvReport(base + "_raw.csv");

    if (txtOk && jsonOk && csvOk && graphOk) {
        Logger::getInstance().info("Successfully generated load simulation reports in: " + outputFolder);
        return true;
    }
    
    Logger::getInstance().error("Failed to write some simulation report files in: " + outputFolder);
    return false;
}

bool ReportGenerator::writeTxtReport(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    MetricsCollector& mc = MetricsCollector::getInstance();

    out << "==================================================\n";
    out << "             GAME SERVER LOAD REPORT              \n";
    out << "==================================================\n";
    out << "Simulation Duration: " << std::fixed << std::setprecision(3) << mc.getDurationSeconds() << " seconds\n";
    out << "Peak Connections:    " << mc.getPeakConnections() << "\n";
    out << "Connections Opened:  " << mc.getConnectionsOpened() << "\n";
    out << "Connections Closed:  " << mc.getConnectionsClosed() << "\n";
    out << "Total Requests:      " << mc.getTotalRequests() << "\n";
    out << "Successful Requests: " << mc.getSuccessfulRequests() << " (" << std::fixed << std::setprecision(2) << mc.getSuccessRate() << "%)\n";
    out << "Failed Requests:     " << mc.getFailedRequests() << " (" << std::fixed << std::setprecision(2) << mc.getFailureRate() << "%)\n";
    out << "Throughput:          " << std::fixed << std::setprecision(2) << mc.getThroughput() << " requests/sec\n";
    out << "--------------------------------------------------\n";
    out << "             LATENCY STATISTICS (ms)              \n";
    out << "--------------------------------------------------\n";
    out << "Minimum Latency:     " << std::fixed << std::setprecision(2) << mc.getMinLatency() << " ms\n";
    out << "Average Latency:     " << std::fixed << std::setprecision(2) << mc.getAverageLatency() << " ms\n";
    out << "Median Latency:      " << std::fixed << std::setprecision(2) << mc.getMedianLatency() << " ms\n";
    out << "95th Percentile:     " << std::fixed << std::setprecision(2) << mc.getPercentileLatency(95.0) << " ms\n";
    out << "99th Percentile:     " << std::fixed << std::setprecision(2) << mc.getPercentileLatency(99.0) << " ms\n";
    out << "Maximum Latency:     " << std::fixed << std::setprecision(2) << mc.getMaxLatency() << " ms\n";
    out << "==================================================\n";

    return true;
}

bool ReportGenerator::writeJsonReport(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    MetricsCollector& mc = MetricsCollector::getInstance();

    out << "{\n";
    out << "  \"simulation_duration_seconds\": " << mc.getDurationSeconds() << ",\n";
    out << "  \"peak_connections\": " << mc.getPeakConnections() << ",\n";
    out << "  \"connections_opened\": " << mc.getConnectionsOpened() << ",\n";
    out << "  \"connections_closed\": " << mc.getConnectionsClosed() << ",\n";
    out << "  \"total_requests\": " << mc.getTotalRequests() << ",\n";
    out << "  \"successful_requests\": " << mc.getSuccessfulRequests() << ",\n";
    out << "  \"failed_requests\": " << mc.getFailedRequests() << ",\n";
    out << "  \"success_rate_percent\": " << mc.getSuccessRate() << ",\n";
    out << "  \"failure_rate_percent\": " << mc.getFailureRate() << ",\n";
    out << "  \"throughput_requests_per_sec\": " << mc.getThroughput() << ",\n";
    out << "  \"latency_stats_ms\": {\n";
    out << "    \"min\": " << mc.getMinLatency() << ",\n";
    out << "    \"average\": " << mc.getAverageLatency() << ",\n";
    out << "    \"median\": " << mc.getMedianLatency() << ",\n";
    out << "    \"p95\": " << mc.getPercentileLatency(95.0) << ",\n";
    out << "    \"p99\": " << mc.getPercentileLatency(99.0) << ",\n";
    out << "    \"max\": " << mc.getMaxLatency() << "\n";
    out << "  }\n";
    out << "}\n";

    return true;
}

bool ReportGenerator::writeCsvReport(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    MetricsCollector& mc = MetricsCollector::getInstance();

    out << "Metric,Value\n";
    out << "Simulation Duration (s)," << mc.getDurationSeconds() << "\n";
    out << "Peak Connections," << mc.getPeakConnections() << "\n";
    out << "Connections Opened," << mc.getConnectionsOpened() << "\n";
    out << "Connections Closed," << mc.getConnectionsClosed() << "\n";
    out << "Total Requests," << mc.getTotalRequests() << "\n";
    out << "Successful Requests," << mc.getSuccessfulRequests() << "\n";
    out << "Failed Requests," << mc.getFailedRequests() << "\n";
    out << "Success Rate (%)," << mc.getSuccessRate() << "\n";
    out << "Failure Rate (%)," << mc.getFailureRate() << "\n";
    out << "Throughput (req/s)," << mc.getThroughput() << "\n";
    out << "Min Latency (ms)," << mc.getMinLatency() << "\n";
    out << "Avg Latency (ms)," << mc.getAverageLatency() << "\n";
    out << "Median Latency (ms)," << mc.getMedianLatency() << "\n";
    out << "P95 Latency (ms)," << mc.getPercentileLatency(95.0) << "\n";
    out << "P99 Latency (ms)," << mc.getPercentileLatency(99.0) << "\n";
    out << "Max Latency (ms)," << mc.getMaxLatency() << "\n";

    return true;
}

bool ReportGenerator::writeGraphCsvReport(const std::string& filepath) const {
    std::ofstream out(filepath);
    if (!out.is_open()) return false;

    MetricsCollector& mc = MetricsCollector::getInstance();
    auto records = mc.getRawRecords();

    out << "Timestamp_Epoch_Ms,Command,Latency_Ms,Success\n";
    for (const auto& r : records) {
        auto epochMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            r.timestamp.time_since_epoch()
        ).count();
        out << epochMs << "," << r.command << "," << r.latencyMs << "," << (r.success ? 1 : 0) << "\n";
    }

    return true;
}

} // namespace GameSimulator
