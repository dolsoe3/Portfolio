cmake_minimum_required(VERSION 3.24)

project(Portfolio LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 모든 프로젝트 대상에 같은 경고·인코딩 설정을 건다.
# 소스는 BOM 없는 UTF-8이고 주석·테스트 이름이 한국어라, MSVC에는 /utf-8이 꼭 필요하다.
add_library(CT_CompileOptions INTERFACE)
if (MSVC)
    target_compile_options(CT_CompileOptions INTERFACE /utf-8 /W4 /permissive- /WX)
else ()
    target_compile_options(CT_CompileOptions INTERFACE -Wall -Wextra -Wpedantic -Werror)
endif ()

include(FetchContent)
FetchContent_Declare(
    Catch2
    GIT_REPOSITORY https://github.com/catchorg/Catch2.git
    GIT_TAG v3.8.1
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

enable_testing()

add_subdirectory(CellTracking)
