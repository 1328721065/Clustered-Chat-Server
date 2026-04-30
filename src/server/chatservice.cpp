#include "server/chatservice.h"
#include "server/public.h"
#include <muduo/base/Logging.h>
#include "server/model/group.h"
using namespace std;

ChatService *ChatService::instance()
{
    static ChatService service; // 保证静态局部变量线程安全
    return &service;
}

void ChatService::login(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int id = js["id"];
    string pwd = js["password"];

    json response;
    response["msgid"] = LOGIN_MSG_ACK;

    User user = userModel.query(id);
    if (user.getPwd() == pwd && user.getId() == id)
    {
        if (user.getState() == "online")
        {
            response["errno"] = 2;
            response["errmsg"] = "This account is already logged in. Please do not log in again.";
        }
        else
        {
            {
                lock_guard<mutex> lock(connMutex);
                userConnMap.insert({id, conn});
            }
            redis.subscribe(id);

            user.setState("online");
            userModel.updateState(user);

            response["errno"] = 0;
            response["id"] = user.getId();
            response["name"] = user.getName();

            vector<string> vec = offlineMsgModel.query(id);
            if (!vec.empty())
            {
                response["offlinemsg"] = vec;
                offlineMsgModel.remove(id);
            }

            vector<User> userVec = friendModel.query(id);
            if (!userVec.empty())
            {
                vector<string> vec2;
                for (User &user : userVec)
                {
                    json js;
                    js["id"] = user.getId();
                    js["name"] = user.getName();
                    js["state"] = user.getState();
                    vec2.push_back(js.dump());
                }
                response["friends"] = vec2;
            }

            vector<Group> groupUserVec = groupModel.queryGroup(id);
            if (!groupUserVec.empty())
            {
                // 构造群组信息的 JSON 数组
                vector<string> groupV;
                for (Group &group : groupUserVec)
                {
                    json grpjs;
                    grpjs["id"] = group.getId();
                    grpjs["groupname"] = group.getName();
                    grpjs["groupdesc"] = group.getDesc();
                    vector<string> userV;
                    for (GroupUser &user : group.getUsers())
                    {
                        json js;
                        js["id"] = user.getId();
                        js["name"] = user.getName();
                        js["state"] = user.getState();
                        js["role"] = user.getRole();
                        userV.push_back(js.dump());
                    }

                    grpjs["users"] = userV;
                    groupV.push_back(grpjs.dump());
                }
                response["groups"] = groupV;
            }
        }
    }
    else
    {
        response["errno"] = 1;
        response["errmsg"] = "Incorrect username or password";
    }
    conn->send(response.dump());
}

void ChatService::reg(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    string name = js["name"];
    string pwd = js["password"];

    User user;
    user.setName(name);
    user.setPwd(pwd);

    user.setState("offline");

    // 执行注册，这里不需要加锁！
    bool ok = userModel.insert(user);

    json response;
    response["msgid"] = REG_MSG_ACK;
    if (ok)
    {
        response["errno"] = 0;
        response["id"] = user.getId();
        LOG_INFO << "注册成功,ID: " << user.getId();
    }
    else
    {
        response["errno"] = 1;
        response["errmsg"] = "注册失败，用户名可能已存在";
    }

    conn->send(response.dump());
    LOG_INFO << "回执已通过网络发出，内容: " << response.dump();
}

void ChatService::oneChat(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int toid = js["toid"].get<int>();
    {
        lock_guard<mutex> lock(connMutex);
        auto it = userConnMap.find(toid);
        if (it != userConnMap.end()) // 接收方在线
        {
            it->second->send(js.dump());
            return;
        }
    }

    User user = userModel.query(toid);
    if (user.getState() == "online")
    {
        redis.publish(toid, js.dump());
    }
    else
    {
        offlineMsgModel.insert(toid, js.dump());
        LOG_INFO << "User:" << toid << "Offline; message has been saved offline";
    }
}

void ChatService::addFriend(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int friendid = js["friendid"].get<int>();

    friendModel.insert(userid, friendid);
}

void ChatService::reset()
{
    userModel.resetState();
}

void ChatService::handleRedisSubcribeMessage(int userid, string msg)
{
    lock_guard<mutex> lock(connMutex);
    auto it = userConnMap.find(userid);
    if (it != userConnMap.end())
    {
        it->second->send(msg);
        return;
    }

    offlineMsgModel.insert(userid, msg);
}

MsgHandler ChatService::getHandler(int msgid)
{
    auto it = msgHandlerMap.find(msgid);
    if (it == msgHandlerMap.end())
    {
        return [=](const TcpConnectionPtr &conn, json &js, Timestamp time)
        {
            LOG_ERROR << "msgid:" << msgid << "can not find handler";
        };
    }
    else
    {
        return msgHandlerMap[msgid];
    }
}

void ChatService::clientCloseExpection(const TcpConnectionPtr &conn)
{
    User user;
    {
        lock_guard<mutex> lock(connMutex);
        for (auto it = userConnMap.begin(); it != userConnMap.end(); it++)
        {
            if (conn == it->second)
            {
                user.setId(it->first);
                userConnMap.erase(it);
                break;
            }
        }
    }

    redis.unsubscibe(user.getId());

    if (user.getId() != -1)
    {
        user.setState("offline");
        userModel.updateState(user);
    }
}

void ChatService::createGroup(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    string name = js["groupname"];
    string desc = js["groupdesc"];

    Group group(-1, name, desc);
    if (groupModel.createGroup(group))
    {
        groupModel.addGroup(userid, group.getId(), "creator");
    }
}

void ChatService::addGroup(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int groupid = js["groupid"].get<int>();
    groupModel.addGroup(userid, groupid, "normal");
}

void ChatService::groupChat(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int userid = js["id"].get<int>();
    int groupid = js["groupid"].get<int>();

    // 1. 获取群组所有成员的 ID 列表
    vector<int> useridVec = groupModel.queryGroupUsers(userid, groupid);
    lock_guard<mutex> lock(connMutex);
    for (int id : useridVec)
    {
        auto it = userConnMap.find(id);
        if (it != userConnMap.end())
        {
            it->second->send(js.dump());
            LOG_INFO << "群消息转发给在线用户: " << id;
        }
        else
        {
            User user = userModel.query(id);
            if (user.getState() == "online")
            {
                redis.publish(id, js.dump());
            }
            else
            {
                offlineMsgModel.insert(id, js.dump());
                LOG_INFO << "群消息转为离线存储，给用户: " << id;
            }
        }
    }
}

void ChatService::logout(const TcpConnectionPtr &conn, json &js, Timestamp time)
{
    int id = js["id"].get<int>();

    {
        lock_guard<mutex> lock(connMutex);
        userConnMap.erase(id); // 从在线 Map 删除
    }

    redis.unsubscibe(id);

    // 更新状态
    User user(id, "", "", "offline");
    userModel.updateState(user);
}

ChatService::ChatService()
{
    msgHandlerMap[LOGIN_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        login(conn, js, time);
    };
    msgHandlerMap[REG_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        reg(conn, js, time);
    };
    msgHandlerMap[ONE_CHAT_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        oneChat(conn, js, time);
    };
    msgHandlerMap[ADD_FRIEND_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        addFriend(conn, js, time);
    };
    msgHandlerMap[CREATE_GROUP_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        createGroup(conn, js, time);
    };
    msgHandlerMap[ADD_GROUP_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        addGroup(conn, js, time);
    };
    msgHandlerMap[GROUP_CHAT_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        groupChat(conn, js, time);
    };
    msgHandlerMap[LOGOUT_MSG] = [this](const TcpConnectionPtr &conn, json &js, Timestamp time)
    {
        logout(conn, js, time);
    };

    if (redis.connect())
    {
        redis.init_notify_handler([this](int id, string msg)
                                  { this->handleRedisSubcribeMessage(id, msg); });
    }
}
