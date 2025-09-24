#pragma once
#include <memory>
#include <unistd.h>
#include "Util.hpp"

// 这个JsonData是单例模式啊，单例模式下虽然不可以创建这个实例，但是可以声明这种类型的指针对吧
// 那这个实例什么时候创建的，我咋没看见调用GetJsonData函数被调用过呢
extern mylog::Util::JsonData* g_conf_data;
namespace mylog
{
    class LogFlush
    {
    public:
        using ptr = std::shared_ptr<LogFlush>;
        // 不同的写文件方式对Flush的实现方式也不同，因此这里写成了纯虚函数，LogFlush也相应地成为了抽象基类
        virtual void Flush(const char* data, size_t len) = 0;
        virtual ~LogFlush() {};
    };

    class StdoutFlush :public LogFlush
    {
    public:
        using ptr = std::shared_ptr<StdoutFlush>;
        void Flush(const char* data, size_t len) override
        {
            cout.write(data, len);

        }
    };

    class FileFlush :public LogFlush
    {
    public:
        using ptr = std::shared_ptr<FileFlush>;
        FileFlush(const std::string& filename) :filename_(filename)
        {
            // 创建所给的目录
            mylog::Util::File::CreateDirectory(filename_);
            // fopen是自带一个缓冲区的标准IO函数，不同于open（系统函数）
            // fopen返回的是一个FILE*类型
            fs_ = fopen(filename_.c_str(), "ab");
            if (fs_ == nullptr)
            {
                std::cout << __FILE__ << __LINE__ << "open log file failed" << endl;
                perror(nullptr);
            }
        }
        void Flush(const char* data, size_t len) override
        {
            fwrite(data, 1, len, fs_);
            // ferror(stream)可以检查流错误
            if (ferror(fs_))
            {
                std::cout << __FILE__ << __LINE__ << "Write log file failed" << endl;
                perror(nullptr);
            }

            if (g_conf_data->flush_log == 1)
            {
                // fflush是强制刷新缓冲区的函数，将缓冲区中的数据立即写入内核缓冲区，而不是等缓冲区满或程序正常结束时才自动刷新
                // 返回值是0代表成功，EOF表示刷新失败
                if (fflush(fs_) == EOF)
                {
                    cout << __FILE__ << __LINE__ << "flush file failed" << endl;
                    perror(nullptr);
                }
            }
            else if (g_conf_data->flush_log == 2)
            {
                fflush(fs_);
                // fsync的参数是文件描述符，所以fileno的作用就是将FILE结构体指针转换为文件描述符
                fsync(fileno(fs_));
            }
        }
    private:
        std::string filename_;
        FILE* fs_ = nullptr;
    };

    class RollFileFlush :public LogFlush
    {
    public:
        using ptr = std::shared_ptr<RollFileFlush>;
        RollFileFlush(const std::string& filename, size_t max_size)
            :max_size_(max_size), basename_(filename)
        {
            Util::File::CreateDirectory(Util::File::Path(filename));
        }
        void Flush(const char* data, size_t len) override
        {
            std::cout << "LogFlush文件RollFileFlush类的Flush被调用了" << endl;
            // 确认文件大小满足滚动需求
            InitLogFile();
            // 向文件中写入内容
            fwrite(data, 1, len, fs_);
            if (ferror(fs_))
            {
                cout << __FILE__ << __LINE__ << "write log file failed" << endl;
                perror(nullptr);
            }
            cur_size_ += len;
            if (g_conf_data->flush_log == 1)
            {
                if (fflush(fs_) == EOF)
                {
                    cout << __FILE__ << __LINE__ << "fflush file failed" << endl;
                    perror(nullptr);
                }
            }
            else if (g_conf_data->flush_log == 2)
            {
                fflush(fs_);
                fsync(fileno(fs_));
            }
        }


    private:
        // 检查当前日志文件是否需要重新创建(文件指针为空或文件大小超过限制)
        // 如果需要，关闭旧文件，创建新文件
        // 初始化新文件的大小计数器
        void InitLogFile()
        {
            if (fs_ == nullptr || cur_size_ >= max_size_)
            {
                if (fs_ != nullptr)
                {
                    fclose(fs_);
                    fs_ = nullptr;
                }
                std::string filename = CreateFilename();
                fs_ = fopen(filename.c_str(), "ab");
                if (fs_ == nullptr)
                {
                    cout << __FILE__ << __LINE__ << "open file failed" << endl;
                    perror(nullptr);
                }
                cur_size_ = 0;
            }
        }

        // 构建滚动日志文件的名称
        std::string CreateFilename()
        {

            time_t time = Util::Date::Now();
            // struct tm是一个用来表示日期和时间的结构体，通常用于存储从时间戳转换而来的本地时间
            struct tm t;
            // localtime_r是localtime的线程安全版本，用于将time_t类型的时间戳转换为本地时间的struct tm结构体
            // 第一个参数是指向time_t时间戳的指针
            // 第二个参数是用户分配的struct tm结构体的指针
            localtime_r(&time, &t);
            std::string filename = basename_;
            filename += std::to_string(t.tm_year + 1900);
            filename += std::to_string(t.tm_mon + 1);
            filename += std::to_string(t.tm_mday);
            filename += std::to_string(t.tm_hour);
            filename += std::to_string(t.tm_min);
            filename += std::to_string(t.tm_sec) + '-' + std::to_string(cnt_++) + ".log";
            return filename;
        }

        size_t cnt_ = 1;
        size_t cur_size_ = 0;
        size_t max_size_;
        std::string basename_;
        FILE* fs_ = nullptr;
    };

    class LogFlushFactory
    {
    public:
        using ptr = std::shared_ptr<LogFlushFactory>;
        template <typename FlushType, typename... Args>
        // Args是模板参数包
        // Args..是模板参数包的扩展，Args&&..相当于把扩展出来的所有成分都加上一个右值引用&&
        static std::shared_ptr<LogFlush> CreateLog(Args&&... args)
        {
            return std::make_shared<FlushType>(std::forward<Args>(args)...);
        }
    };
}