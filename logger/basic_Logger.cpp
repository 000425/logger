#include <iostream>
#include <string>
#include <ctime>
#include <fstream>
#include <memory>

// 日志枚举类型
enum class LogLevel  // 这是限定作用域的枚举类型
{
    DEBUG,
    INFO,
    WARN,
    ERROR,
    FATAL
};

// 日志格式化器
class formater
{
public:
    std::string format(LogLevel level, const std::string& message)
    {
        // time_t是C++中表示时间的类型（通常是long或者int64，存储自1970-01-01 00:00:00 UTC 以来的秒数）
        // time()函数用来获取当前系统时间（UTC）时间戳，返回一个time_t类型的值
        std::time_t now = std::time(nullptr);
        // std::ctime()函数会将一个time_t的值转化为我们能看懂的时间字符串，例如2025年7月27日15:06:03（举个例子啊，不一定是这种形式）
        std::string time_str = std::ctime(&now);

        time_str.pop_back();

        std::string level_str;

        switch (level)
        {
        case LogLevel::DEBUG:level_str = "DEBUG";break;
        case LogLevel::INFO:level_str = "INFO";break;
        case LogLevel::WARN:level_str = "WARN";break;
        case LogLevel::ERROR:level_str = "ERROR";break;
        case LogLevel::FATAL:level_str = "FATAL";break;
        }
        return "[" + time_str + "] [" + level_str + "]" + message;
    }
};


// 日志输出器
// 这是一个抽象类，有纯虚函数，不能创建实例
class Flush
{
public:
    virtual void flush(const std::string& formatted_log) = 0;
    virtual ~Flush() = default;
};

// 控制台输出器
class ConsoleFlush :public Flush
{
public:
    // override可以不写，也能正常覆盖基类定义的虚函数，但是还是强烈建议加上，因为如果我们一不小心写错了函数签名，如果不加override就会变成隐藏而非覆盖，但如果加上override就会报错提醒我们
    void flush(const std::string& formatted_log) override
    {
        std::cout << formatted_log << std::endl;
    }
};

// 文件输出器
class FileFlush :public Flush
{
public:
    // std::ofstream（输出文件流）有好几种构造函数
    /*
    1.默认构造（无参数）
        创建一个未关联任何文件的ofstream对象，后续要使用open()打开
        std::ofstream file;  // 无参数，未关联文件
        file.open("test.txt");  // 后续手动打开


    2.一个参数
        直接传递文件名，通过文件名初始化并自动打开文件（隐式调用open()）
        std::ofstream file("test.txt");  // 1个参数：文件名
        默认的打开模式是：​​std::ios::out | std::ios::trunc


    3.两个参数
        指定文件名和文件打开模式（如追加、二进制等）
        std::ofstream file("test.txt", std::ios::out | std::ios::app);  // 2个参数
        std::ios::out| 写入（默认，可省略）
        std::ios::app| 追加到文件尾
        std::ios::binary| 二进制模式
        std::ios::trunc| 清空文件（默认行为）
    */

    FileFlush(const std::string& filename) :file_(filename, std::ios::app) {}

    void flush(const std::string& formatted_log) override
    {
        if (file_.is_open())
        {
            file_ << formatted_log << std::endl;
        }
    }

    ~FileFlush()
    {
        if (file_.is_open())
        {
            file_.close();
        }
    }

private:
    std::ofstream file_;
};


// 日志记录器
class Logger
{
public:
    Logger(LogLevel level) :level_(level), format_(std::unique_ptr<formater>()),
        file_Flush_(std::make_unique<FileFlush>("app.log")), console_Flush_(std::make_unique<ConsoleFlush>()) {
    }

    void Log(LogLevel level, const std::string& message)
    {
        if (level >= level_)
        {
            std::string formatted_log = format_->format(level, message);
            file_Flush_->flush(formatted_log);
            console_Flush_->flush(formatted_log);
        }
    }

    void debug(const std::string& message)
    {
        Log(LogLevel::DEBUG, message);
    }

    void info(const std::string& message)
    {
        Log(LogLevel::INFO, message);
    }

    void warn(const std::string& message)
    {
        Log(LogLevel::WARN, message);
    }

    void error(const std::string& message)
    {
        Log(LogLevel::ERROR, message);
    }

    void fatal(const std::string& message)
    {
        Log(LogLevel::FATAL, message);
    }

private:
    LogLevel level_;
    std::unique_ptr<formater> format_;
    std::unique_ptr<Flush> file_Flush_;
    std::unique_ptr<Flush> console_Flush_;

};


int main()
{
    Logger log(LogLevel::ERROR);
    log.debug("This is a debug message");
    log.info("This is a info message");
    log.warn("This is a warn message");
    log.error("This is a error message");
    log.fatal("This is a fatal message");
    return 0;
}