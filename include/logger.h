#ifndef LOGGER_H
#define LOGGER_H

#include <fstream>
#include <string>
#include <sstream>
#include <ctime>
#include <iomanip>
#include <chrono>
using namespace std;

class Logger {
private:
    std::ofstream logFile;
    std::string logFilename;
    
public:
    Logger(const std::string& filename);
    ~Logger();
    
    std::string getTimestamp();
    void log(const std::string& message);
    void logError(const std::string& message);
    void logArbitrage(const std::string& message);
};

#endif
