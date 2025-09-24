#pragma once
#include "config.hpp"
#include <unordered_map>
#include <pthread.h>
#include <string>



namespace storage
{
    typedef struct StorageInfo
    {
        time_t mtime_;
        time_t atime_;
        size_t fsize_;
        std::string storage_path_;
        std::string url_;  // URL就是用户下载文件时，请求的那个路径

        bool NewStorageInfo(const std::string& storage_path)
        {
            mylog::GetLogger("asynclogger")->Info("NewStorageInfo start");
            FileUtil f(storage_path);
            if (!f.Exist())
            {
                mylog::GetLogger("asynclogger")->Info("file not exists");
                return false;
            }
            mtime_ = f.LastModifyTime();
            atime_ = f.LastAccessTime();
            fsize_ = f.FileSize();
            storage_path_ = storage_path;

            // 我把url设置为一个自定义的前缀加上文件名\
            这个自定义的前缀是在storage.conf文件中提前写好的，只需要去获取便可
            storage::Config* config = storage::Config::GetInstance();
            url_ = config->GetDownloadPrefix() + f.filename();
            mylog::GetLogger("asynclogger")->Info("download_url:%s,mtime_:%s,atime_:%s,fsize:%d", url_.c_str(), ctime(&mtime_), ctime(&atime_), fsize_);
            mylog::GetLogger("asynclogger")->Info("NewStorageInfo end");
            return true;
        }
    }StorageInfo;



    class DataManager
    {
    private:
        std::string storage_file_;
        pthread_rwlock_t rwlock_;
        std::unordered_map<std::string, StorageInfo> table_;
        bool need_persist_;

    public:
        DataManager()
        {
            mylog::GetLogger("asynclogger")->Error("DataManager construst start");
            storage_file_ = storage::Config::GetInstance()->GetStorageInfoFile();
            pthread_rwlock_init(&rwlock_, NULL);
            need_persist_ = false;
            InitLoad();
            need_persist_ = true;
            mylog::GetLogger("asynclogger")->Error("DataManger construct end");
        }
        ~DataManager()
        {
            pthread_rwlock_destroy(&rwlock_);
        }

        bool InitLoad()
        {
            mylog::GetLogger("asynclogger")->Error("Init dataManager");
            storage::FileUtil f(storage_file_);
            if (!f.Exist())
            {
                mylog::GetLogger("asynclogger")->Info("there is no storage file info need to load");
                return true;
            }

            std::string body;
            if (!f.GetContent(&body))
            {
                return false;
            }
            Json::Value val;
            storage::JsonUtil::UnSerialize(body, &val);

            for (int i = 0;i < val.size();i++)
            {
                StorageInfo info;
                info.fsize_ = val[i]["fsize_"].asInt();
                info.atime_ = val[i]["atime_"].asInt();
                info.mtime_ = val[i]["mtime_"].asInt();
                info.storage_path_ = val[i]["storage_path_"].asString();
                info.url_ = val[i]["url_"].asString();
                Insert(info);
            }
            return true;
        }

        bool Storage()
        {
            mylog::GetLogger("asynclogger")->Info("message storage start");
            std::vector<StorageInfo> arr;
            if (!GetAll(&arr))
            {
                mylog::GetLogger("asynclogger")->Warn("GetAll fail,can't get StorageInfo");
                return false;
            }
            Json::Value val;
            for (auto e : arr)
            {
                Json::Value item;
                item["mtime_"] = (Json::Int64)e.mtime_;
                item["atime_"] = (Json::Int64)e.atime_;
                item["fsize_"] = (Json::Int64)e.fsize_;
                item["url_"] = e.url_.c_str();
                item["storage_path_"] = e.storage_path_.c_str();
                val.append(item);
            }

            //序列化
            std::string body;
            storage::JsonUtil::Serialize(val, &body);
            mylog::GetLogger("asynclogger")->Info("new message for storageInfo:%s", body.c_str()); //打印序列化后的信息

            FileUtil f(storage_file_);
            if (f.SetContent(body.c_str(), body.size()) == false)
            {
                mylog::GetLogger("asynclogger")->Error("SetContent for storageInfo Error");
            }
            mylog::GetLogger("asynclogger")->Info("message storage end");
            return true;
        }

        bool Insert(const StorageInfo& info)
        {
            mylog::GetLogger("asynclogger")->Info("data_message Insert start");
            pthread_rwlock_wrlock(&rwlock_);
            table_[info.url_] = info;
            pthread_rwlock_unlock(&rwlock_);
            if (need_persist_ == true && Storage() == false)
            {
                mylog::GetLogger("asynclogger")->Error("data_message Insert:Storage Error");
                return false;
            }
            mylog::GetLogger("asynclogger")->Info(("data_message Insert end"));
            return true;
        }

        bool Update(const StorageInfo& info)
        {
            mylog::GetLogger("asynclogger")->Info("data_message Update start");
            pthread_rwlock_wrlock(&rwlock_);
            table_[info.url_] = info;
            pthread_rwlock_unlock(&rwlock_);
            if (Storage() == false)
            {
                mylog::GetLogger("asynclogger")->Error("data_message Update error");
                return false;
            }
            mylog::GetLogger("asynclogger")->Info("data_message end");
            return true;
        }

        bool GetOneByURL(const std::string& key, StorageInfo* info)
        {
            pthread_rwlock_rdlock(&rwlock_);
            if (table_.find(key) == table_.end())
            {
                pthread_rwlock_unlock(&rwlock_);
                return false;
            }
            *info = table_[key];
            pthread_rwlock_unlock(&rwlock_);
            return true;
        }

        bool GetOneByStoragePath(const std::string& path, StorageInfo* info)
        {
            pthread_rwlock_rdlock(&rwlock_);
            std::vector<StorageInfo> arr;
            if (!GetAll(&arr))
            {
                mylog::GetLogger("asynclogger")->Error("GetOneByStoragePath GetAll failed");
                return false;
            }
            for (auto e : arr)
            {
                if (e.storage_path_ == path)
                {
                    *info = e;
                    mylog::GetLogger("asynclogger")->Info("GetOneByStoragePath end");
                    pthread_rwlock_unlock(&rwlock_);
                    return true;
                }
            }
            mylog::GetLogger("asynclogger")->Error("Not found the path in table_");
            pthread_rwlock_unlock(&rwlock_);
            return false;
        }

        bool GetAll(std::vector<StorageInfo>* arry)
        {
            pthread_rwlock_rdlock(&rwlock_);
            for (auto e : table_)
                arry->emplace_back(e.second);
            pthread_rwlock_unlock(&rwlock_);
            return true;
        }
    };
}