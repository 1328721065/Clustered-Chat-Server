#include "server/db/db.h"
#include "server/db/password.h"
#include <muduo/base/Logging.h>

static string server = "127.0.0.1";
static string user = "root";
static string dbname = "chat";

MySQL::MySQL()
{
    _conn = mysql_init(nullptr);
}

MySQL::~MySQL()
{
    if (_conn != nullptr)
    {
        mysql_close(_conn);
    }
}

bool MySQL::connect()
{
    const char *password = chatDatabasePassword();
    if (!_conn || !password)
        return false;

    MYSQL *p = mysql_real_connect(_conn, server.c_str(), user.c_str(), password, dbname.c_str(), 3306, nullptr, 0);
    if (p != nullptr)
    {
        mysql_query(_conn, "set names utf8");
        LOG_INFO << "connect mysql success!";
        return true;
    }
    return false;
}

bool MySQL::update(string sql)
{
    if (mysql_query(_conn, sql.c_str()))
    {
        LOG_INFO << "¸üÐÂÊ§°Ü: " << sql;
        return false;
    }
    return true;
}

MYSQL_RES *MySQL::query(string sql)
{
    if (mysql_query(_conn, sql.c_str()))
    {
        LOG_INFO << "²éÑ¯Ê§°Ü: " << sql;
        return nullptr;
    }
    return mysql_store_result(_conn);
}

MYSQL *MySQL::getConnection()
{
    return _conn;
}
