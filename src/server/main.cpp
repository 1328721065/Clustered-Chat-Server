#include <iostream>
#include <nlohmann/json.hpp>
#include "server/chatserver.h"
#include "server/db/password.h"
#include <signal.h>
#include "server/chatservice.h"
using namespace std;

void handler(int)
{
    ChatService::instance()->reset();
    exit(0);
}

int main(int argc, char **argv)
{
    if (argc < 3)
    {
        cerr << "command invalid! example: ./ChatServer 127.0.0.1 6000" << endl;
        exit(-1);
    }

    if (!chatDatabasePassword())
    {
        cerr << "Set CHAT_DB_PASSWORD before starting ChatServer." << endl;
        return EXIT_FAILURE;
    }

    char *ip = argv[1];
    uint16_t port = atoi(argv[2]);

    EventLoop loop;
    InetAddress addr(ip, port);
    ChatServer server(&loop, addr, "ChatServer");

    signal(SIGINT, handler);
    ChatService::instance()->reset();

    server.start();
    loop.loop();

    return 0;
}