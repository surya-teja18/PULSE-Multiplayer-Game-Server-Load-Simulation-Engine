#pragma once
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

namespace GameSimulator {

struct Config {
    int serverPort = 8080;
    int clients = 100;
    int requestsPerClient = 10;
    int delayMs = 50;
    int threadCount = 8;
    int timeoutSec = 5;
    std::string outputFolder = "reports";

    // Helper to trim whitespace and quotes from a string
    static std::string cleanString(std::string str) {
        // Trim leading whitespace
        str.erase(str.begin(), std::find_if(str.begin(), str.end(), [](unsigned char ch) {
            return !std::isspace(ch);
        }));
        // Trim trailing whitespace
        str.erase(std::find_if(str.rbegin(), str.rend(), [](unsigned char ch) {
            return !std::isspace(ch);
        }).base(), str.end());

        // Trim leading and trailing quotes if present
        if (str.size() >= 2 && str.front() == '"' && str.back() == '"') {
            str = str.substr(1, str.size() - 2);
        }
        return str;
    }

    bool loadFromFile(const std::string& filepath) {
        std::ifstream file(filepath);
        if (!file.is_open()) {
            return false;
        }

        std::string line;
        while (std::getline(file, line)) {
            size_t colonPos = line.find(':');
            if (colonPos == std::string::npos) {
                continue;
            }

            std::string key = line.substr(0, colonPos);
            std::string val = line.substr(colonPos + 1);

            // Strip out JSON syntax characters from the key
            key.erase(std::remove(key.begin(), key.end(), '{'), key.end());
            key.erase(std::remove(key.begin(), key.end(), '}'), key.end());
            key.erase(std::remove(key.begin(), key.end(), '"'), key.end());
            key = cleanString(key);

            // Strip trailing commas and braces from the value
            size_t commaPos = val.find_last_of(',');
            if (commaPos != std::string::npos && val.find_first_not_of(" \t\r\n", commaPos + 1) == std::string::npos) {
                val = val.substr(0, commaPos);
            }
            val.erase(std::remove(val.begin(), val.end(), '}'), val.end());
            val.erase(std::remove(val.begin(), val.end(), '{'), val.end());
            val = cleanString(val);

            if (key.empty()) {
                continue;
            }

            try {
                if (key == "server_port") {
                    serverPort = std::stoi(val);
                } else if (key == "clients") {
                    clients = std::stoi(val);
                } else if (key == "requests_per_client") {
                    requestsPerClient = std::stoi(val);
                } else if (key == "delay_ms") {
                    delayMs = std::stoi(val);
                } else if (key == "thread_count") {
                    threadCount = std::stoi(val);
                } else if (key == "timeout_sec") {
                    timeoutSec = std::stoi(val);
                } else if (key == "output_folder") {
                    outputFolder = val;
                }
            } catch (...) {
                // Ignore parse errors, fallback to default value
            }
        }
        return true;
    }
};

} // namespace GameSimulator
