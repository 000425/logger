#pragma once

#include <sys/stat.h>
#include <jsoncpp/json/json.h>

#include <ctime>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

using std::cout;
using std::endl;


namespace mylog
{
    namespace Util
    {
        class Date
        {
        public:
            /*
                static成员函数的主要特点：可以直接通过类名调用，不需要创建类实例
                所有的类实例共享同一个静态函数
                我觉得这里将这个成员函数设计成static的作用是明确表示这些函数与类相关，
                但不依赖于具体实例
            */
            static time_t Now()
            {
                return time(nullptr);
            }
        };

        class File
        {
        public:
            static bool Exists(const std::string& filename)
            {
                // 这是一个预定义的结构体类型，在<sys/stat.h>中定义，这里面定义了文件状态信息
                struct stat st;
                // stat()这个函数有两个参数，第一个参数是文件路径，第二个参数是指向struct stat的指针
                // 这个函数的作用就是把第一个参数的文件信息存储到第二个参数的结构体中
                // 如果stat()执行成功就会返回0
                return (0 == stat(filename.c_str(), &st));
            }

            static std::string Path(const std::string& filename)
            {
                if (filename.empty())
                {
                    return "";
                }
                // 写成 "/\\"是为了兼容不同平台的文件分隔符，linux是 '/',windows是 '\'
                int pos = filename.find_last_of("/\\");
                if (pos != std::string::npos)
                {
                    return filename.substr(0, pos + 1);
                }
                return "";
            }

            static void CreateDirectory(const std::string& pathname)
            {
                if (pathname.empty())
                {
                    // perror函数会先打印参数中的字符串，然后输出对应的标准错误描述
                    perror("文件所给路径为空：");
                }
                // 路径不存在再创建路径
                if (!Exists(pathname))
                {
                    size_t pos, index = 0;
                    size_t size = pathname.size();
                    //mkdir只能创建单级目录，父目录必须存在
                    while (index < size)
                    {
                        pos = pathname.find_first_of("/\\", index);
                        if (pos == std::string::npos)
                        {
                            mkdir(pathname.c_str(), 0755);
                            return;
                        }

                        if (pos == index)
                        {
                            index = pos + 1;
                            continue;
                        }

                        std::string sub = pathname.substr(0, pos);
                        if (sub == "." || sub == "..")
                        {
                            index = pos + 1;
                            continue;
                        }
                        if (Exists(sub))
                        {
                            index = pos + 1;
                            continue;
                        }
                        mkdir(sub.c_str(), 0755);
                        index = pos + 1;
                    }
                }
            }

            int64_t FileSize(const std::string filename)
            {
                struct stat st;
                auto ret = stat(filename.c_str(), &st);
                if (ret == -1)
                {
                    perror("Get file size filed");
                }
                return st.st_size;
            }

            bool GetContent(std::string* content, std::string filename)
            {
                std::ifstream ifs;
                ifs.open(filename.c_str(), std::ios::binary);
                if (ifs.is_open() == false)
                {
                    std::cout << "file open error" << std::endl;
                    return false;
                }
                // 先将文件指针移动到文件的开头
                ifs.seekg(0, std::ios::beg);
                size_t len = FileSize(filename);
                // 提前调整字符串的容量，避免后续再动态扩容，提升性能
                content->resize(len);
                ifs.read(&(*content)[0], len);
                if (!ifs.good())
                {
                    cout << __FILE__ << __LINE__ << "---" << "read failed" << endl;
                    ifs.close();
                    return false;
                }
                ifs.close();
                return true;
            }
        };


        class JsonUtil
        {
        public:
            // Json::Value是JsonCpp库中最核心的一个类，用于动态存储和操作Json数据，类似于一个万能容器\
            可以表示Json中所有的数据类型（对象、数组、字符串、数字等）
            static bool Serialize(const Json::Value& val, std::string* str)
            {
                Json::StreamWriterBuilder swb; // 这是JsonCpp库中用于自定义Json序列化输出格式的配置类
                // Json::StreamWrite是一个抽象基类，用于将一个Json::Value对象序列化为JSON格式的字符串
                // 或输出流,它通常不直接使用，而是通过它的子类Json::StreamWriterBuilder的实例来操作
                // newStreamWriter()返回 StreamWriter*裸指针，而非直接返回对象
                std::unique_ptr<Json::StreamWriter> usw(swb.newStreamWriter());
                std::stringstream ss;
                // write()是Json::StreamWrite的纯虚函数，将结构化数据(Json::Value)转换为JSON字符串
                if (usw->write(val, &ss) != 0)
                {
                    cout << "serialize error" << endl;
                    return false;
                }
                *str = ss.str();
                return true;
            }

            static bool UnSerialize(const std::string& str, Json::Value* val)
            {
                Json::CharReaderBuilder crb;
                std::unique_ptr<Json::CharReader> ucr(crb.newCharReader());
                std::string err;
                if (ucr->parse(str.c_str(), str.c_str() + str.size(), val, &err) == false)
                {
                    cout << __FILE__ << __LINE__ << "parse error" << err << endl;
                    return false;
                }
                return true;
            }
        };


        struct JsonData
        {
            static JsonData* GetJsonData()
            {
                static JsonData* json_data = new JsonData();
                return json_data;
            }
        private:
            JsonData()
            {
                std::string content;
                mylog::Util::File file;
                if (file.GetContent(&content, "../asynclogger/config.conf") == false)
                {
                    cout << __FILE__ << __LINE__ << "open config.conf failed" << endl;
                    perror(nullptr);
                }
                Json::Value root;
                mylog::Util::JsonUtil::UnSerialize(content, &root);
                buffer_size = root["buffer_size"].asInt64();
                threshold = root["threshold"].asInt64();
                linear_growth = root["linear_growth"].asInt64();
                flush_log = root["flush_log"].asInt64();
                backup_addr = root["backup_addr"].asString();
                backup_port = root["backup_port"].asInt64();
                thread_count = root["thread_count"].asInt64();
            }
        public:
            size_t buffer_size;     // 缓冲区基础容量
            size_t threshold;       // 超过这个数就扩容
            size_t linear_growth;   // 每次扩容多大
            size_t flush_log;       // 控制日志同步到磁盘的时机，默认为0,1调用fflush，2调用fsync
            // fflush是将缓冲区中的数据立即写入目标，而fsync是将文件数据从内核缓存写入磁盘
            std::string backup_addr;// 备份服务器的ip
            uint16_t backup_port;   // 备份服务器的端口
            size_t thread_count;    // 线程池的初始线程数量
        };
    }
}