cmake_minimum_required(VERSION 3.5)
project(ygcs CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
message(STATUS "use c++20")

# ##############################################################################
# Dependencies
# ##############################################################################
find_package(Drogon CONFIG REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(jsoncpp CONFIG REQUIRED)

# Include FTXUI for ygcs-cli
include(FetchContent)
FetchContent_Declare(
    ftxui
    GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
    GIT_TAG v5.0.0
)
FetchContent_MakeAvailable(ftxui)

# ##############################################################################
# Subdirectories
# ##############################################################################
add_subdirectory(src)
add_subdirectory(tests)

