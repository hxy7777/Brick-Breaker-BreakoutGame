# Breakout Game - 完整的 CMakeLists.txt
# 支持多线程、网络、图形库、JSON配置

cmake_minimum_required(VERSION 3.10)
project(BreakoutGame)

# 设置C++标准（C++17 以支持更好的多线程特性）
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 设置编译选项
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra -O2")
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -g -DDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3 -DNDEBUG")

# 添加必要的宏定义
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -D_GNU_SOURCE -D_POSIX_C_SOURCE=200809L")

# 线程支持标志
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -pthread")

# ============================================================================
# 查找依赖库
# ============================================================================

# 1. 查找 raylib 库
find_path(RAYLIB_INCLUDE_DIR
    NAMES raylib.h
    PATHS 
        /usr/local/include
        /usr/include
        /usr/local/include/raylib
        /usr/include/raylib
    REQUIRED
    DOC "raylib include directory"
)

find_library(RAYLIB_LIBRARY
    NAMES raylib
    PATHS 
        /usr/local/lib
        /usr/lib
        /usr/local/lib/x86_64-linux-gnu
        /usr/lib/x86_64-linux-gnu
    REQUIRED
    DOC "raylib library"
)

# 2. 查找 ENet 网络库
find_path(ENET_INCLUDE_DIR
    NAMES enet/enet.h
    PATHS 
        /usr/include
        /usr/local/include
        /usr/include/enet
        /usr/local/include/enet
    REQUIRED
    DOC "ENet include directory"
)

find_library(ENET_LIBRARY
    NAMES enet
    PATHS 
        /usr/lib/x86_64-linux-gnu
        /usr/lib
        /usr/local/lib
    REQUIRED
    DOC "ENet library"
)

# 3. 查找 X11 库（Linux 图形显示）
find_path(X11_INCLUDE_DIR
    NAMES X11/Xlib.h
    PATHS 
        /usr/include
        /usr/include/X11
    REQUIRED
    DOC "X11 include directory"
)

find_library(X11_LIBRARY
    NAMES X11
    PATHS 
        /usr/lib/x86_64-linux-gnu
        /usr/lib
        /usr/lib/X11
    REQUIRED
    DOC "X11 library"
)

# 4. 查找 OpenGL 库
find_library(OPENGL_LIBRARY
    NAMES GL OpenGL
    PATHS 
        /usr/lib/x86_64-linux-gnu
        /usr/lib
    REQUIRED
    DOC "OpenGL library"
)

# 5. 查找 nlohmann_json 库（用于JSON配置和存档）
find_path(NLOHMANN_JSON_INCLUDE_DIR
    NAMES nlohmann/json.hpp
    PATHS
        /usr/include
        /usr/local/include
        /usr/include/nlohmann
        /usr/local/include/nlohmann
    REQUIRED
    DOC "nlohmann_json include directory"
)

# 6. 查找其他系统库
find_library(DL_LIBRARY
    NAMES dl
    PATHS /usr/lib/x86_64-linux-gnu /usr/lib
    REQUIRED
)

find_library(RT_LIBRARY
    NAMES rt
    PATHS /usr/lib/x86_64-linux-gnu /usr/lib
    REQUIRED
)

find_library(M_LIBRARY
    NAMES m
    PATHS /usr/lib/x86_64-linux-gnu /usr/lib
    REQUIRED
)

find_library(PTHREAD_LIBRARY
    NAMES pthread
    PATHS /usr/lib/x86_64-linux-gnu /usr/lib
    REQUIRED
)

# ============================================================================
# 显示找到的库信息
# ============================================================================

message(STATUS "========================================")
message(STATUS "Dependency Check Results:")
message(STATUS "========================================")
message(STATUS "Found raylib: ${RAYLIB_LIBRARY}")
message(STATUS "Found raylib include: ${RAYLIB_INCLUDE_DIR}")
message(STATUS "Found ENet: ${ENET_LIBRARY}")
message(STATUS "Found ENet include: ${ENET_INCLUDE_DIR}")
message(STATUS "Found X11: ${X11_LIBRARY}")
message(STATUS "Found OpenGL: ${OPENGL_LIBRARY}")
message(STATUS "Found nlohmann_json: ${NLOHMANN_JSON_INCLUDE_DIR}")
message(STATUS "Found pthread: ${PTHREAD_LIBRARY}")
message(STATUS "========================================")

# 检查关键库是否找到
if(NOT RAYLIB_LIBRARY)
    message(FATAL_ERROR "raylib library not found! Please install: sudo apt install libraylib-dev")
endif()

if(NOT ENET_LIBRARY)
    message(FATAL_ERROR "ENet library not found! Please install: sudo apt install libenet-dev")
endif()

if(NOT X11_LIBRARY)
    message(FATAL_ERROR "X11 library not found! Please install: sudo apt install libx11-dev")
endif()

if(NOT NLOHMANN_JSON_INCLUDE_DIR)
    message(FATAL_ERROR "nlohmann_json library not found! Please install: sudo apt install nlohmann-json3-dev")
endif()

# ============================================================================
# 包含头文件路径
# ============================================================================

include_directories(
    ${RAYLIB_INCLUDE_DIR}
    ${ENET_INCLUDE_DIR}
    ${X11_INCLUDE_DIR}
    ${NLOHMANN_JSON_INCLUDE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}  # 包含项目根目录
)

# ============================================================================
# 指定所有源文件
# ============================================================================

set(SOURCES
    main.cpp
    Ball.cpp
    Brick.cpp
    GameManager.cpp
    level.cpp
    Paddle.cpp
    NetworkManager.cpp
    SpatialGrid.cpp
    SaveData.cpp
)

# 头文件（用于 IDE 显示，不参与编译）
set(HEADERS
    Ball.h
    Brick.h
    GameManager.h
    level.h
    Paddle.h
    NetworkManager.h
    ThreadSafeQueue.h
    AsyncLoader.h
    SpatialGrid.h
    SaveData.h
)

# ============================================================================
# 创建可执行文件
# ============================================================================

add_executable(BreakoutGame ${SOURCES} ${HEADERS})

# ============================================================================
# 链接所有必要的库（注意链接顺序很重要）
# ============================================================================

target_link_libraries(BreakoutGame
    ${RAYLIB_LIBRARY}      # raylib 图形库
    ${ENET_LIBRARY}        # ENet 网络库
    ${X11_LIBRARY}         # X11 库（Linux 显示）
    ${OPENGL_LIBRARY}      # OpenGL 库
    ${M_LIBRARY}           # 数学库
    ${PTHREAD_LIBRARY}     # 线程库
    ${DL_LIBRARY}          # 动态加载库
    ${RT_LIBRARY}          # 实时库
)

# ============================================================================
# 设置编译属性
# ============================================================================

# 为可执行文件设置额外的编译选项
target_compile_options(BreakoutGame PRIVATE
    -Wall
    -Wextra
    -Wno-unused-parameter
    -pthread
)

# 设置输出可执行文件的属性
set_target_properties(BreakoutGame PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    OUTPUT_NAME "BreakoutGame"
)

# ============================================================================
# 针对不同平台的特殊处理
# ============================================================================

if(UNIX AND NOT APPLE)
    # Linux 特定设置
    target_compile_definitions(BreakoutGame PRIVATE
        _POSIX_C_SOURCE=200809L
        _GNU_SOURCE
    )
endif()

# ============================================================================
# 安装规则（可选）
# ============================================================================

install(TARGETS BreakoutGame
    RUNTIME DESTINATION bin
)

# ============================================================================
# 打印编译配置信息
# ============================================================================

message(STATUS "")
message(STATUS "Build Configuration:")
message(STATUS "  C++ Standard: C++${CMAKE_CXX_STANDARD}")
message(STATUS "  Build Type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  Install Prefix: ${CMAKE_INSTALL_PREFIX}")
message(STATUS "  Source Files: ${SOURCES}")
message(STATUS "")

# ============================================================================
# 可选：添加自定义目标用于运行
# ============================================================================

add_custom_target(run
    COMMAND ${CMAKE_BINARY_DIR}/BreakoutGame
    DEPENDS BreakoutGame
    COMMENT "Running Breakout Game"
)