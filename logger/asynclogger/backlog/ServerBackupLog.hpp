#pragma once
#include <iostream>
#include <functional>
#include <string>
#include <sys/socket.h>
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>



using std::cout;
using std::endl;
using func_t = std::function<void(const std::string&)>;
const int backlog = 32;

class TcpServer;

class ThreadData
{
public:
    ThreadData(int fd, const std::string& ip, const uint16_t& port, TcpServer* ts)
        :sock(fd), client_ip(ip), client_port(port), ts_(ts) {
    }

public:
    int sock;
    std::string client_ip;
    uint16_t client_port;
    TcpServer* ts_;
};

class TcpServer
{
public:
    TcpServer(uint16_t port, func_t func)
        :port_(port), func_(func) {
    }

    void init_service()
    {
        listen_sock_ = socket(AF_INET, SOCK_STREAM, 0);
        if (listen_sock_ == -1)
        {
            cout << __FILE__ << __LINE__ << "Create socket error" << strerror(errno) << endl;
        }
        struct sockaddr_in local;
        local.sin_family = AF_INET;
        local.sin_port = htons(port_);
        local.sin_addr.s_addr = htonl(INADDR_ANY);

        if (bind(listen_sock_, (struct sockaddr*)&local, sizeof(local)) < 0)
        {
            cout << __FILE__ << __LINE__ << "bind socket error" << strerror(errno) << endl;
        }

        if (listen(listen_sock_, backlog) < 0)
        {
            cout << __FILE__ << __LINE__ << "listen error" << strerror(errno) << endl;
        }
    }


    void start_service()
    {
        while (true)
        {
            struct sockaddr_in client_addr;
            socklen_t client_addrlen = sizeof(client_addr);
            int connfd = accept(listen_sock_, (struct sockaddr*)&client_addr, &client_addrlen);
            if (connfd < 0)
            {
                cout << __FILE__ << __LINE__ << "accept error" << strerror(errno) << endl;
                continue;
            }

            //获取client端的信息
            //inet_ntoa函数是将网络字节序整数型IP地址转换为点分十进制的字符串形式
            std::string client_ip = inet_ntoa(client_addr.sin_addr);
            uint16_t client_port = ntohs(client_addr.sin_port);

            //多个线程提供服务
            //传入线程数据类型来访问threadRoutine，因为该函数是static的，所以内部传入了data类型存了tcpserver类型
            pthread_t tid;
            ThreadData* td = new ThreadData(connfd, client_ip, client_port, this);
            pthread_create(&tid, nullptr, threadRoutine, td);
        }
    }

    void service(int sock, const std::string&& client_info)
    {
        char buf[1024];
        int ret = read(sock, buf, sizeof(buf));
        if (ret == -1)
        {
            cout << __FILE__ << __LINE__ << "read error" << strerror(errno) << endl;
            perror(NULL);
        }
        else if (ret > 0)
        {
            buf[ret] = 0;
            std::string tmp = buf;
            func_(client_info + tmp); // 进行回调
        }
    }

    static void* threadRoutine(void* args)
    {
        pthread_detach(pthread_self());
        ThreadData* td = static_cast<ThreadData*>(args);
        std::string client_info = td->client_ip + ":" + std::to_string(td->client_port);
        td->ts_->service(td->sock, move(client_info));
        close(td->sock);
        delete td;
        return nullptr;
    }

    ~TcpServer() = default;


private:
    int listen_sock_;
    uint16_t port_;
    func_t func_;
};