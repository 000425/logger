#pragma once
#include "util.hpp"
#include <memory>
#include <mutex>
#include "../asynclogger/Mylog.hpp"

namespace storage
{
    const char* Config_File = "Storage.conf";
    class Config
    {
    private:
        int server_port_;
        std::string server_ip_;
        std::string download_prefix_; // URI路径前缀
        std::string deep_storage_dir_;
        std::string low_storage_dir_;
        std::string storage_info_;
        int bundle_format_; // 深度存储的文件后缀，由选择的压缩格式决定

        static std::mutex _mutex;
        static Config* _instance;

        Config()
        {
            if (ReadConfig() == false)
            {
                mylog::GetLogger("asynclogger")->Fatal("ReadConfig failed");
                return;
            }
            mylog::GetLogger("asynclogger")->Info("ReadConfig complicated");
        }

    public:
        bool ReadConfig()
        {
            mylog::GetLogger("asynclogger")->Info("ReadConfig start");

            storage::FileUtil f(Config_File);
            std::string content;
            if (!f.GetContent(&content))
            {
                return false;
            }
            Json::Value val;
            storage::JsonUtil::UnSerialize(content, &val);

            // val是Json::Value类相关的，提取出来的val["server_port"]还是JsonValue类型的，所以要加asInt()
            server_port_ = val["server_port"].asInt();
            server_ip_ = val["server_ip"].asString();
            download_prefix_ = val["download_profix"].asString();
            storage_info_ = val["storage_info"].asString();
            deep_storage_dir_ = val["deep_storage_dir"].asString();
            low_storage_dir_ = val["low_storage_dir"].asString();
            bundle_format_ = val["bundle_format"].asInt();

            return true;
        }

        int GetServerPort()
        {
            return server_port_;
        }

        std::string GetServerIp()
        {
            return server_ip_;
        }

        std::string GetDownloadPrefix()
        {
            return download_prefix_;
        }

        std::string GetDeepStorageDir()
        {
            return deep_storage_dir_;
        }

        std::string GetlowStorageDir()
        {
            return low_storage_dir_;
        }

        std::string GetStorageInfoFile()
        {
            return storage_info_;
        }

        int GetStorageFormat()
        {
            return bundle_format_;
        }

    public:
        // 获取单例对象
        static Config* GetInstance()
        {
            if (_instance == nullptr)
            {
                _mutex.lock();
                if (_instance == nullptr)
                {
                    _instance = new Config();
                }
                _mutex.unlock();
            }
            return _instance;
        }
    };
    std::mutex Config::_mutex;
    Config* Config::_instance = nullptr;

}