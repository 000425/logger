// 远程备份debug等级以上的日志信息-----发送端

#include <iostream>
#include <string>
#include <sys/socket.h>
#include "../Util.hpp"
#include <cstring>
#include <arpa/inet.h>
#include <unistd.h>

extern mylog::Util::JsonData* g_conf_data;
void start_backup(const std::string& message)
{
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == 0)
    {
        // perror(nullptr)和 strerror(errno)的输出内容相同，但前者直接打印到 stderr，后者返回字符串。
        std::cout << __FILE__ << __LINE__ << "socket error : " << strerror(errno) << std::endl;
        perror(nullptr);
    }
    struct sockaddr_in server;
    memset(&server, 0, sizeof(server));
    server.sin_family = AF_INET;
    server.sin_port = htons(g_conf_data->backup_port);
    inet_aton(g_conf_data->backup_addr.c_str(), &(server.sin_addr));

    int cnt = 5;
    while(-1 == connect(sock, (struct sockaddr*)&server, sizeof(server)))
    {
        std::cout << "正在尝试重连，重连次数还有：" << cnt-- << std::endl;
        if (cnt <= 0)
        {
            std::cout << __FILE__ << __LINE__ << "connect error: " << strerror(errno) << endl;
            close(sock);
            perror(nullptr);
            return;
        }
    }

    if (-1 == write(sock, message.c_str(), message.size()))
    {
        std::cout << __FILE__ << __LINE__ << "send to server error : " << strerror(errno) << endl;
        perror(nullptr);
    }
    close(sock);
}