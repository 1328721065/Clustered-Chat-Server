#ifndef GROUPMODEL_H
#define GROUPMODEL_H

#include "group.h"
#include <vector>
#include <string>

using namespace std;
class GroupModel
{
public:
    // 创建群组
    bool createGroup(Group &group);
    // 加入群组
    void addGroup(int userid, int groupid, string role);
    // 查询用户所在的所有群组信息
    vector<Group> queryGroup(int userid);
    // 根据指定的groupid查询群组用户id列表，用于群聊业务给群内其他成员群发消息
    vector<int> queryGroupUsers(int userid, int groupid);
};

#endif