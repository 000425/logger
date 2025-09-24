#pragma once

#include <memory>
#include <mutex>
#include <cstdarg>
#include <cassert>

#include "ThreadPool.hpp"
#include "LogFlush.hpp"
#include "AsyncWorker.hpp"
#include "AsyncBuffer.hpp"
#include "Level.hpp"
#include "Message.hpp"
#include "backlog/CliBackupLog.hpp"



extern ThreadPool* tp;

namespace mylog
{
    class AsyncLogger
    {
    public:
        using ptr = std::shared_ptr<AsyncLogger>;

        AsyncLogger(const std::string& logger_name, std::vector<LogFlush::ptr>& flushs, AsyncType type)
            :logger_name_(logger_name),//初始化日志器的名字
            flushs_(flushs.begin(), flushs.end()),// 在此处我们使用迭代器范围构造，以实现更优的性能和更好的灵活性
            asyncworker(std::make_shared<AsyncWorker>(std::bind(&AsyncLogger::RealFlush, this, std::placeholders::_1), type)) {
            std::cout << "[AsyncLogger ctor] this=" << this
                << " name=" << logger_name_
                << " flushs.size=" << flushs_.size()
                << std::endl;
            for (auto& f : flushs_) {
                std::cout << "   flush ptr=" << f.get() << " type=" << typeid(*f).name() << std::endl;
            }
        }//启动异步工作器

        virtual ~AsyncLogger() {};
        std::string Name() const
        {
            return logger_name_;
        }
        //其中的format参数是一个格式化字符串，例如：format = "User: %s, Age: %d";
        void Debug(const std::string& file, size_t line, const std::string format, ...)
        {
            // 获取可变参数列表中的格式
            va_list va;
            va_start(va, format); // 初始化va，指向最后一个参数format后的第一个位置
            char* ret;  // 存储格式化后的字符串
            int r = vasprintf(&ret, format.c_str(), va); // 动态格式化字符串，自动分配足够的内存来存储结果字符串，避免了缓冲区溢出的风险
            if (r == -1)
                perror("vasprintf failed : ");
            va_end(va); // 结束可变参数的遍历，释放va

            serialize(LogLevel::value::DEBUG, file, line, ret); //生成格式化日志信息并写入文件

            free(ret);  // 因为vasprintf函数是动态分配的内存去存储，所以需要我们人为去回收
            ret = nullptr;
        }

        void Info(const std::string& file, size_t line, const std::string format, ...)
        {
            va_list va;
            va_start(va, format);
            char* ret;
            int r = vasprintf(&ret, format.c_str(), va);
            if (r == -1)
                perror("vasprintf failed: ");
            va_end(va);

            serialize(LogLevel::value::INFO, file, line, ret);

            free(ret);
            ret = nullptr;
        }

        void Warn(const std::string& file, size_t line, const std::string format, ...)
        {
            va_list va;
            va_start(va, format);
            char* ret;
            int r = vasprintf(&ret, format.c_str(), va);
            if (r == -1)
                perror("vamsprintf failed: ");
            va_end(va);

            serialize(LogLevel::value::WARN, file, line, ret);

            free(ret);
            ret == nullptr;
        }

        void Error(const std::string& file, size_t line, const std::string format, ...)
        {
            va_list va;
            va_start(va, format);
            char* ret;
            int r = vasprintf(&ret, format.c_str(), va);
            if (r == -1)
                perror("vaspritf failed: ");
            va_end(va);

            serialize(LogLevel::value::ERROR, file, line, ret);

            free(ret);
            ret == nullptr;
        }

        void Fatal(const std::string& file, size_t line, std::string format, ...)
        {
            va_list va;
            va_start(va, format);
            char* ret;
            int r = vasprintf(&ret, format.c_str(), va);
            if (r == -1)
                perror("vasprintf failed: ");
            va_end(va);

            serialize(LogLevel::value::FATAL, file, line, ret);

            free(ret);
            ret == nullptr;
        }


    protected:
        // 在这个函数将日志消息组织起来，并写入文件中
        void serialize(LogLevel::value level, const std::string& file, size_t line, char* ret)
        {
            // LogMessage类的构造函数中，最后一个消息体是string类型的，这里传入的是char*类型的ret，不知道是专门设计，有一定的作用，还是疏忽了但不影响
            LogMessage msg(level, file, line, logger_name_, ret);
            std::string data = msg.format();
            if (level == LogLevel::value::FATAL || level == LogLevel::value::ERROR)
            {
                try
                {
                    // enqueue这个函数接受一个可调用对象和这个可调用对象的参数\
                    start_backup这个函数的参数就是一个string类型的\
                    enqueue内部就是用锁机制，互斥地访问任务队列，向其中添加一个任务，这个任务是无参的，被我们用packaged_task封装成了\
                    一个异步任务，并与std::future绑定。使用bind函数把enqueue参数中的可调用对象和它的参数绑定，变成一个无参的可调用\
                    对象，使用std::result_of推断了可调用对象的返回值类型return_type。enqueue的返回值就是一个return_type类型的future
                    auto ret = tp->enqueue(start_backup, data); // 提交任务到线程池
                    ret.get();       // 阻塞当前线程，等待任务完成
                }
                // 在enqueue函数中，如果线程池停止了（stop=true），就会抛出一个runtime_error异常
                catch (const std::runtime_error& e)
                {
                    cout << __FILE__ << __LINE__ << "thread pool closed" << std::endl;
                }
            }
            // 获取到string类型的日志信息后就可以输出到异步缓冲区了，异步工作器后续会对其进行刷盘
            Flush(data.c_str(), data.size());
        }

        void Flush(const char* data, size_t len)
        {
            std::cout << "[AsyncLogger::Flush] this=" << this
                << " calling asyncworker->Push()" << std::endl;
            asyncworker->Push(data, len); // Push函数加的有锁，本身就是线程安全的，这里不加锁
        }

        void RealFlush(Buffer& buffer)
        {
            cout << "4.AsyncLogger的第157行，ReadlFlush被调用了" << endl;
            // 由异步线程进行实际写文件
            if (flushs_.empty())
                return;
            for (auto& e : flushs_)
            {
                // e是FLush系列的类，即控制把日志输出到哪的类\
                这是FLush系列类中都重载的一个函数:\
                void Flush(const char* data, size_t len)
                e->Flush(buffer.Begin(), buffer.ReadableSize());
            }
        }


        std::mutex mtx_;
        std::string logger_name_;
        // 这里不能用LogFlush这个类的实例作为vector容器的元素类型，因为LogFlush是一个抽象基类，不能够实例化
        std::vector<LogFlush::ptr> flushs_;
        mylog::AsyncWorker::ptr asyncworker;
    };


    class LoggerBuilder
    {
    public:
        using ptr = std::shared_ptr<LoggerBuilder>;
        void BuildLoggerName(const std::string& name)
        {
            logger_name_ = name;
        }
        void BuildLoggerType(AsyncType type)
        {
            async_type_ = type;
        }

        template <typename FlushType, typename... Args>
        void BuilderLoggerFlush(Args&&... args)
        {
            flushs_.emplace_back(LogFlushFactory::CreateLog<FlushType>(std::forward<Args>(args)...));
        }
        AsyncLogger::ptr Build()
        {
            assert(logger_name_.empty() == false); //必须有日志器名称

            // 如果写日志的方式没有指定，那么采用默认的标准输出
            if (flushs_.empty())
                flushs_.emplace_back(std::make_shared<StdoutFlush>());

            return std::make_shared<AsyncLogger>(logger_name_, flushs_, async_type_);
        }

    protected:
        std::string logger_name_ = "async_logger"; // 日志器名称
        std::vector<mylog::LogFlush::ptr> flushs_; // 写日志方式
        AsyncType async_type_ = AsyncType::ASYNC_SAFE;// 用于控制缓冲区是否增长
    };
}