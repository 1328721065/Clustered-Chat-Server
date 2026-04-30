#ifndef CHATSERVICE_H
#define CHATSERVICE_H

#include <unordered_map>
#include <functional>
#include <muduo/net/TcpConnection.h>
#include <nlohmann/json.hpp>
#include <server/model/usermodel.h>
#include <mutex>
#include "server/model/offlinemessagemodel.h"
#include "server/model/friendmodel.h"
#include "server/model/groupmodel.h"
#include "server/redis/redis.h"
using namespace muduo;
using namespace muduo::net;
using namespace std;
using json = nlohmann::json;

using MsgHandler = std::function<void(const TcpConnectionPtr &conn, json &js, Timestamp time)>;

class ChatService
{
public:
    // 获取单例对象的接口
    static ChatService *instance();
    // 登录
    void login(const TcpConnectionPtr &conn, json &js, Timestamp time);
    // 注册
    void reg(const TcpConnectionPtr &conn, json &js, Timestamp time);
    // 一对一聊天
    void oneChat(const TcpConnectionPtr &conn, json &js, Timestamp time);
    // 添加好友
    void addFriend(const TcpConnectionPtr &conn, json &js, Timestamp time);
    // 处理异常关闭
    void clientCloseExpection(const TcpConnectionPtr &conn);

    void createGroup(const TcpConnectionPtr &conn, json &js, Timestamp time);

    void addGroup(const TcpConnectionPtr &conn, json &js, Timestamp time);

    void groupChat(const TcpConnectionPtr &conn, json &js, Timestamp time);

    void logout(const TcpConnectionPtr &conn, json &js, Timestamp time);

    void reset();

    void handleRedisSubcribeMessage(int userid, string msg);
    MsgHandler getHandler(int msgid);

private:
    ChatService(); // 构造函数私有化
    unordered_map<int, MsgHandler> msgHandlerMap;
    unordered_map<int, TcpConnectionPtr> userConnMap;

    OfflineMsgModel offlineMsgModel;
    FriendModel friendModel;
    mutex connMutex;
    UserModel userModel;
    GroupModel groupModel;

    Redis redis;
};

#endif