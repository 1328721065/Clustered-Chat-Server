cmake_minimum_required(VERSION 3.0)
project(MyChat)

# 设置 C++ 编译选项 (新特性：确保支持 C++11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 统一规定：生成的可执行程序都扔到项目根目录下的 bin 文件夹里
set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

# 全局头文件搜索路径
include_directories(${PROJECT_SOURCE_DIR}/include)
include_directories(/usr/local/include)

# 全局库文件搜索路径
link_directories(/usr/local/lib)

# 指示：下一级任务在 src 文件夹里
add_subdirectory(src)