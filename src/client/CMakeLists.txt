# src/client/CMakeLists.txt

aux_source_directory(. CLIENT_SRCS)
add_executable(ChatClient ${CLIENT_SRCS})

# 客户端通常只需要简单的线程支持
target_link_libraries(ChatClient pthread)