#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstddef>
#include <string_view>

// 빌드 설정 가운데 문자 인코딩을 확인한다.
// 테스트 이름과 문자열이 한국어라, 소스를 UTF-8로 읽고 문자열도 UTF-8로 담아야 한다(MSVC는 /utf-8).
//
// MSVC에서 /utf-8을 빼면 이 테스트까지 오지 못한다. 시스템 코드 페이지로 읽은 한국어 주석에서 경고 C4819가 나고,
// /WX 때문에 라이브러리 빌드가 먼저 멈춘다. 이 테스트는 경고를 오류로 다루지 않는 빌드나,
// 다른 컴파일러에 다른 문자 집합을 준 빌드에서 잘못을 잡는다.

namespace
{
// "칸"의 UTF-8 바이트
constexpr std::array<unsigned char, 3> CellInUtf8 = {0xEC, 0xB9, 0xB8};

template <typename TChar>
bool HasUtf8Bytes(std::basic_string_view<TChar> text)
{
    if (text.size() != CellInUtf8.size())
    {
        return false;
    }
    for (std::size_t i = 0; i < text.size(); ++i)
    {
        if (static_cast<unsigned char>(text[i]) != CellInUtf8[i])
        {
            return false;
        }
    }
    return true;
}
} // namespace

TEST_CASE("소스 파일을 UTF-8로 읽는다")
{
    // u8 리터럴은 컴파일러가 소스를 읽은 문자 집합에서 UTF-8로 바꾼다.
    // 소스를 다른 문자 집합으로 읽었다면 바뀐 결과가 UTF-8 바이트와 달라진다.
    REQUIRE(HasUtf8Bytes(std::u8string_view(u8"칸")));
}

TEST_CASE("일반 문자열 리터럴을 UTF-8 바이트로 담는다")
{
    // 테스트 이름 같은 일반 문자열은 실행 문자 집합으로 담긴다.
    // 실행 문자 집합이 시스템 코드 페이지(예: CP949)면 바이트가 달라지고, 테스트 이름으로 골라 실행할 수 없다.
    REQUIRE(HasUtf8Bytes(std::string_view("칸")));
}
