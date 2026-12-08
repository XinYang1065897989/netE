cmake_minimum_required(VERSION 3.10)
project(netE CXX)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 公共源文件
set(COMMON_SOURCES
    capabilityService.cxx
    epollService.cxx
    util.cxx
    stats.cxx
    timeService.cxx
    stringService.cxx
    parameterAnalysis.cxx
)

# 可执行文件 netEC 和 netES
add_executable(netEC netEC.cxx ${COMMON_SOURCES})
add_executable(netES netES.cxx ${COMMON_SOURCES})

# 链接 pthread
target_link_libraries(netEC PRIVATE pthread)
target_link_libraries(netES PRIVATE pthread)

# 可选：开启 -D_MESSAGE_
option(ENABLE_MESSAGE "Enable Message struct" OFF)
if(ENABLE_MESSAGE)
    target_compile_definitions(netEC PRIVATE _MESSAGE_ _CPLUSPLUS11_)
    target_compile_definitions(netES PRIVATE _MESSAGE_ _CPLUSPLUS11_)
else()
    target_compile_definitions(netEC PRIVATE _CPLUSPLUS11_)
    target_compile_definitions(netES PRIVATE _CPLUSPLUS11_)
endif()