#include "server/chatserver.h"
#include <functional>
#include <nlohmann/json.hpp>
#include <iostream>
#include "server/chatservice.h"
#include "muduo/base/Logging.h"
using namespace std;
using json = nlohmann::json;

ChatServer::ChatServer(EventLoop *loop, const InetAddress &listenAddr, const string nameArg)
    : _server(loop, listenAddr, nameArg), _loop(loop)
{
    _server.setConnectionCallback([this](const TcpConnectionPtr &conn)
                                  { onConnection(conn); });

    _server.setMessageCallback([this](const TcpConnectionPtr &conn, Buffer *buffer, Timestamp time)
                               { onMessage(conn, buffer, time); });
    _server.setThreadNum(10);
}

void ChatServer::start()
{
    _server.start();
}

void ChatServer::onConnection(const TcpConnectionPtr &conn)
{
    if (!conn->connected())
    {
        ChatService::instance()->clientCloseExpection(conn);
        conn->shutdown();
    }
}

void ChatServer::onMessage(const TcpConnectionPtr &conn, Buffer *buffer, Timestamp time)
{
    string buf = buffer->retrieveAllAsString();

    try
    {
        // 1. 全程包裹在 try 里，防御所有 JSON 相关的异常
        json js = json::parse(buf);

        // 2. 检查关键字段是否存在
        if (!js.contains("msgid"))
        {
            LOG_ERROR << "JSON 数据缺少 msgid 字段: " << buf;
            return;
        }

        int msgid = js["msgid"].get<int>();
        auto msgHandler = ChatService::instance()->getHandler(msgid);

        // 3. 执行业务
        msgHandler(conn, js, time);
    }
    catch (const std::exception &e)
    {
        // 捕获所有异常：解析错误、字段缺失、类型错误等
        LOG_ERROR << "消息处理异常: " << e.what() << " 原始数据: " << buf;

        // 逻辑修正：如果出错了，主动断开连接，不让客户端傻等
        conn->shutdown();
    }
}
