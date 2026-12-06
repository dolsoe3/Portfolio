#include <catch2/catch_session.hpp>

#ifdef _WIN32
#include <windows.h>
#endif

// 한국어 테스트 이름이 Windows 콘솔에서도 읽히게, 콘솔 출력을 UTF-8로 맞춘 뒤 Catch2를 실행한다.
// 명령줄 인자 쪽은 실행 파일 매니페스트(CMake/Utf8CodePage.manifest)가 UTF-8로 맞춘다.
int main(int argc, char* argv[])
{
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    return Catch::Session().run(argc, argv);
}
