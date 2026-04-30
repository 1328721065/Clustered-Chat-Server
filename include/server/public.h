#ifndef PUBLIC_H
#define PUBLIC_H

enum EnMsgType
{
    LOGIN_MSG = 1,      // 登陆消息
    LOGIN_MSG_ACK = 3,  // 登录响应消息
    REG_MSG = 2,        // 注册消息
    REG_MSG_ACK = 4,    // 注册响应消息
    ONE_CHAT_MSG = 5,   // 聊天消息
    ADD_FRIEND_MSG = 6, // 添加好友

    CREATE_GROUP_MSG = 7, // 创建群组
    ADD_GROUP_MSG = 8,    // 加入群组
    GROUP_CHAT_MSG = 9,   // 群聊天
    LOGOUT_MSG = 10       // 退出登录
};

#endif