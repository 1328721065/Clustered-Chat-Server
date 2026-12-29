<h1 align="center">集群聊天服务器</h1>

<p align="center"><strong>Clustered Chat Server</strong>　·　C++ 实践 01 / 04</p>

<p align="center">
  <img alt="C++17" src="https://img.shields.io/badge/C%2B%2B17-2467A8?style=flat">
  <img alt="Linux" src="https://img.shields.io/badge/Linux-44648C?style=flat">
  <img alt="Muduo" src="https://img.shields.io/badge/Muduo-067E7C?style=flat">
  <img alt="Redis" src="https://img.shields.io/badge/Redis-6855AA?style=flat">
  <img alt="MySQL" src="https://img.shields.io/badge/MySQL-A75B18?style=flat">
</p>

两个用户连在不同的服务器上，私聊消息怎么送到对方手里？这个项目用 Muduo 维护 TCP 连接，用 Redis 在节点之间转发消息，用 MySQL 保存用户、好友、群组和离线消息。

## 一条私聊消息的三条路径

```mermaid
flowchart LR
    B["ChatServer<br/>解析 JSON"]
    B -->|"msgid"| C["ChatService<br/>消息分发"]
    C -->|"本机在线"| D["本地 TCP"]
    C -->|"跨节点"| E["Redis 频道"]
    C -->|"离线"| F[("MySQL<br/>离线消息")]
    D --> G(["接收端"])
    E -->|"对端转发"| G
    F -->|"下次登录"| G
    class B,D,G ingress
    class C core
    class E aux
    class F store
    classDef ingress fill:#E7F1FF,stroke:#669DE1,color:#103F76,stroke-width:1.4px
    classDef core fill:#E5F7F6,stroke:#42A6A4,color:#075554,stroke-width:1.4px
    classDef aux fill:#F0EDFF,stroke:#9685D9,color:#49398D,stroke-width:1.4px
    classDef store fill:#FFF1DD,stroke:#DE9B54,color:#803F0B,stroke-width:1.4px
```

[ChatServer](src/server/chatserver.cpp) 解析 JSON，按 `msgid` 查找处理函数。进入 [ChatService::oneChat](src/server/chatservice.cpp) 后，先查本机连接表，未命中时再查数据库中的在线状态。

| 收件人 | 消息去向 | 关键动作 |
| --- | --- | --- |
| 连接在本机 | 已建立的 TCP 连接 | 从 `userConnMap` 取出连接并发送 |
| 在其他节点在线 | 收件人 ID 对应的 Redis 频道 | 登录时订阅，目标节点收到通知后转发 |
| 离线 | MySQL 的 `OfflineMessage` 表 | 下次登录时读取消息并清除已取出的记录 |

群聊先查出除发送者外的群成员，再逐一选择投递路径。客户端还支持注册、登录、添加好友、建群、入群和注销。

## 本地构建

在 Linux 上准备 C++17 编译器、CMake 和 [Muduo](https://github.com/chenshuo/muduo)。服务端链接 `muduo_net`、`muduo_base`、`mysqlclient`、`hiredis` 和 `pthread`。两端都需要 `nlohmann/json.hpp`。这里依赖上游 Muduo，系列中的练习库 `mymuduo` 不能直接替代它。

```bash
cmake -S . -B build -DCMAKE_POLICY_VERSION_MINIMUM=3.10
cmake --build build --parallel
```

项目在构建文件里声明的最低 CMake 版本是 3.0。上面的兼容参数用于处理 CMake 4.1 配置时的旧策略报错，无需修改仓库文件。

构建目标为 `bin/ChatServer` 和 `bin/ChatClient`。只想编译客户端时，第二条命令可换成 `cmake --build build --target ChatClient`。

### 启动前准备

1. 在本机启动 Redis。当前 [Redis 适配层](src/server/redis/redis.cpp) 连接 `127.0.0.1:6379`。
2. 准备独立的 MySQL 测试库，在本地副本中核对 [数据库连接设置](src/server/db/db.cpp)。服务端从进程环境变量 `CHAT_DB_PASSWORD` 读取密码，未设置或为空时会在启动监听前退出。不要使用真实账户数据或提交本地凭据。

   在启动每个服务端节点的 Bash 会话中输入测试密码，避免将密码写进命令历史。测试结束后执行 `unset CHAT_DB_PASSWORD` 或关闭会话。

   ```bash
   IFS= read -r -s -p '测试库密码: ' CHAT_DB_PASSWORD
   echo
   export CHAT_DB_PASSWORD
   ```

3. 仓库没有附带建表脚本。按 [模型层](src/server/model) 的查询准备以下表，注意 `SELECT *` 的取值顺序和未指定列名的插入语句。

| 表 | 模型使用的列 |
| --- | --- |
| `User` | `id`、`name`、`password`、`state`，其中 `id` 自增，状态取 `online` 或 `offline` |
| `Friend` | `userid`、`friendid` |
| `AllGroup` | 自增 `id`、`groupname`、`groupdesc` |
| `GroupUser` | `groupid`、`userid`、`grouprole` |
| `OfflineMessage` | `userid`、`message` |

> [服务端入口](src/server/main.cpp) 在启动和处理 Ctrl+C 时会重置数据库中的在线状态。测试多个节点时，请先启动所有服务端，再登录客户端。

## 用两个节点验证转发

在四个终端中分别运行下面四条命令。两个服务端共用同一测试库和 Redis，客户端分别连到不同端口。

```bash
./bin/ChatServer 127.0.0.1 6000
./bin/ChatServer 127.0.0.1 6001
./bin/ChatClient 127.0.0.1 6000
./bin/ChatClient 127.0.0.1 6001
```

注册并登录两个测试用户。假设第二个用户的实际 ID 是 `2`，在第一个客户端依次输入以下命令。若 ID 不同，请相应替换。

```text
addfriend:2
chat:2:hello
```

第二个客户端应收到 `hello`。再让它执行 `logout`，发送另一条消息并重新登录，即可对照离线投递。客户端输入 `help` 可查看[完整命令表](src/client/main.cpp)。

## 继续完善

- **消息边界**　当前读回调把一次读到的数据整体解析为 JSON。下一步可加长度字段，并测试一条消息分多次到达或多条消息同时到达。
- **节点状态**　将全局在线状态重置改为按节点维护，避免单节点重启影响其他连接。
- **部署**　上述实验直接指定端口。多节点入口可以再配 Nginx Stream，当前仓库没有附带代理配置。

---

[温成昊](https://github.com/wwwanhao)　/　**集群聊天** · [网络库](https://github.com/wwwanhao/Muduo-Network-Library) · [线程池](https://github.com/wwwanhao/Thread-pool-Cpp) · [连接池](https://github.com/wwwanhao/Data-connection-pool)
