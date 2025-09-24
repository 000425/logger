#pragma once
#include <memory>
#include <thread>
#include <ctime>

#include "Level.hpp"
#include "Util.hpp"

namespace mylog
{
    struct LogMessage
    {
        using ptr = std::shared_ptr<LogMessage>;

        LogMessage() = default;
        LogMessage(LogLevel::value level, std::string file, size_t line,
            std::string name, std::string payload) :
            line_(line),
            ctime_(Util::Date::Now()),
            file_name_(file),
            name_(name),
            payload_(payload),
            tid_(std::this_thread::get_id()),
            level_(level){}

        std::string format()
        {
            time_t now = time(nullptr);
            std::string nowtime = ctime(&now);
            std::string level_str = LogLevel::ToString(level_);
            return "[" + nowtime + "] [" + level_str + "] [" + name_ + "] [" + file_name_ + ":" + std::to_string(line_) + "]\t" + payload_ + "\n";
        }

        size_t line_;               // 行号
        time_t ctime_;              // 时间
        std::string file_name_;     // 文件名
        std::string name_;          // 日志器名
        std::string payload_;       // 信息体
        std::thread::id tid_;       // 线程id
        LogLevel::value level_;     // 等级
    };
}