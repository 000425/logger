#pragma once
#include "DataManager.hpp"
#include <event.h>
#include <evhttp.h>
#include <event2/http.h>
#include "../asynclogger/Mylog.hpp"
#include "util.hpp"
#include "base64.h"
#include <fcntl.h>
#include <regex>


extern storage::DataManager* data_;
namespace storage
{
    class Service
    {
    private:
        uint16_t server_port_;
        std::string server_ip_;
        std::string download_prefix_;

    public:
        Service()
        {
#ifdef DEBUG_LOG
            mylog::GetLogger("asynclogger")->Debug("Service start(Construct)");
#endif
            server_port_ = Config::GetInstance()->GetServerPort();
            server_ip_ = Config::GetInstance()->GetServerIp();
            download_prefix_ = Config::GetInstance()->GetDownloadPrefix();
#ifdef DEBUG_LOG
            mylog::GetLogger("asynclogger")->Debug("Service end(Construct)");
#endif
        }

        bool RunModule()
        {
            // 初始化环境
            event_base* base = event_base_new();
            if (base == nullptr)
            {
                mylog::GetLogger("asynclogger")->Fatal("event_base_new err!");
                return false;
            }

            // 设置监听的端口和地址
            sockaddr_in sin;
            memset(&sin, 0, sizeof(sin));
            sin.sin_family = AF_INET;
            sin.sin_port = htons(server_port_);

            // 创建一个http实例
            evhttp* httpd = evhttp_new(base);
            // 绑定端口和ip
            if (evhttp_bind_socket(httpd, "0.0.0.0", server_port_) != 0)
            {
                mylog::GetLogger("asynclogger")->Fatal("evhttp_bind_socket failed!");
                return false;
            }
            // 设定回调函数
            // 这里指定的是通用回调，也是可以为单独的URI指定独家callback的
            evhttp_set_gencb(httpd, GenHandler, nullptr);
            if (base)
            {
#ifdef DEBUG_LOG
                mylog::GetLogger("asynclogger")->Debug("event_base_dispatch");
#endif
                if (-1 == event_base_dispatch(base))
                {
                    mylog::GetLogger("asynclogger")->Error("event_base_dispatch error");
                    return false;
                }
            }
            if (base)
                event_base_free(base);
            if (httpd)
                evhttp_free(httpd);
            return true;
        }
    private:
        static void GenHandler(struct evhttp_request* req, void* arg)
        {
            std::string path = evhttp_uri_get_path(evhttp_request_get_evhttp_uri(req));
            path = UriDecode(path);
            mylog::GetLogger("asynclogger")->Info("get req , uri: %s", path.c_str());

            // 根据请求中的内容来判断这是什么请求
            // 这是下载请求
            if (path.find("/download/") != std::string::npos)
            {
                Download(req, arg);
            }

            // 这是上传请求
            else if (path == "/upload")
            {
                Upload(req, arg);
            }

            // 这是显示已存储的文件，返回一个html页面给浏览器
            else if (path == "/")
            {
                ListShow(req, arg);
            }

            else
            {
                evhttp_send_reply(req, HTTP_NOTFOUND, "Not Found", nullptr);
            }
        }

        static void Upload(struct evhttp_request* req, void* arg)
        {
            mylog::GetLogger("asynclogger")->Info("Upload start");
            struct evbuffer* buf = evhttp_request_get_input_buffer(req);
            if (buf == nullptr)
            {
                mylog::GetLogger("asynclogger")->Info("evhttp_request_get_input_buffer is empty");
                return;
            }

            size_t len = evbuffer_get_length(buf); // 获取请求体的长度
            mylog::GetLogger("asynclogger")->Info("evbuffer_get_length is %u", len);
            if (0 == len)
            {
                evhttp_send_reply(req, HTTP_BADREQUEST, "file empty", nullptr);
                mylog::GetLogger("asynclogger")->Info("request body is empty");
                return;
            }
            std::string content(len, 0);
            if (-1 == evbuffer_copyout(buf, (void*)content.c_str(), len))
            {
                mylog::GetLogger("asynclogger")->Error("evbuffer_copyout error");
                // HTTP_INTERNAL是对HTTP Internal Server Error”（HTTP 内部服务器错误）的简称
                evhttp_send_reply(req, HTTP_INTERNAL, nullptr, nullptr);
                return;
            }

            // 已经把请求体存储在content中了，接下来通过请求头获取文件名
            std::string filename = evhttp_find_header(req->input_headers, "FileName");
            // 解码文件名
            filename = base64_decode(filename);

            // 接下来获取存储类型，从用户自定义的请求头字段StorageType中获取
            std::string storage_type = evhttp_find_header(req->input_headers, "StorageType");

            // 组织一下文件最终要保存在哪里
            std::string storage_path;
            if (storage_type == "low")
            {
                storage_path = Config::GetInstance()->GetlowStorageDir();
            }
            else if (storage_type == "deep")
            {
                storage_path = Config::GetInstance()->GetDeepStorageDir();
            }
            else
            {
                mylog::GetLogger("asynclogger")->Info("evhttp_send_reoly: HTTP_BADREQUEST");
                evhttp_send_reply(req, HTTP_BADREQUEST, nullptr, nullptr);
                return;
            }

            // 如果不存在就创建low或者deep目录
            FileUtil dirCreate(storage_path);
            dirCreate.CreateDirectory();

            // 目录创建好之后，再加上我们的文件名就是我们上面注释中说到的组织好的文件实际存储路径了
            storage_path += filename;
            // %s 格式控制符明确要求 对应参数必须是 const char* 类型（C 风格字符串，即以 \0 结尾的字符数组）\
            所以最后要调用string字符串的c_str()函数转成c风格字符串
#ifdef DEBUG_LOG
            mylog::GetLogger("asynclogger")->Debug("storage_path: %s", storage_path.c_str());
#endif
            // 接下来就要上传了，如果路径中是low就直接写入，如果是deep的话就压缩写入
            FileUtil f(storage_path);
            if (storage_path.find("low_storage") != std::string::npos)
            {
                if (f.SetContent(content.c_str(), content.size()) == false)
                {
                    mylog::GetLogger("asynclogger")->Error("low_storage fail, evhttp_send_reply: HTTP_INTERNAL");
                    evhttp_send_reply(req, HTTP_INTERNAL, "server error", nullptr);
                    return;
                }
                else
                {
                    mylog::GetLogger("asynclogger")->Info("low_storage success");
                }
            }
            else  //这就证明是深度存储了，所以需要压缩存储
            {
                if (f.Compress(content, Config::GetInstance()->GetStorageFormat()) == false)
                {
                    mylog::GetLogger("asynclogger")->Error("deep_storage fail,evhttp_send_reply: HTTP_INTERNAL");
                    evhttp_send_reply(req, HTTP_INTERNAL, "server error", nullptr);
                    return;
                }
                else
                {
                    mylog::GetLogger("asynclogger")->Info("deep_storage success");
                }
            }

            // 现在不管是深度存储还是浅存储，我们都已经把文件写在指定的存储路径中了\
            接下来需要为存入服务器的文件建立一个它的文件档案，加入到我们的文件档案馆中
            StorageInfo info;
            info.NewStorageInfo(storage_path);  // 建立一个文件档案
            data_->Insert(info);  // 把建立好的文件档案放在我们的文件档案馆中统一管理（文件档案馆就是table_)

            evhttp_send_reply(req, HTTP_OK, "Success", nullptr);
            mylog::GetLogger("asynclogger")->Info("upload finish success");
        }

        // echttp_request是HTTP请求/响应的抽象\
        evhttp_request封装了一个 HTTP 请求（客户端发送）或响应（服务器返回）的所有信息，包括：\
        请求方法（GET/POST 等）\
        URL 路径和查询参数\
        请求头（Headers）\
        请求体（Body）\
        响应状态码（如 200、404）\
        回调函数（用于异步处理）
        static void Download(struct evhttp_request* req, void* arg)
        {
            // 1.从req中获取客户端请求的资源的路径
            std::string resource_path = evhttp_uri_get_path(evhttp_request_get_evhttp_uri(req));
            resource_path = UriDecode(resource_path);
            // 2.根据资源路径获取StorageInfo结构体
            StorageInfo* info;
            data_->GetOneByURL(resource_path, info);
            mylog::GetLogger("asynclogger")->Info("request resource_path: %s", resource_path.c_str());

            std::string download_path;
            // 3.如果文件是经过压缩的，就解压到一个新的文件中供用户下载
            if (info->storage_path_.find(Config::GetInstance()->GetlowStorageDir()) == std::string::npos)
            {
                FileUtil f(info->storage_path_);
                download_path = Config::GetInstance()->GetlowStorageDir() + std::string(
                    info->storage_path_.begin() + info->storage_path_.find_last_of('/') + 1, info->storage_path_.end());
                FileUtil dirCreate(Config::GetInstance()->GetlowStorageDir());
                dirCreate.CreateDirectory();
                f.UnCompress(download_path);  //将文件解压到low_storage下
            }
            mylog::GetLogger("asynclogger")->Info("request download_path: %s", download_path.c_str());
            FileUtil f(download_path);
            if (f.Exist() == false && info->storage_path_.find("deep_storage") != std::string::npos)
            {
                // 如果是压缩文件，并且解压失败，证明是服务端的问题
                mylog::GetLogger("asynclogger")->Info("evhttp_sebd_reply: 500 - UnCompress failed");
                evhttp_send_reply(req, HTTP_INTERNAL, nullptr, nullptr);
            }
            else if (f.Exist() == false && info->storage_path_.find("low_storage") != std::string::npos)
            {
                // 如果是普通文件，且文件不存在，就是客户端的问题
                mylog::GetLogger("asynclogger")->Info("evhttp_send_reply: 400 - bad request, file not exists");
                evhttp_send_reply(req, HTTP_BADREQUEST, "file not exists", nullptr);
            }

            // 4.确认文件是否需要断点续传
            bool retrans = false;
            std::string old_etag;
            auto if_range = evhttp_find_header(req->input_headers, "If-Range");
            if (NULL != if_range)
            {
                old_etag = if_range;
                // 有If-Range字段且这个字段的值与请求文件的最新etag一致则符合断点续传
                if (old_etag == GetETag(*info))
                {
                    retrans = true;
                    mylog::GetLogger("asynclogger")->Info("%s need breakpoint continues transmission", download_path.c_str());
                }
            }

            // 5.读取文件数据
            if (f.Exist() == false)
            {
                mylog::GetLogger("asynclogger")->Info("%s not exists", download_path.c_str());
                download_path += "not exists";
                evhttp_send_reply(req, 404, download_path.c_str(), nullptr);
                return;
            }
            evbuffer* outbuf = evhttp_request_get_output_buffer(req);
            int fd = open(download_path.c_str(), O_RDONLY);
            if (fd == -1)
            {
                mylog::GetLogger("asynclogger")->Error("open file error:%s -- %s", download_path.c_str(), strerror(errno));
                evhttp_send_reply(req, HTTP_INTERNAL, strerror(errno), nullptr);
                return;
            }
            if (-1 == evbuffer_add_file(outbuf, fd, 0, f.FileSize()))
            {
                mylog::GetLogger("asynclogger")->Error("evbuffer_add_file: %d -- %s -- %s", fd, download_path.c_str(), strerror(errno));
            }

            // 6.设置响应的头部字段： Etag, Accept-Ranges:bytes
            evhttp_add_header(req->output_headers, "Accept-Ranges", "bytes");
            evhttp_add_header(req->output_headers, "Etag", GetETag(*info).c_str());
            evhttp_add_header(req->output_headers, "Content-Type", "application/octet-stream");
            if (retrans == false)
            {
                evhttp_send_reply(req, HTTP_OK, "Success", nullptr);
                mylog::GetLogger("asynclogger")->Info("evhttp_send_reply:HTTP_OK");
            }
            else
            {
                evhttp_send_reply(req, 206, "breakpoint continous transmission", nullptr);
                mylog::GetLogger("asynclogger")->Info("evhttp_send_reply: 206");
            }
            if (download_path != info->storage_path_)
                remove(download_path.c_str()); // 删除因为深度存储临时复制的文件，减少冗余
        }


        static std::string TimeToStr(time_t t)
        {
            std::string tmp = std::ctime(&t);
            return tmp;
        }

        // 文件大小格式化函数
        static std::string formatSize(uint64_t bytes)
        {
            const char* units[] = { "B", "KB", "MB", "GB" };
            int units_index = 0;
            double size = bytes;
            while (size >= 1024 && units_index <= 2)
            {
                size /= 1024;
                units_index++;
            }
            std::stringstream ss;
            ss << std::fixed << std::setprecision(2) << size << " " << units[units_index];
            return ss.str();
        }

        static std::string GetEtag(const StorageInfo& info)
        {
            // 自定义etag ： filename-fsize-mtime
            FileUtil f(info.storage_path_);
            std::string etag = f.filename();
            etag += "-";
            etag += std::to_string(info.fsize_);
            etag += "-";
            etag += std::to_string(info.mtime_);
            return etag;
        }


        static std::string generateModernFileList(const std::vector<StorageInfo>& files)
        {
            std::stringstream ss;
            ss << "<div class='file-list'><h3>已上传文件</h3>";

            for (const auto& file : files)
            {
                std::string filename = FileUtil(file.storage_path_).filename();

                // 从路径中解析存储类型（示例逻辑，需根据实际路径规则调整）
                std::string storage_type = "low";
                if (file.storage_path_.find("deep") != std::string::npos)
                {
                    storage_type = "deep";
                }

                ss << "<div class='file-item'>"
                    << "<div class='file-info'>"
                    << "<span>📄" << filename << "</span>"
                    << "<span class='file-type'>"
                    << (storage_type == "deep" ? "深度存储" : "普通存储")
                    << "</span>"
                    << "<span>" << formatSize(file.fsize_) << "</span>"
                    << "<span>" << TimeToStr(file.mtime_) << "</span>"
                    << "</div>"
                    << "<button onclick=\"window.location='" << file.url_ << "'\">⬇️ 下载</button>"
                    << "</div>";
            }

            ss << "</div>";
            return ss.str();
        }


        static void ListShow(struct evhttp_request* req, void* arg)
        {
            mylog::GetLogger("asynclogger")->Info("ListShow()");
            // 1. 获取所有的文件存储信息
            std::vector<StorageInfo> arry;
            data_->GetAll(&arry);

            // 读取模板文件
            std::ifstream templateFile("index.html");
            std::string templateContent(
                (std::istreambuf_iterator<char>(templateFile)),
                std::istreambuf_iterator<char>());

            // 替换html文件中的占位符
            //替换文件列表进html
            templateContent = std::regex_replace(templateContent,
                std::regex("\\{\\{FILE_LIST\\}\\}"),
                generateModernFileList(arry));
            //替换服务器地址进hrml
            templateContent = std::regex_replace(templateContent,
                std::regex("\\{\\{BACKEND_URL\\}\\}"),
                "http://" + storage::Config::GetInstance()->GetServerIp() + ":" + std::to_string(storage::Config::GetInstance()->GetServerPort()));
            // 获取请求的输出evbuffer
            struct evbuffer* buf = evhttp_request_get_output_buffer(req);
            auto response_body = templateContent;
            // 把前面的html数据给到evbuffer，然后设置响应头部字段，最后返回给浏览器
            evbuffer_add(buf, (const void*)response_body.c_str(), response_body.size());
            evhttp_add_header(req->output_headers, "Content-Type", "text/html;charset=utf-8");
            evhttp_send_reply(req, HTTP_OK, NULL, NULL);
            mylog::GetLogger("asynclogger")->Info("ListShow() finish");
        }
        static std::string GetETag(const StorageInfo& info)
        {
            // 自定义etag :  filename-fsize-mtime
            FileUtil fu(info.storage_path_);
            std::string etag = fu.filename();
            etag += "-";
            etag += std::to_string(info.fsize_);
            etag += "-";
            etag += std::to_string(info.mtime_);
            return etag;
        }

    };
}