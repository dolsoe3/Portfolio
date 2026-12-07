# 코딩 규약

## 0. 이 규약에 대해

다른 프로젝트에서는 매번 그 프로젝트가 정한 규약이나 이미 있는 코드의 표기에 맞춰 짰다.
이 저장소에는 따를 규약이 없으므로 하나 정했다. 고른 기준은 "읽는 사람이 편한가"다.

- 이름은 C#과 거의 같은 관례를 쓴다. Unity C#을 읽는 사람에게 자연스럽고, 언리얼 규칙과도 가까워 내게도 익숙하다
- 언리얼의 타입 접두사(`F`·`U`·`A`)는 쓰지 않는다. 엔진 없는 코드에서는 뜻이 없다
- 서식은 `.clang-format`으로 고정하고, 사람이 판단할 것만 이 문서에 적는다

표기는 프로젝트를 따르고, 원칙은 어디서나 같다. 1절이 어디서나 같은 원칙이고, 2절부터가 이 저장소의 표기다.

## 1. 원칙

1. **의도가 드러나는 코드.** 이름과 구조로 무엇을 왜 하는지 보이게 한다. 코드로 드러낼 수 없는 "왜"만 주석으로 쓴다
2. **한 방향 의존.** 덩어리 사이의 의존은 한 방향이다. 아래 덩어리는 위 덩어리를 모른다. 위로 알려야 할 때는 알림(구독)을 쓴다
3. **잘못은 일찍 잡는다.** 데이터 실수는 실행 전에 검사기로, 호출 규칙 위반은 그 자리에서 assert로 잡는다
4. **소유권이 보이게.** 누가 객체를 만들고 지우는지 타입으로 드러낸다
5. **바깥에 기대지 않는 핵심.** 핵심 로직은 실제 시계·스레드·파일에 기대지 않는다. 시간은 인자로 받고, 스레드 전환과 입출력은 바깥이 맡는다. 그래서 테스트가 시간을 직접 진행시킬 수 있다
6. **테스트 이름이 곧 동작 설명.** 테스트 목록만 읽어도 무엇을 보장하는지 알 수 있게 쓴다

## 2. 이름

| 대상 | 표기 | 예 |
|---|---|---|
| 타입(클래스·구조체·열거형·별칭·concept) | PascalCase | `CellCoord`, `CellSetDiff` |
| 함수(멤버·자유 함수) | PascalCase. 일을 하는 함수는 동사로 시작 | `ApplyPendingResults()`, `Teleport()` |
| 값을 돌려주기만 하는 조회 함수 | PascalCase, 돌려주는 것의 이름 | `CenterCell()`, `ActiveCells()` |
| 지역 변수·매개변수 | camelCase | `newCenter`, `appliedCount` |
| private 멤버 변수 | `_camelCase` | `_activeCells` |
| public 데이터 멤버(단순 구조체) | PascalCase | `CellCoord::X` |
| 상수(`constexpr`·`static const`) | PascalCase | `AllResults` |
| 열거형 값 | PascalCase, `enum class`만 | `TrackerConfigError::RetainSmallerThanLoad` |
| 네임스페이스 | PascalCase, 프로젝트마다 하나 | `CellTracking` |
| 파일 | 대표 타입 이름과 같게 | `CellTracker.h`, `CellTracker.cpp` |
| 템플릿 매개변수 | `T` 또는 `TPascalCase` | `TArgs` |

- 조회 함수는 상태를 바꾸지 않고 값만 돌려준다. `Get` 접두사는 붙이지 않는다. 호출하는 줄이 `tracker.CenterCell()`처럼 읽히게 하려고
- bool은 질문으로 읽히게 쓴다: `isFirstVisit`, `IsReady()`. 언리얼의 `b` 접두사는 쓰지 않는다
- 줄임말은 널리 쓰는 것만 쓰고 한 낱말처럼 쓴다: `Id`, `Ui`(`ID`, `UI` 대신)
- 단위가 있는 값은 이름이나 타입에 단위를 넣는다: `timeoutSeconds`, `std::chrono::milliseconds`
- 이벤트(알림)는 일어난 일을 과거형으로 짓는다. 알림 객체는 private 멤버(`_centerCellChanged`)이고, 구독 함수는 `Subscribe` + 알림 이름이다: `SubscribeCenterCellChanged()`

## 3. 서식

`.clang-format`이 정한다. 사람이 볼 때 기준은 다음과 같다.

- 중괄호는 새 줄에 연다(Allman)
- `if`·`for`·`while`은 본문이 한 줄이어도 중괄호를 쓴다
- 람다는 본문이 짧으면 한 줄에 쓰고, 길면 중괄호를 새 줄에 연다
- 들여쓰기는 공백 4칸
- 한 줄은 120자 안
- 포인터·참조는 타입에 붙인다: `const Grid& grid`, `Cell* cell`
- `const`는 타입 앞에 쓴다: `const Cell&`
- 파일은 UTF-8(BOM 없음), 줄바꿈은 LF

```cpp
void RegionWatcher::Judge(const std::string& regionName)
{
    if (_currentRegion == regionName)
    {
        return;
    }

    _currentRegion = regionName;
    _regionEntered.Notify(regionName);
}
```

## 4. 파일과 폴더

```
Portfolio/
  README.md            저장소 소개, 개발 원칙, 읽는 순서
  CONVENTIONS.md       이 문서
  CMakeLists.txt
  .clang-format
  .editorconfig
  <프로젝트>/
    README.md          프로젝트 설명(설계 판단, 버린 안, 측정)
    CMakeLists.txt
    Source/            .h와 .cpp를 나란히 둔다
    Tests/             테스트 대상 파일 하나에 테스트 파일 하나
```

- 헤더는 `#pragma once`로 시작한다
- include 순서: 짝 헤더 → 같은 프로젝트 → 외부 라이브러리 → 표준 라이브러리. 묶음 사이에 빈 줄
- 헤더에서 `using namespace`를 쓰지 않는다
- 헤더에는 다른 사람이 쓰는 것만 둔다. 구현 세부는 `.cpp`나 이름 없는 네임스페이스로

## 5. 언어 기능

- **표준:** C++20
- **소유권:** 소유는 `std::unique_ptr`, 공유가 꼭 필요할 때만 `std::shared_ptr`. 소유하지 않는 참조는 참조나 맨 포인터. `new`·`delete`를 직접 쓰지 않는다
- **오류 처리**
  - 호출 규칙 위반(프로그래머 실수)은 `assert`
  - 데이터나 입력이 틀릴 수 있는 곳은 결과 타입으로 돌려준다(`std::optional`, 또는 오류 목록)
  - 예외는 쓰지 않는다. 게임 코드에서 흔한 선택이고, 실패 경로가 시그니처에 보이게 하려고
- **결과를 버리면 안 되는 함수**에는 `[[nodiscard]]`
- **`auto`:** 타입이 오른쪽에 이미 보일 때(`make_unique`, 캐스트), 반복자, 람다에만
- **알림:** 알림 객체는 private으로 두고 구독 함수만 공개한다. 알림은 그 클래스만 보낼 수 있다. 구독하면 구독 핸들을 돌려준다. 핸들이 사라지면 구독도 풀린다. 구독 해제를 잊어 생기는 문제를 구조로 막는다. 발행자가 먼저 사라져도 핸들은 안전하고, 알림 도중 구독을 풀어도 안전하다(자세한 규칙은 각 프로젝트 README)
- **복사·이동:** 알림을 가진 클래스와 `this`를 잡는 구독을 가진 클래스는 복사 생성·대입을 `= delete`로 막는다. 이동도 함께 막힌다. 옮기면 처리기가 옛 객체를 부르기 때문이다. 테스트에서 `static_assert`로 고정한다
- **스레드:** 핵심 로직은 스레드를 만들지 않는다. 다른 스레드의 결과는 대기열로 받고, 대기열을 비우는 함수를 누가 부르는지가 스레드 경계다
- **시간:** 핵심 로직은 시계를 직접 읽지 않는다. 현재 시각이나 경과 시간을 인자로 받는다
- **전역 상태:** 바꿀 수 있는 전역 변수와 싱글턴을 쓰지 않는다
- **매직 넘버:** 설정값은 설정 구조체로 모은다. 코드에 숫자를 직접 쓰지 않는다(0, 1, -1 같은 자명한 값 제외)

## 6. 주석

- 주석은 한국어로 쓴다. 식별자는 영어
- 공개 타입마다 한두 줄로 "무엇을 책임지는지"를 적는다. "무엇을 하지 않는지"가 중요하면 그것도 적는다
- 코드 안의 주석은 "왜"만 적는다. 무엇을 하는지는 코드가 보여 준다
- 설계 판단과 버린 안은 주석이 아니라 프로젝트 README에 적는다
- 제출하는 코드에 `TODO`를 남기지 않는다. 한계와 다음 단계는 README에 적는다

```cpp
// 남은 시간을 넘기지 않고 0으로 돌린다. 한 번 늦어졌다고 몰아서 여러 번 확인할 이유가 없다.
_sinceLastCheck = std::chrono::milliseconds::zero();
```

## 7. 테스트

- Catch2 v3을 쓴다
- 테스트 대상 파일 하나에 테스트 파일 하나: `Source/Tracking/CellTracker.cpp` ↔ `Tests/CellTrackerTests.cpp`
- 테스트 이름은 보장하는 동작을 한국어 문장으로 쓴다
  - 예: `TEST_CASE("경계를 왕복해도 칸은 한 번만 추가된다")`
- 한 테스트는 한 가지를 보장한다. 준비 → 실행 → 확인 순서로 쓰고, 단계 사이에 빈 줄
- 시간과 스레드는 테스트가 직접 진행시킨다. `sleep`을 쓰지 않는다

## 8. 커밋

- 제목은 한 줄, 끝에 마침표 없음. 한국어 또는 영어 명령형
- 본문은 무엇을 왜 바꿨는지 적는다. 어떻게는 코드가 보여 준다
- 커밋 하나에 의도 하나
