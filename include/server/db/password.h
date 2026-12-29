#pragma once
#include <cstdlib>

inline const char *chatDatabasePassword()
{
    const char *value = std::getenv("CHAT_DB_PASSWORD");
    return value && *value ? value : nullptr;
}
