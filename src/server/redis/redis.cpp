#include "server/redis/redis.h"
#include <iostream>

Redis::Redis() : publish_context(nullptr), subscribe_context(nullptr)
{
}

Redis::~Redis()
{
    if (publish_context != nullptr)
        redisFree(publish_context);
    if (subscribe_context != nullptr)
        redisFree(subscribe_context);
}

bool Redis::connect()
{
    publish_context = redisConnect("127.0.0.1", 6379);
    if (publish_context == nullptr || publish_context->err)
    {
        cerr << "connect redis failed!" << endl;
        return false;
    }

    subscribe_context = redisConnect("127.0.0.1", 6379);
    if (subscribe_context == nullptr || subscribe_context->err)
    {
        cerr << "connect redis failed!" << endl;
        return false;
    }

    // 开启独立线程监听订阅消息
    thread t([this]()
             { observer_channel_message(); });
    t.detach();

    cout << "connect redis-server success!" << endl;
    return true;
}

bool Redis::publish(int channel, string message)
{
    redisReply *reply = (redisReply *)redisCommand(publish_context, "PUBLISH %d %s", channel, message.c_str());
    if (reply == nullptr)
    {
        cerr << "publish command failed" << endl;
        return false;
    }

    freeReplyObject(reply);
    return true;
}

bool Redis::subscribe(int channel)
{
    // SUBSCRIBE 命令本身会阻塞，所以这里只负责发送订阅命令
    // 真正的接收在 observer_channel_message 里的 redisGetReply 做
    if (REDIS_ERR == redisAppendCommand(subscribe_context, "SUBSCRIBE %d", channel))
    {
        cerr << "subscribe command failed!" << endl;
        return false;
    }

    int done = 0;
    while (!done)
    {
        if (REDIS_ERR == redisBufferWrite(subscribe_context, &done))
        {
            cerr << "subscribe command failed!" << endl;
            return false;
        }
    }
    return true;
}

bool Redis::unsubscibe(int channel)
{
    if (REDIS_ERR == redisAppendCommand(subscribe_context, "UNSUBSCRIBE %d", channel))
    {
        cerr << "unsubscribe command failed!" << endl;
        return false;
    }
    int done = 0;
    while (!done)
    {
        if (REDIS_ERR == redisBufferWrite(subscribe_context, &done))
        {
            cerr << "unsubscribe command failed!" << endl;
            return false;
        }
    }
    return true;
}

// reply->element[1]：代表频道名对应的 redisReply 结构指针。
// reply->element[2]：代表消息内容对应的 redisReply 结构指针。
// reply->element[1]->str：频道名字符串（C 风格字符串）。
// reply->element[2]->str：消息内容字符串。
// 独立线程：专门死循环等待 Redis 推送消息
void Redis::observer_channel_message()
{
    redisReply *reply = nullptr;
    while (REDIS_OK == redisGetReply(subscribe_context, (void **)&reply)) // &reply 是 redisReply**，强转成 void**
    {
        if (reply != nullptr && reply->element[2] != nullptr && reply->element[2]->str != nullptr)
        {
            notify_message_handler(atoi(reply->element[1]->str), reply->element[2]->str);
        }
        freeReplyObject(reply);
    }
}

void Redis::init_notify_handler(function<void(int, string)> fn)
{
    this->notify_message_handler = fn;
}
