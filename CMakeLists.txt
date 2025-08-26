cmake_minimum_required(VERSION 3.16)

# 项目名称和版本
project(CServer VERSION 1.0.0 LANGUAGES CXX)

# 设置C++标准
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置构建类型（如果未指定）
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 添加预处理器定义，解决 _WIN32_WINNT 警告 (0x0601 对应 Windows 7)
add_compile_definitions(_WIN32_WINNT=0x0601)

# 编译器选项
if(MSVC)
    add_compile_options(/W4)
    # 解决中文编码问题
    add_compile_options(/utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# 使用vcpkg工具链
if(DEFINED ENV{VCPKG_ROOT} AND NOT DEFINED CMAKE_TOOLCHAIN_FILE)
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake"
        CACHE STRING "")
endif()

# 查找依赖包
find_package(Boost REQUIRED COMPONENTS
    system
    thread
    filesystem
    program_options
    log
    log_setup
)

# 包含目录 (告诉编译器去哪里找 #include <...> 的头文件)
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# 创建可执行文件 (显式列出所有需要编译的 .cpp 源文件)
add_executable(${PROJECT_NAME}
    src/main.cpp
    src/core/CSession.cpp
    src/core/CServer.cpp
    src/core/LogicSystem.cpp
    src/core/MsgHandler.cpp
    src/core/UserManager.cpp
    src/thread/ThreadPool.cpp
)

# 链接库
target_link_libraries(${PROJECT_NAME}
    PRIVATE
    Boost::system
    Boost::thread
    Boost::filesystem
    Boost::program_options
    Boost::log
    Boost::log_setup
)

# Windows特定设置
if(WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE ws2_32 wsock32)
endif()

# 设置可执行文件输出目录
set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# 安装规则
install(TARGETS ${PROJECT_NAME}
    RUNTIME DESTINATION bin
)

# 可选：创建静态库（如果需要将部分代码作为库使用）
# 注意: 如果要启用此选项，也需要像 add_executable 一样手动列出源文件
option(BUILD_STATIC_LIB "Build static library" OFF)
if(BUILD_STATIC_LIB)
    add_library(${PROJECT_NAME}_lib STATIC
        # 这里也需要手动列出用于构建库的 .cpp 文件
        src/core/CSession.cpp
        src/core/Server.cpp
        src/core/LogicSystem.cpp
        src/core/MsgHandler.cpp
        src/thread/ThreadPool.cpp
    )
    
    target_link_libraries(${PROJECT_NAME}_lib
        PUBLIC
        Boost::system
        Boost::thread
        Boost::filesystem
        Boost::program_options
        Boost::log
        Boost::log_setup
    )
    
    target_include_directories(${PROJECT_NAME}_lib
        PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
endif()

# Debug信息
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")
message(STATUS "Boost version: ${Boost_VERSION}")

# 启用测试（可选）
option(BUILD_TESTS "Build tests" OFF)
if(BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# ===================================================================
# 客户端构建选项
# ===================================================================
option(BUILD_CLIENT "Build the client executable" ON)
if(BUILD_CLIENT)
    message(STATUS "Client build is enabled.")
    
    # 创建客户端可执行文件
    add_executable(CClient
        client/main.cpp
    )

    # 为客户端链接库
    target_link_libraries(CClient
        PRIVATE
        Boost::system
        Boost::thread
    )

    # Windows特定设置
    if(WIN32)
        target_link_libraries(CClient PRIVATE ws2_32 wsock32)
    endif()

    # 设置客户端可执行文件输出目录
    set_target_properties(CClient PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
    )

    # 安装规则
    install(TARGETS CClient
        RUNTIME DESTINATION bin
    )
endif()