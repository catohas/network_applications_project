/*
 * VUT FIT (2025/2026) September
 * Author: Petr Hron (xhronpe00)
 * File: logger.hpp
 * Desc: Custom logger
*/

#pragma once

#include <iostream>
#include <chrono>
#include <iomanip>
#include <sstream>

#include <filesystem>
#include <string>

// Bad replacement for std::format which did not seem to work on merlin
template <typename... Args>
std::string simple_format(Args&&... args) {
    std::ostringstream oss;
    (oss << ... << args);
    return oss.str();
}

/*
inline std::string current_time()
{
    const auto now { std::chrono::system_clock::now() };
    const std::chrono::zoned_time local{ std::chrono::current_zone(), now };
    const auto secs { std::chrono::floor<std::chrono::seconds>(local.get_local_time()) };
    const auto ms { std::chrono::duration_cast<std::chrono::milliseconds>(local.get_local_time() - secs) };

    std::ostringstream oss{};
    oss << std::put_time(std::localtime(&std::chrono::system_clock::to_time_t(now)),
                         "%Y-%m-%d %H:%M:%S");

    oss << '.' << std::setw(3) << std::setfill('0') << ms.count();

    return oss.str();
    // return std::format("{:%Y-%m-%d %H:%M:%S}.{:03}", secs, ms.count());
}
*/

inline std::string current_time()
{
    using namespace std::chrono;

    const auto now{ system_clock::now() };
    const auto secs { floor<seconds>(now) };
    const auto ms{ duration_cast<milliseconds>(now - secs) };

    const auto t{ system_clock::to_time_t(now) };
    std::ostringstream oss;
    oss << std::put_time(std::localtime(&t), "%Y-%m-%d %H:%M:%S");
    oss << '.' << std::setw(3) << std::setfill('0') << ms.count();

    return oss.str();
}

inline void log_message(const std::string& level, const std::string& file, const int line, const std::string& func, const std::string& msg)
{
    //std::cout << std::format("[{}] [{}] [{}:{}:{}] {:<50}\n", current_time(), level, file, line, func, msg);
    std::cout
        << "[" << current_time() << "] "
        << "[" << level << "] "
        << "[" << file << ":" << line << ":" << func << "] "
        << std::left << std::setw(50) << msg
        << "\n";
}

#define DEBUG
#define FILENAME_WITHOUT_FULLPATH std::filesystem::path(__FILE__).filename().string()

#ifdef DEBUG
    #define LOG_INFO(msg)  log_message("INFO",  FILENAME_WITHOUT_FULLPATH, __LINE__, __func__, msg)
    #define LOG_WARN(msg)  log_message("WARN",  FILENAME_WITHOUT_FULLPATH, __LINE__, __func__, msg)
    #define LOG_ERROR(msg) log_message("ERROR", FILENAME_WITHOUT_FULLPATH, __LINE__, __func__, msg)
    #define LOG_DEBUG(msg) log_message("DEBUG", FILENAME_WITHOUT_FULLPATH, __LINE__, __func__, msg)
#else
    #define LOG_INFO(msg)    ((void)0)
    #define LOG_WARN(msg)    ((void)0)
    #define LOG_ERROR(msg)   ((void)0)
    #define LOG_DEBUG(msg)   ((void)0)
#endif
