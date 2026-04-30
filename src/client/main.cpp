#include <iostream>
#include "server/public.h"
#include <nlohmann/json.hpp>
#include <thread>
#include <string>
#include <vector>
#include <chrono>
#include "server/model/user.h"
#include "server/model/group.h"
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "server/public.h"

using namespace std;
using json = nlohmann::json;
bool isAppRunning = true;

User g_currentUser;                   // 记录当前登录用户的用户信息
vector<User> g_currentUserFriendList; // 记录当前登录用户的好友列表
vector<Group> g_currentUserGroupList; // 记录当前登录用户的群组列表

void help(int fd = 0, string str = "");
void chat(int, string);
void addfriend(int, string);
void creategroup(int, string);
void addgroup(int, string);
void groupchat(int, string);
void logout(int, string);
void readTaskHandler(int clientfd);
void doRegister(int clientfd);
bool doLogin(int clientfd);
void mainChatMenu(int clientfd);
void showCurrentUserData();

unordered_map<string, string> commandMap = {
    {"help", "显示所有支持的命令，格式: help"},
    {"chat", "一对一聊天，格式: chat:friendid:message"},
    {"addfriend", "添加好友，格式: addfriend:friendid"},
    {"creategroup", "创建群组，格式: creategroup:groupname:groupdesc"},
    {"addgroup", "加入群组，格式: addgroup:groupid"},
    {"groupchat", "群聊，格式: groupchat:groupid:message"},
    {"logout", "注销登录，格式: logout"}};

unordered_map<string, function<void(int, string)>> commandHandlerMap = {
    {"help", help},
    {"chat", chat},
    {"addfriend", addfriend},
    {"creategroup", creategroup},
    {"addgroup", addgroup},
    {"groupchat", groupchat},
    {"logout", logout}};

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        cerr << "Incorrect usage! Example: ./ChatClient 127.0.0.1 6000" << endl;
        exit(-1);
    }
    // 解析命令行参数：IP 和 端口
    char *ip = argv[1];
    uint16_t port = atoi(argv[2]);

    // 1. 创建 socket
    int clientfd = socket(AF_INET, SOCK_STREAM, 0);
    if (clientfd == -1)
    {
        cerr << "socket Creation failed" << endl;
        exit(-1);
    }

    // 2. 配置服务器地址
    sockaddr_in server;
    memset(&server, 0, sizeof(sockaddr_in));
    server.sin_family = AF_INET;
    server.sin_port = htons(port);
    server.sin_addr.s_addr = inet_addr(ip);

    // 3. 连接服务器
    if (connect(clientfd, (sockaddr *)&server, sizeof(sockaddr_in)))
    {
        cerr << "Failed to connect to the server" << endl;
        close(clientfd);
        exit(-1);
    }

    // 4. 主线程逻辑：循环显示首页面（登录、注册、退出）
    while (isAppRunning)
    {
        cout << "========================" << endl;
        cout << "1. login" << endl;
        cout << "2. register" << endl;
        cout << "3. quit" << endl;
        cout << "========================" << endl;
        cout << "choice: ";

        int choice;
        cin >> choice;
        cin.get();

        switch (choice)
        {
        case 1: // 登录逻辑
            if (doLogin(clientfd))
            {
                // 登录成功，启动子线程接管接收工作
                std::thread readThread(readTaskHandler, clientfd);
                readThread.detach();
                showCurrentUserData();
                // 进入聊天主菜单
                mainChatMenu(clientfd);
            }
            break;
        case 2: // 注册逻辑
            doRegister(clientfd);
            break;
        case 3: // 退出
            isAppRunning = false;
            close(clientfd);
            exit(0);
        default:
            cerr << "Illegal import!" << endl;
            break;
        }
    }

    return 0;
}

void readTaskHandler(int clientfd)
{
    while (isAppRunning)
    {
        char buffer[1024] = {0};
        int len = recv(clientfd, buffer, 1024, 0);
        if (len == 0 || len == -1)
        {
            close(clientfd);
            isAppRunning = false;
            exit(-1);
        }
        try
        {
            // 收到服务器数据并打印
            json js = json::parse(buffer);
            int msgtype = js["msgid"].get<int>();
            if (ONE_CHAT_MSG == msgtype)
            {
                cout << js["time"].get<string>() << " [" << js["id"] << "]" << js["name"].get<string>()
                     << " said: " << js["msg"].get<string>() << endl;
            }
            else if (GROUP_CHAT_MSG == msgtype)
            {
                cout << "群消息[" << js["groupid"] << "]: " << js["time"].get<string>()
                     << " [" << js["id"] << "]" << js["name"].get<string>()
                     << " said: " << js["msg"].get<string>() << endl;
            }
        }
        catch (const std::exception &e)
        {
            continue;
        }
    }
}

void doRegister(int clientfd)
{
    string name, pwd;
    cout << "username: ";
    getline(cin, name);
    cout << "password: ";
    getline(cin, pwd);

    json js;
    js["msgid"] = REG_MSG;
    js["name"] = name;
    js["password"] = pwd;
    string request = js.dump();
    cout << "[DEBUG] 准备发送数据..." << endl;
    int send_len = send(clientfd, request.c_str(), strlen(request.c_str()), 0);
    if (send_len <= 0)
    {
        cerr << "send reg msg error:" << request << endl;
    }
    else
    {
        cout << "[DEBUG] 发送成功，正在阻塞等待服务器回执 (recv)..." << endl;
        char buffer[1024] = {0};
        int recv_len = recv(clientfd, buffer, 1024, 0);
        if (recv_len <= 0)
        {
            cerr << "recv reg response error" << endl;
        }
        else
        {
            cout << "[DEBUG] 成功收到回执，准备解析 JSON..." << endl;
            json responsejs = json::parse(buffer);
            if (responsejs["errno"].get<int>() != 0)
            {
                cerr << name << " is already exist, register error!" << endl;
            }
            else
            { // 成功
                cout << name << " register success, userid is " << responsejs["id"]
                     << ", do not forget it!" << endl;
            }
        }
    }
}

bool doLogin(int clientfd)
{
    g_currentUserFriendList.clear();
    g_currentUserGroupList.clear();
    int id = 0;
    string pwd;
    cout << "userid:";
    cin >> id;
    cin.get(); // 读走回车
    cout << "password:";
    getline(cin, pwd);

    json js;
    js["msgid"] = LOGIN_MSG;
    js["id"] = id;
    js["password"] = pwd;
    string request = js.dump();

    int send_len = send(clientfd, request.c_str(), strlen(request.c_str()), 0);
    if (send_len == -1)
    {
        cerr << "send login msg error:" << request << endl;
    }
    else
    {
        char buffer[10240] = {0};
        int recv_len = recv(clientfd, buffer, 10240, 0);
        if (recv_len == -1)
        {
            cerr << "send login msg error:" << request << endl;
        }
        else
        {

            json responsejs = json::parse(buffer);
            if ((responsejs["errno"].get<int>()) != 0)
            {
                cerr << responsejs["errmsg"] << endl;
                return false;
            }
            else
            {
                // 1. 保存当前用户的 ID 和 Name
                g_currentUser.setId(responsejs["id"].get<int>());
                g_currentUser.setName(responsejs["name"]);

                // 2. 解析记录好友列表
                if (responsejs.contains("friends"))
                {
                    vector<string> vec = responsejs["friends"];
                    for (string &str : vec)
                    {
                        json fjs = json::parse(str);
                        User user;
                        user.setId(fjs["id"].get<int>());
                        user.setName(fjs["name"]);
                        user.setState(fjs["state"]);
                        g_currentUserFriendList.push_back(user);
                    }
                }

                // 3. 解析记录群组列表
                if (responsejs.contains("groups"))
                {
                    vector<string> vecV = responsejs["groups"];
                    for (string &groupstr : vecV)
                    {
                        json grpjs = json::parse(groupstr);
                        Group group;
                        group.setId(grpjs["id"].get<int>());
                        group.setName(grpjs["groupname"]);
                        group.setDesc(grpjs["groupdesc"]);

                        vector<string> userV = grpjs["users"];
                        for (string &userstr : userV)
                        {
                            json ujs = json::parse(userstr);
                            GroupUser user;
                            user.setId(ujs["id"].get<int>());
                            user.setName(ujs["name"]);
                            user.setState(ujs["state"]);
                            user.setRole(ujs["role"]);
                            group.getUsers().push_back(user);
                        }
                        g_currentUserGroupList.push_back(group);
                    }
                }

                // 4. 显示离线消息
                if (responsejs.contains("offlinemsg"))
                {
                    vector<string> vec = responsejs["offlinemsg"];
                    for (string &str : vec)
                    {
                        json js = json::parse(str);
                        cout << "[Offline message]: " << js.dump() << endl;
                    }
                }
                return true;
            }
        }
    }
    return false;
}

void help(int, string)
{
    cout << "show command list >>> " << endl;
    for (auto &p : commandMap)
    {
        cout << p.first << " : " << p.second << endl;
    }
    cout << endl;
}

void chat(int clientfd, string str)
{
    int idx = str.find(":");
    if (idx == -1)
    {
        cerr << "chat command invalid!" << endl;
        return;
    }
    int friendid = stoi(str.substr(0, idx)); // 拿到 ID
    string message = str.substr(idx + 1);    // 拿到消息内容

    json js;
    js["msgid"] = ONE_CHAT_MSG;
    js["id"] = g_currentUser.getId();
    js["name"] = g_currentUser.getName();
    js["toid"] = friendid;
    js["msg"] = message;
    js["time"] = "";
    string resquest = js.dump();

    send(clientfd, resquest.c_str(), strlen(resquest.c_str()), 0);
}

void addfriend(int clientfd, string str)
{
    int friendid = stoi(str);

    json js;
    js["msgid"] = ADD_FRIEND_MSG;
    js["id"] = g_currentUser.getId();
    js["friendid"] = friendid;
    string request = js.dump();

    send(clientfd, request.c_str(), strlen(request.c_str()), 0);
}

void creategroup(int clientfd, string str)
{
    int idx = str.find(":");
    if (idx == -1)
    {
        cerr << "creategroup command invalid!" << endl;
        return;
    }
    string groupname = str.substr(0, idx);
    string groupdesc = str.substr(idx + 1);

    json js;
    js["msgid"] = CREATE_GROUP_MSG;
    js["id"] = g_currentUser.getId();
    js["groupname"] = groupname;
    js["groupdesc"] = groupdesc;
    string request = js.dump();

    send(clientfd, request.c_str(), strlen(request.c_str()), 0);
}

void addgroup(int clientfd, string str)
{
    int groupid = stoi(str);
    json js;
    js["msgid"] = ADD_GROUP_MSG;
    js["id"] = g_currentUser.getId();
    js["groupid"] = groupid;
    string request = js.dump();

    send(clientfd, request.c_str(), strlen(request.c_str()), 0);
}

void groupchat(int clientfd, string str)
{
    int idx = str.find(":");
    if (idx == -1)
    {
        cerr << "groupchat command invalid!" << endl;
        return;
    }

    int groupid = stoi(str.substr(0, idx));
    string message = str.substr(idx + 1);

    json js;
    js["msgid"] = GROUP_CHAT_MSG;
    js["id"] = g_currentUser.getId();
    js["name"] = g_currentUser.getName();
    js["groupid"] = groupid;
    js["msg"] = message;
    js["time"] = "";
    string request = js.dump();

    send(clientfd, request.c_str(), strlen(request.c_str()), 0);
}

void logout(int clientfd, string str)
{
    json js;
    js["msgid"] = LOGOUT_MSG;
    js["id"] = g_currentUser.getId();
    string request = js.dump();

    send(clientfd, request.c_str(), strlen(request.c_str()), 0);
}

void showCurrentUserData()
{
    cout << "======================登录成功======================" << endl;
    cout << "【当前用户】: " << g_currentUser.getId() << "  姓名: " << g_currentUser.getName() << endl;

    // 1. 显示好友列表
    cout << "----------------------我的好友----------------------" << endl;
    if (g_currentUserFriendList.empty())
    {
        cout << "暂无好友，快去添加吧！" << endl;
    }
    else
    {
        for (User &user : g_currentUserFriendList)
        {
            cout << "账号: " << user.getId() << "\t姓名: " << user.getName()
                 << "\t状态: [" << (user.getState() == "online" ? "在线" : "离线") << "]" << endl;
        }
    }

    // 2. 显示群组列表
    cout << "----------------------我的群组----------------------" << endl;
    if (g_currentUserGroupList.empty())
    {
        cout << "暂无加入的群组。" << endl;
    }
    else
    {
        for (Group &group : g_currentUserGroupList)
        {
            cout << "群ID: " << group.getId() << "\t名称: " << group.getName()
                 << "\t描述: " << group.getDesc() << endl;

            // 展示群成员
            cout << "  └─ 群成员: ";
            for (GroupUser &user : group.getUsers())
            {
                cout << user.getName() << "[" << user.getState() << "]  ";
            }
            cout << endl;
        }
    }
    cout << "====================================================" << endl;
}
void mainChatMenu(int clientfd)
{
    help(); // 登录成功先打印一次帮助菜单

    char commandbuf[1024] = {0};
    while (isAppRunning)
    {
        cout << ">>>";
        cin.getline(commandbuf, 1024);
        string commandstr(commandbuf);
        if (commandstr.empty())
            continue;
        string command;
        string args;

        int idx = commandstr.find(":");
        if (idx == -1)
        {
            command = commandstr;
            args = "";
        }
        else
        {
            command = commandstr.substr(0, idx);
            args = commandstr.substr(idx + 1);
        }

        auto it = commandHandlerMap.find(command);
        if (it == commandHandlerMap.end())
        {
            cerr << "invalid input command!" << endl;
            continue;
        }

        it->second(clientfd, args);
        if (command == "logout")
        {
            g_currentUserFriendList.clear();
            g_currentUserGroupList.clear();
            break;
        }
    }
}