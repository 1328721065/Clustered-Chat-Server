#ifndef USERMODEL_H
#define USERMODEL_H

#include "user.h"

// User表的数据操作类
class UserModel
{
public:
    bool insert(User &user);     // User表的插入方法
    User query(int id);          // 根据用户号码查询用户信息
    bool updateState(User user); // 更新用户的状态信息
    void resetState();
};

#endif