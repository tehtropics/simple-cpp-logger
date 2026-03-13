#pragma once
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <format>
#include <iostream>
#include <thread>
#include <functional>
#include <unordered_map>
#include <queue>

#if __cplusplus < 202002L
    #error "logger requires C++20 or later"
#endif

#ifdef NDEBUG                                   // disable logging to console on release
    constexpr bool console_log = false;
#else                                           // enable logging to console in debug
    constexpr bool console_log = true;
#endif

#ifndef LOG_TIME                                // default local time, define to std::chrono::system_clock::now() to use UTC
    #define LOG_TIME std::chrono::zoned_time{std::chrono::current_zone(), std::chrono::system_clock::now()}
#endif

#ifndef LOG_PATH                                // define custom log path, default is same directory as executable
    #define LOG_PATH std::filesystem::read_symlink("/proc/self/exe").parent_path().string() // works on linux
#endif

#ifndef LOG_MODE                                // define LOG_MODE using ofstream::open modes
    #define LOG_MODE std::ofstream::trunc
#endif

// log function levels
enum class Level { INFO, WARN, ERROR };

class Logger {
public:
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    static Logger& get_instance() {
        static Logger instance;
        return instance;
    }
    void log(std::string level, std::string msg, const char* file, int line, std::thread::id thread_id, const char* func);
private:
    Logger();
    ~Logger() {
        logger_alive = false;
        cv.notify_one();
        bg.join();
    }
    std::unordered_map<std::thread::id, std::string> threads;
    std::mutex thread_map_mutex;
    std::ofstream log_file;
    std::mutex log_file_mutex;
    const std::string timestamp() const;

    std::queue<std::string> queue;
    std::mutex queue_mutex;
    std::atomic<bool> logger_alive = true;
    void background_thread();
    std::condition_variable cv;

    std::thread bg;
};

inline std::string get_level(Level level) {    // converting enum
    switch (level) {
        case Level::INFO:
            return "[INFO]";
        case Level::ERROR:
            return "[ERROR]";
        case Level::WARN:
            return "[WARN]";
        default:
            throw std::runtime_error("Unknown log level used (" + std::to_string(__LINE__) + ")");
    }
}

inline void Logger::background_thread() {
    while (logger_alive) {
        std::string msg = "";
        {
            std::unique_lock<std::mutex> lock(queue_mutex);
            cv.wait(lock, [this] { return !queue.empty() || !logger_alive; });
            if (!queue.empty()) {
                msg = queue.front();
                queue.pop();
            }
        }
        if (!msg.empty())
            log_file << msg;
    }

    while (!queue.empty()) {
        log_file << queue.front();
        queue.pop();
    }
    log_file.flush();
}

inline Logger::Logger() {
    try {
        auto now = LOG_TIME;
        std::string timestamp = std::format("{:%Y-%m-%d_%H-%M}", now);  // Year-Month-Day_Hour_Minute

        std::string filename = std::format("{}_{}", std::filesystem::read_symlink("/proc/self/exe").filename().string(), timestamp);
        std::string log_path = LOG_PATH;
        std::string full_path = std::format("{}/{}.log", log_path, filename);

        log_file.open(full_path, std::ofstream::out | LOG_MODE);
        bg = std::thread(&Logger::background_thread, this);
    } catch (const std::runtime_error& e) {
        std::cerr << "Caught: " << e.what() << std::endl;
    }
}

inline const std::string Logger::timestamp() const {
    auto now = LOG_TIME;

    return std::format("{:%Y-%m-%d %H:%M}", now);
}

inline void Logger::log(std::string level, std::string msg, const char* file, int line, std::thread::id thread_id, const char* func) {
    std::string temp_id = "";
    {
        std::lock_guard<std::mutex> lock(thread_map_mutex);
        if (threads.find(thread_id) == threads.end()) {
            threads[thread_id] = func;
        }
        temp_id = threads[thread_id];
    }
    //size_t new_id = std::hash<std::thread::id>{}(thread_id);
    std::string out = std::format("{} {}: {} - thread ID: {}({}:{})\n", level, timestamp(), msg, temp_id, file, line);

    if (console_log)
        std::cout << out;

    std::lock_guard<std::mutex> lock(queue_mutex);
    queue.push(out);
    cv.notify_one();
}

#define LOG_INFO(msg) Logger::get_instance().log(get_level(Level::INFO) ,msg, __FILE__, __LINE__, std::this_thread::get_id(), __func__)
#define LOG_WARN(msg) Logger::get_instance().log(get_level(Level::WARN) ,msg, __FILE__, __LINE__, std::this_thread::get_id(), __func__)
#define LOG_ERROR(msg) Logger::get_instance().log(get_level(Level::ERROR) ,msg, __FILE__, __LINE__, std::this_thread::get_id(), __func__)
