#pragma once

namespace mylog  //这个命名空间又是干嘛的
{
    class LogLevel
    {
    public:
        // 限定作用域的枚举
        enum class value
        {
            DEBUG,
            INFO,
            WARN,
            ERROR,
            FATAL
        };

        static const char* ToString(value level)
        {
            switch (level)
            {
            case value::DEBUG:return "DEBUG";
            case value::INFO:return "INFO";
            case value::WARN:return "WARN";
            case value::ERROR:return "ERROR";
            case value::FATAL:return "FATAL";
            default:return "UNKONW";
            }
        }
    };
}