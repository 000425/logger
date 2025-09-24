#include <unordered_map>
#include <memory>
#include <mutex>


#include "AsyncLogger.hpp"

namespace mylog
{
    class LoggerManager
    {
    public:
        // 这段代码实现了一个单例模式
        static LoggerManager& GetInstance()
        {
            static LoggerManager eton;
            return eton;
        }

        bool LoggerExist(const std::string& name)
        {
            // std::unique_lock是一个模板类，属于mutex头文件。用于管理互斥锁的所有权
            std::unique_lock<std::mutex> lock(mtx_);
            if (loggers_.find(name) == loggers_.end())
            {
                return false;
            }
            return true;
        }

        void AddLogger(const AsyncLogger::ptr&& AsyncLogger)
        {
            if (LoggerExist(AsyncLogger->Name()))
                return;
            // 使用效果就是从这一行开始，直到lock对象析构，其他线程无法通过同一个mtx_获取锁，实现了一种临界区保护
            std::unique_lock<std::mutex> lock(mtx_);
            loggers_.insert(std::make_pair(AsyncLogger->Name(), AsyncLogger));
        }

        AsyncLogger::ptr GetLogger(const std::string& name)
        {
            std::unique_lock<std::mutex> lock(mtx_);
            auto it = loggers_.find(name);
            if (it == loggers_.end())
                return AsyncLogger::ptr();
            return it->second;
        }

        AsyncLogger::ptr DefaultLogger()
        {
            return default_logger_;
        }

    private:
        LoggerManager()
        {
            std::unique_ptr<LoggerBuilder> builder(new LoggerBuilder());
            builder->BuildLoggerName("default");
            default_logger_ = builder->Build();
            loggers_.insert(std::make_pair("default", default_logger_));
        }


        std::mutex mtx_;
        AsyncLogger::ptr default_logger_;                               // 默认的日志器
        std::unordered_map<std::string, AsyncLogger::ptr> loggers_;     // 存放日志器
    };
}