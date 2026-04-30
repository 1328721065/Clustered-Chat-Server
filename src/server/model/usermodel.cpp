#include "server/model/usermodel.h"
#include "server/db/db.h"
#include <sstream>
#include "muduo/base/Logging.h"
bool UserModel::insert(User &user)
{
    stringstream ss;
    ss << "insert into User(name, password, state) values('"
       << user.getName() << "', '" << user.getPwd() << "', '" << user.getState() << "')";
    string sql = ss.str();
    MySQL mysql;
    if (mysql.connect())
    {
        if (mysql.update(sql))
        {
            user.setId(mysql_insert_id(mysql.getConnection()));
            return true;
        }
    }
    return false;
}
User UserModel::query(int id)
{
    stringstream ss;
    ss << "select * from User where id = " << id;
    string sql = ss.str();
    MySQL mysql;
    if (mysql.connect())
    {
        MYSQL_RES *res = mysql.query(sql);
        if (res != nullptr)
        {
            MYSQL_ROW row = mysql_fetch_row(res);
            if (row != nullptr)
            {
                User user;
                user.setId(atoi(row[0]));
                user.setName(row[1]);
                user.setPwd(row[2]);
                user.setState(row[3]);

                mysql_free_result(res);
                return user;
            }
        }
    }
    return User();
}

bool UserModel::updateState(User user)
{
    stringstream ss;
    ss << "update User set state = '" << user.getState() << "' where id = " << user.getId();
    string sql = ss.str();
    MySQL mysql;
    if (mysql.connect())
    {
        if (mysql.update(sql))
        {
            LOG_INFO << "Update failed: " << sql;
            return true;
        }
    }
    return false;
}

void UserModel::resetState()
{
    char sql[1024] = "update User set state = 'offline' where state = 'online'";

    MySQL mysql;
    if (mysql.connect())
    {
        mysql.update(sql);
    }
}
