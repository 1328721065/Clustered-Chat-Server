#ifndef OFFLINEMESSAGE_H
#define OFFLINEMESSAGE_H

#include <string>
#include <vector>

using namespace std;

class OfflineMsgModel
{
public:
    void insert(int userid, string msg);
    void remove(int userid);
    // 一个用户不在线期间，可能有很多个人给他发了消息。数据库里会存多条记录。
    vector<string> query(int userid);
};

#endif