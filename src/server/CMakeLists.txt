# src/server/CMakeLists.txt

# 1. 搜集当前目录下所有的 .cpp 文件
aux_source_directory(. SERVER_SRCS)
aux_source_directory(./db DB_SRCS)
aux_source_directory(./model MODEL_SRCS)
aux_source_directory(./redis REDIS_SRCS)
# 2. 定义要生成的程序名：ChatServer
add_executable(ChatServer ${SERVER_SRCS} ${DB_SRCS} ${MODEL_SRCS} ${REDIS_SRCS})

# 3. 只有服务器才需要链接这些重型库
target_link_libraries(ChatServer 
    muduo_net 
    muduo_base 
    pthread 
    mysqlclient 
    hiredis
)