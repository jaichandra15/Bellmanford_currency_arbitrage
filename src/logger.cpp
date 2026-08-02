#include "logger.h"
#include <iostream>
using namespace std;

Logger::Logger(const std::string& filename) : logFilename(filename) {
    logFile.open(filename, std::ios::app);
    if (!logFile.is_open()) {
        std::cerr << "Warning: Could not open log file: " << filename << std::endl;
    }
}

Logger::~Logger() {
    if (logFile.is_open()) {
        logFile.close();
    }
}

std::string Logger::getTimestamp() {
    auto now = std::chrono::system_clock::now();
    auto time_t = std::chrono::system_clock::to_time_t(now);
    std::stringstream ss;
    ss << std::put_time(std::localtime(&time_t), "%Y-%m-%d %H:%M:%S");
    return ss.str();
}

void Logger::log(const std::string& message) {
    std::string timestamped = "[" + getTimestamp() + "] " + message;
    
    // Output to console
    std::cout << timestamped << std::endl;
    
    // Output to log file
    if (logFile.is_open()) {
        logFile << timestamped << std::endl;
        logFile.flush(); // Ensure immediate writing
    }
}

void Logger::logError(const std::string& message) {
    std::string timestamped = "[" + getTimestamp() + "] ERROR: " + message;
    
    // Output to console
    std::cerr << timestamped << std::endl;
    
    // Output to log file
    if (logFile.is_open()) {
        logFile << timestamped << std::endl;
        logFile.flush();
    }
}

void Logger::logArbitrage(const std::string& message) {
    std::string timestamped = "[" + getTimestamp() + "] 🚨 ARBITRAGE: " + message;
    
    // Output to console
    std::cout << timestamped << std::endl;
    
    // Output to log file
    if (logFile.is_open()) {
        logFile << timestamped << std::endl;
        logFile.flush();
    }
}
