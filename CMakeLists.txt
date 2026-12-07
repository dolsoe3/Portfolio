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

# 새니타이저. 예) -DCT_SANITIZER=thread, -DCT_SANITIZER=address,undefined
# Catch2까지 모든 대상에 건다. MSVC 표준 라이브러리는 AddressSanitizer로 컴파일한 코드와 아닌 코드를 섞으면 링크를 거부한다.
set(CT_SANITIZER "" CACHE STRING "켤 새니타이저 이름(thread, address 등). 비우면 끈다")
if (CT_SANITIZER)
    if (MSVC)
        if (NOT CT_SANITIZER STREQUAL "address")
            message(FATAL_ERROR "MSVC에서 CT_SANITIZER는 address만 쓸 수 있다")
        endif ()
        # 실행 시간 검사(/RTC)는 AddressSanitizer와 함께 쓸 수 없다. Debug 기본 옵션에서 뺀다.
        string(REGEX REPLACE "/RTC[1csu]+" "" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")
        add_compile_options(/fsanitize=address /Zi)
    else ()
        add_compile_options(-fsanitize=${CT_SANITIZER} -fno-omit-frame-pointer -g)
        add_link_options(-fsanitize=${CT_SANITIZER})
    endif ()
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
