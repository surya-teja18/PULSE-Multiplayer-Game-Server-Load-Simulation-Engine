#pragma once
#include <string>

namespace GameSimulator {

class ReportGenerator {
public:
    ReportGenerator() = default;
    ~ReportGenerator() = default;

    // Formats and displays a text-colored report on the console
    void printConsoleReport() const;

    // Writes TXT, CSV, JSON, and raw timestamped metrics files in the output directory
    bool generateReports(const std::string& outputFolder, const std::string& filenamePrefix) const;

private:
    bool writeTxtReport(const std::string& filepath) const;
    bool writeJsonReport(const std::string& filepath) const;
    bool writeCsvReport(const std::string& filepath) const;
    bool writeGraphCsvReport(const std::string& filepath) const;
};

} // namespace GameSimulator
