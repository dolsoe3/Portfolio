# CellTracking — 주변 칸 추적과 칸 데이터 로드

플레이어 위치를 칸 단위로 추적하고, 칸이 바뀌면 "어떤 칸이 새로 필요하고 어떤 칸이 필요 없어졌는지"를 알린다.
그 알림 위에 칸 데이터 로더가 붙고, 로더와 추적기의 알림 위에 기능 셋이 붙는다.

화면은 없다. 아래 테스트 이름이 동작 설명을 대신한다(전체 목록은 [10. 테스트](#10-테스트)).

| 무엇을 보장하나 | 테스트 |
|---|---|
| 경계 왕복에 반복 로드가 없다 | 경계를 왕복해도 칸은 한 번만 추가된다 |
| 유지 반경이 없으면 어떻게 되나 | 유지 반경이 불러오는 반경과 같으면 경계를 왕복할 때마다 칸을 다시 추가한다 |
| 순간 이동 | 순간 이동도 유지 반경 안의 칸은 제거하지 않는다 |
| 알림 순서 | 중심 칸 변경을 칸 집합 변경보다 먼저 알린다 |
| 잘못된 호출은 멈추지 않고 알린다 | 알림 처리기 안에서 부른 순간 이동은 무시하고 경고를 알린다 |
| 적용 시점은 쓰는 쪽이 정한다 | 결과는 적용 함수를 부를 때만 적용된다 |
| 낡은 결과 버리기 | 제거됐다 다시 추가된 칸은 옛 요청의 결과를 버리고 새 결과만 적용한다 |
| 알림 처리기가 추적기를 움직여도 순서가 지켜진다 | 적용 알림 처리기 안에서 순간 이동하면 그 칸의 해제는 적용 알림이 끝난 뒤에 알린다 |
| 순간 이동 뒤 기다리기 | 순간 이동 뒤 새 칸이 모두 적용되면 준비 완료를 한 번 알린다 |
| 데이터 공급 방식 교체 | 미리 읽기 공급자로 바꿔도 같은 적용·해제 알림 순서를 낸다 |
| 스레드와 수명 | 로더가 먼저 사라져도 작업 스레드에서 늦게 끝난 작업이 문제를 일으키지 않는다 |
| 스레드 합류 | 소멸자는 남은 작업을 마친 뒤 합류한다 |
| 구독 수명 | 알림 도중 구독을 풀면 그 뒤로 호출되지 않는다 |
| 구독 수명 | 발행자가 먼저 사라져도 핸들은 안전하다 |
| 기능: 지역 판정 | 걸어서 지역 경계를 넘으면 데이터를 기다리지 않고 바로 지역 진입을 알린다 |
| 기능: 지역 판정 | 기다리는 사이 중심 칸이 바뀌면 이전 칸의 판정은 버린다 |

## 처음 읽을 파일 셋

1. [Source/Tracking/CellTracker.h](Source/Tracking/CellTracker.h) — 추적기는 무엇을 알리고, 무엇을 모르는가
2. [Source/Loading/CellLoader.h](Source/Loading/CellLoader.h) — 알림을 받아 요청·적용·해제하는 쪽
3. [Tests/CellLoaderTests.cpp](Tests/CellLoaderTests.cpp) — 낡은 결과, 순간 이동, 공급자 교체 시나리오

빈 줄·주석·중괄호만 있는 줄을 빼면 소스 약 850줄, 테스트 약 1,350줄이다.

---

## 1. 왜 만들었나

현업에서 콘텐츠마다 따로 만들던 플레이어 주변 데이터 로딩을 공통 구조 하나로 모은 적이 있다.
이 저장소의 코드는 그 경험을 바탕으로 회사 코드 없이 처음부터 새로 쓴 것이다. 타입 이름, 데이터, 수치는 새로 정했다.

## 2. 목표와 하지 않는 것

목표

- 추적과 로드를 나누고, 추적은 누가 듣는지 모른 채 알리기만 한다
- 불러오는 범위와 유지하는 범위를 나눠 경계 왕복 때 반복 로드를 막는다
- 데이터를 어디서 가져오는지 바꿔도 기능 쪽이 받는 알림 순서는 같다
- 늦게 도착한 낡은 결과는 요청 단위로 버린다
- 시간과 스레드를 테스트가 직접 진행시킨다

하지 않는 것

- 실제 스트리밍 엔진, 파일 형식, 압축
- 렌더링 LOD, 높이(3차원), 칸 모양이 정사각형이 아닌 격자
- 칸 데이터 읽기 실패 처리([11. 한계](#11-한계와-다음-단계))
- 디버그 시각화

## 3. 핵심 개념

**칸.** 월드를 같은 크기의 정사각형 칸으로 나눈다. 칸 사이 거리는 가로·세로 차이 중 큰 쪽이다(체비쇼프 거리). 그래서 "반경 1"은 중심을 둘러싼 3×3칸이다.

**불러오는 반경과 유지 반경.** 아래는 불러오는 반경 1, 유지 반경 2일 때다.

```
. . . . . . .     C : center cell
. r r r r r .     L : within load radius   -> requested when it becomes needed
. r L L L r .     r : within retain radius -> kept if already active, never requested
. r L C L r .     . : outside              -> released
. r L L L r .
. r r r r r .
. . . . . . .
```

- 추가 = 새 중심의 불러오는 반경 안 칸 − 활성 칸
- 제거 = 활성 칸 중 새 중심에서 유지 반경 밖인 칸
- 옆 칸으로 갔다 돌아와도 지나온 칸은 유지 반경 안이라 지워지지 않는다. 그래서 다시 불러오지도 않는다

**알림 두 종류.** 추적기는 두 가지를 알린다. 쓰는 쪽은 필요한 것만 구독한다.

| 알림 (구독 함수) | 인자 | 듣는 쪽 예 |
|---|---|---|
| 중심 칸 변경 (`SubscribeCenterCellChanged`) | 새 중심 칸 | 지역 판정, 발견 기록 |
| 칸 집합 변경 (`SubscribeCellSetChanged`) | 추가된 칸, 제거된 칸, 순간 이동 여부 | 칸 데이터 로더 |

중심 칸 변경을 먼저 알리고, 상태를 다 바꾼 뒤에 알린다. 알림을 받는 쪽이 `ActiveCells()`를 읽으면 바뀐 뒤의 집합을 본다.

이와 별도로, 잘못된 호출을 무시했을 때 경고를 알린다(`SubscribeWarning`). 로그를 남길지 메시지를 띄울지는 받는 쪽이 정한다.

## 4. 구조

```mermaid
flowchart LR
    Features["Features<br/>ObjectSpawner · RegionWatcher · DiscoveryLog"]
    Loading["Loading<br/>CellLoader · 공급자 · 작업 실행기"]
    Tracking["Tracking<br/>CellTracker"]
    Core["Core<br/>CellCoord · GridLayout · Event"]
    Features --> Loading
    Features --> Tracking
    Loading --> Tracking
    Tracking --> Core
    Loading --> Core
```

화살표는 "안다"는 뜻이다. 반대 방향으로 알릴 때는 알림을 쓴다.

| 덩어리 | 책임 | 모르는 것 |
|---|---|---|
| Core | 칸 좌표, 월드 격자, 알림과 구독 핸들 | 나머지 전부 |
| Tracking | 위치 → 중심 칸, 활성 칸 집합의 차이 계산, 알림 | 데이터, 스레드, 누가 듣는지 |
| Loading | 차이를 받아 칸 데이터를 요청·적용·해제, 낡은 결과 버리기, 준비 상태 | 기능이 데이터로 무엇을 하는지 |
| Features | 예시 기능 셋 | — |

스레드는 Loading 안의 작업 실행기에만 있다. Tracking과 Features는 스레드를 모른다.

### 부품 지도

| 덩어리 | 타입 | 책임 |
|---|---|---|
| Core | [`CellCoord`, `WorldPosition`](Source/Core/CellCoord.h) | 칸 좌표와 월드 위치, 칸 사이 거리, 해시 |
| Core | [`GridLayout`](Source/Core/GridLayout.h) | 위치 → 칸, 반경 안 칸 목록(월드 밖 제외) |
| Core | [`Event`, `Subscription`](Source/Core/Event.h) | 알림과 구독 핸들([7. 알림 수명 규칙](#7-알림-수명-규칙)) |
| Tracking | [`TrackerConfig`](Source/Tracking/TrackerConfig.h) | 두 반경과 확인 주기. 기본값 없음. `Validate()`가 잘못을 모두 돌려주고, `CorrectedConfig()`가 상태가 깨지지 않는 값으로 바로잡는다 |
| Tracking | [`CellSetDiff`](Source/Tracking/CellSetDiff.h) | 추가된 칸, 제거된 칸, 순간 이동 여부 |
| Tracking | [`CellTracker`](Source/Tracking/CellTracker.h) | 주기마다 위치를 확인해 중심 칸과 활성 칸을 갱신하고 알린다 |
| Loading | [`CellContent`](Source/Loading/CellContent.h) | 칸 하나의 데이터: 지역 이름, 배치 오브젝트 |
| Loading | [`ICellSource`](Source/Loading/ICellSource.h) | 칸 데이터를 읽는 곳(실제 게임이라면 파일) |
| Loading | [`ICellDataProvider`](Source/Loading/ICellDataProvider.h) | 요청받은 칸의 결과를 결과 대기열에 넣는다 |
| Loading | [`StreamingProvider`](Source/Loading/StreamingProvider.h) | 칸마다 작업 실행기로 읽는다 |
| Loading | [`PreloadedProvider`](Source/Loading/PreloadedProvider.h) | 만들 때 모든 칸을 읽어 두고 바로 넣는다 |
| Loading | [`IJobRunner`](Source/Loading/IJobRunner.h), [`ThreadJobRunner`](Source/Loading/ThreadJobRunner.h) | 작업을 어디서 돌릴지. 실제 구현은 작업 스레드 하나 |
| Loading | [`ResultQueue`](Source/Loading/ResultQueue.h) | 작업 스레드 → 적용 스레드 결과 대기열(뮤텍스) |
| Loading | [`CellLoader`](Source/Loading/CellLoader.h) | 요청·적용·해제, 요청 번호로 낡은 결과 버리기, 준비 상태 |
| Features | [`ObjectSpawner`](Source/Features/ObjectSpawner.h) | 칸이 적용되면 오브젝트를 만들고 해제되면 지운다 |
| Features | [`RegionWatcher`](Source/Features/RegionWatcher.h) | 중심 칸의 지역 이름이 바뀔 때만 지역 진입을 알린다 |
| Features | [`DiscoveryLog`](Source/Features/DiscoveryLog.h) | 처음 들어간 칸만 발견으로 기록한다 |
| 테스트 | [`ManualJobRunner`](Tests/ManualJobRunner.h) | 작업을 쌓아 두고 테스트가 부를 때만 돌린다 |
| 테스트 | [`FakeCellSource`](Tests/FakeCellSource.h) | 칸마다 정해진 데이터를 돌려주고 읽은 횟수를 센다 |

## 5. 기능 붙이기

기능은 추적기나 로더의 알림을 구독하는 것으로 붙는다. 추적기와 로더는 기능을 모르므로 고치지 않는다.
예시 기능 셋을 더한 커밋에서도 Tracking·Loading 코드는 한 줄도 바뀌지 않았다.

가장 작은 예가 [`DiscoveryLog`](Source/Features/DiscoveryLog.h)다. 칸 데이터가 필요 없어 추적기만 듣는다.

```cpp
class DiscoveryLog
{
public:
    explicit DiscoveryLog(CellTracker& tracker);

    // 구독 처리기가 this를 잡고 있고, 구독 핸들이 이 객체의 알림을 가리키므로 복사·이동하지 않는다.
    DiscoveryLog(const DiscoveryLog&) = delete;
    DiscoveryLog& operator=(const DiscoveryLog&) = delete;
    // ...
    [[nodiscard]] Subscription SubscribeCellDiscovered(std::function<void(CellCoord)> handler);

private:
    void OnCenterCellChanged(CellCoord center);

    Event<CellCoord> _cellDiscovered;

    std::unordered_set<CellCoord> _discoveredCells;

    Subscription _centerSubscription;
};
```

```cpp
DiscoveryLog::DiscoveryLog(CellTracker& tracker)
    : _centerSubscription(tracker.SubscribeCenterCellChanged([this](CellCoord center) { OnCenterCellChanged(center); }))
{
}
```

- 구독 핸들을 멤버로 들고 있으면, 기능 객체가 사라질 때 구독도 풀린다. 해제를 잊을 수 없다
- 핸들을 마지막 멤버로 둔다. 멤버는 선언의 역순으로 사라지므로, 처리기가 쓰는 다른 멤버보다 먼저 구독이 풀린다
- 복사를 막는다(이동도 함께 막힌다). 처리기가 `this`를 잡고 있어서, 옮기면 구독 핸들만 새 객체로 가고 처리기는 옛 객체를 부른다. 옮길 수 없음은 테스트의 `static_assert`가 고정한다
- 알림 객체(`Event`)는 private으로 두고 구독 함수만 연다. 알림은 그 클래스만 보낼 수 있다. 기능도 자기 알림(여기서는 발견)을 같은 방식으로 연다
- 칸 데이터가 필요한 기능은 로더의 `SubscribeCellApplied`·`SubscribeCellReleased`로 듣는다([`ObjectSpawner`](Source/Features/ObjectSpawner.h)). 둘 다 필요하면 둘 다 듣는다([`RegionWatcher`](Source/Features/RegionWatcher.h))

## 6. 설계 판단과 버린 안

| 판단 | 이유 | 버린 안 | 대가 |
|---|---|---|---|
| 추적기는 알리기만 하고, 로더가 구독한다 | 쓰는 쪽이 늘어도 추적기를 고치지 않는다 | 추적기가 로더를 직접 부른다 | 알림 순서와 구독 수명을 따로 지켜야 한다(7절) |
| 불러오는 반경과 유지 반경을 따로 둔다 | 경계 왕복 때 반복 로드를 막는다. 같은 왕복에서 추가 69칸 → 12칸(9절) | 반경 하나 | 유지 반경만큼 칸을 더 들고 있다 |
| 데이터 공급을 인터페이스로 뺀다 | 칸마다 비동기로 읽기와 전부 미리 읽기를 바꿔 끼운다 | 로더 안에 읽는 방식을 고정 | 간접 호출 한 단계, 파일 셋 |
| 낡은 결과는 요청 번호로 가린다 | 제거됐다 다시 추가된 칸에 옛 요청의 결과가 먼저 와도 걸러진다 | "그 칸이 아직 필요한가"만 본다 | 기다리는 칸마다 번호를 기록한다 |
| 순간 이동도 같은 차이 계산을 쓴다 | 유지 반경 안의 칸을 지우지 않는다. 가까운 순간 이동에서 9칸 대신 6칸만 요청(9절). "통째로 지우는 버그"가 구조상 생기지 않는다 | 순간 이동 때 전부 비우고 다시 불러온다 | 없음. 순간 이동 표시만 따로 붙인다 |
| 적용은 `ApplyPendingResults(maxCount)`를 부를 때만 한다 | 어느 스레드에서, 한 프레임에 몇 개를 적용할지 쓰는 쪽이 정한다. 테스트가 적용 시점을 정할 수 있다 | 작업 스레드가 끝나는 대로 콜백으로 적용 | 쓰는 쪽이 매 프레임 불러야 한다 |
| 칸 데이터는 구체 타입 `CellContent` 하나 | 템플릿 없이 읽힌다. 일반화는 "기능이 알림에 붙는 구조"로 이미 보인다 | `CellLoader<TData>` 템플릿 | 데이터 종류마다 로더를 두려면 바꿔야 한다 |
| 알림 객체는 private, 바깥에는 구독 함수만 연다 | 바깥 코드가 가짜 알림을 보내 추적기·로더 상태와 다른 알림이 나가는 일을 구조로 막는다 | 알림 객체를 public 멤버로 두고 "알림은 주인만 보낸다"를 약속으로 둔다. 또는 `Event`가 주인 타입을 받아 그 타입만 `Notify`를 부르게 한다(템플릿이 복잡해진다) | 알림마다 구독 함수가 하나씩 는다 |
| 추적기 알림 처리기 안에서 부른 `Update`·`Teleport`는 무시하고 경고를 알린다 | 그대로 처리하면 남은 처리기가 낡은 차이를 받는다. 위치는 다음 `Update`가 다시 넘겨주므로 무시해도 한 프레임 늦을 뿐이다. 프로그램을 멈출 일은 아니다 | assert로 멈춘다 / 호출을 기록해 두고 알림이 끝난 뒤 이어서 처리한다 | 무시한 이동은 한 프레임 늦게 반영된다. 이어서 처리하는 방법은 헤더 주석에 적어 두었다 |
| 로더가 알리는 중에 온 칸 집합 변경은 하던 일이 끝난 뒤 처리한다 | 적용 알림 처리기가 추적기를 움직이면, 바로 처리할 경우 알리는 중인 칸 데이터를 지우고 뒤쪽 처리기가 해제를 적용보다 먼저 받는다. 추적기와 달리 무시할 수는 없다. 변경 하나를 버리면 로더와 추적기의 칸 집합이 영영 어긋난다 | 바로 처리한다 / 무시하고 경고한다 | 변경을 복사해 대기열에 둔다 |
| 구독은 핸들이 사라지면 풀린다 | 구독 해제를 잊어 생기는 문제를 구조로 막는다 | 구독 번호를 받아 직접 해제 | 핸들을 멤버로 들고 멤버 순서에 신경 써야 한다 |
| 설정에 기본값을 두지 않는다 | 반경과 주기는 게임마다 다르다. 쓰는 쪽이 정하게 한다 | 그럴듯한 기본값 | 쓰는 쪽이 세 값을 모두 정해야 한다 |
| 작업 스레드는 `std::thread`, 소멸자에서 직접 합류 | 합류 시점이 코드에 보인다. 소멸 경로가 하나다 | `std::jthread` | 합류를 잊으면 `std::terminate`. 소멸자 하나로 막는다 |

## 7. 알림 수명 규칙

[`Event`](Source/Core/Event.h)와 [`Subscription`](Source/Core/Event.h)이 지키는 규칙이다.

| 상황 | 규칙 | 구현 |
|---|---|---|
| 구독 핸들이 사라짐 | 구독이 풀린다 | 핸들 소멸자에서 해제 |
| 발행자가 먼저 사라짐 | 핸들은 아무 일도 하지 않는다 | 구독 목록은 `shared_ptr`, 핸들은 `weak_ptr`을 잡는다 |
| 알림 도중 구독 해제 | 풀린 처리기는 같은 알림 안에서도 그 뒤로 불리지 않는다. 자기 구독을 풀어도 지금 도는 처리기는 끝까지 돈다 | 표시만 하고 알림이 끝난 뒤 목록에서 뺀다 |
| 처리기 안에서 발행자를 없앰 | 알림 자신은 끝까지 돈다. 발행자(추적기·로더)는 가정으로 막는다 | 알릴 때 구독 목록을 지역 `shared_ptr`로 붙잡는다 |
| 알림 도중 새 구독 | 다음 알림부터 불린다 | 알림을 시작할 때의 개수만 돈다. 항목을 `unique_ptr`로 잡아 목록이 다시 잡혀도 처리기 주소는 그대로다 |
| 알림 도중 같은 알림을 다시 보냄 | 허용하지 않는다 | assert |
| 알림을 보내는 쪽 | 알림을 가진 클래스만 보낸다 | 알림 객체는 private, 바깥에는 구독 함수만 |
| 호출 순서 | 구독한 순서 | 목록 순서 |
| 핸들 복사·이동 | 이동만 된다. 구독 하나에 해제하는 쪽도 하나 | 복사 생성·대입 삭제 |
| 스레드 | 한 스레드에서만 쓴다 | 잠금 없음 |

## 8. 스레드 경계

```mermaid
sequenceDiagram
    participant M as 적용 스레드
    participant W as 작업 스레드
    M->>M: CellTracker.Update → CellSetChanged
    M->>M: CellLoader가 칸마다 요청 번호를 매기고 공급자에 요청
    M->>W: StreamingProvider가 읽기 작업을 넣는다
    W->>W: ICellSource.Read(cell)
    W->>M: ResultQueue.Push(칸, 요청 번호, 데이터)
    M->>M: ApplyPendingResults: 번호가 맞으면 적용 → CellApplied, 아니면 버림
```

- `ApplyPendingResults`를 부르는 스레드가 적용 스레드다. 추적기·로더 상태·알림은 모두 그 스레드에서만 돈다
- 두 스레드가 같이 만지는 것은 셋뿐이다
  - 작업 대기열: 뮤텍스 + 조건 변수([`ThreadJobRunner`](Source/Loading/ThreadJobRunner.cpp))
  - 결과 대기열: 뮤텍스([`ResultQueue`](Source/Loading/ResultQueue.h))
  - `ICellSource`: 작업 스레드는 읽기만 하고, 그동안 다른 스레드는 바꾸지 않는다(규칙)
- 작업은 읽는 곳과 결과 대기열의 `shared_ptr`만 잡는다. 로더나 추적기를 가리키지 않는다. 로더가 먼저 사라져도 늦게 끝난 작업은 아무도 보지 않는 대기열에 넣고 끝난다
- 낡은 결과는 적용할 때 가린다. 칸이 제거되면 기다리던 요청 번호를 지우고, 다시 추가되면 새 번호를 매긴다. 번호가 다른 결과는 버린다
- `ThreadJobRunner` 소멸자는 잠금 안에서 멈춤 표시 → 깨움 → 합류 순서로 끝낸다. 남은 작업은 마치고 끝난다
- 테스트는 대부분 실제 스레드 대신 [`ManualJobRunner`](Tests/ManualJobRunner.h)로 작업 실행 순서와 적용 시점을 직접 정한다. 실제 스레드 테스트는 `WaitUntilIdle()`과 `std::latch`로 기다린다

## 9. 측정

테스트가 직접 내는 수치다. 불러오는 반경 1, 20×20칸 월드. 추가된 칸 하나가 요청 하나다.

| 시나리오 | 결과 | 테스트 |
|---|---|---|
| 옆 칸과 10번 왕복, 유지 반경 1(불러오는 반경과 같음) | 추가 69칸 | 유지 반경이 불러오는 반경과 같으면 경계를 왕복할 때마다 칸을 다시 추가한다 |
| 같은 왕복, 유지 반경 2 | 추가 12칸, 제거 0칸 | 경계를 왕복해도 칸은 한 번만 추가된다 |
| 두 칸 옆으로 순간 이동 | 추가 6칸(통째로 바꾸면 9칸), 제거 3칸 | 순간 이동도 유지 반경 안의 칸은 제거하지 않는다 |
| 멀리 순간 이동 | 추가 9칸, 제거 9칸 | 순간 이동은 주기를 기다리지 않고 바로 알린다 |

- 69 = 처음 9칸 + 이동 20번 × 한 열 3칸. 12 = 처음 9칸 + 오른쪽 열 3칸
- 로더는 요청·적용·버림·해제 횟수를 `LoaderStats`로 센다. 측정과 테스트에 쓴다
- 시간과 메모리는 재지 않았다([11. 한계](#11-한계와-다음-단계))

## 10. 테스트

```
ctest --test-dir Build -C Release --output-on-failure
```

빌드 방법은 [저장소 README](../README.md#빌드와-테스트)에 있다. 테스트 실행 파일에 `--list-tests`를 주면 모든 테스트 이름이 나온다.

| 파일 | 다루는 것 |
|---|---|
| [CellCoordTests](Tests/CellCoordTests.cpp), [GridLayoutTests](Tests/GridLayoutTests.cpp) | 칸 거리, 위치 → 칸, 월드 밖 처리, 칸 목록 순서 |
| [EventTests](Tests/EventTests.cpp) | 알림 수명 규칙(7절) |
| [TrackerConfigTests](Tests/TrackerConfigTests.cpp) | 설정 오류 |
| [CellTrackerTests](Tests/CellTrackerTests.cpp) | 주기, 차이 계산, 히스테리시스, 알림 순서, 순간 이동 |
| [ResultQueueTests](Tests/ResultQueueTests.cpp), [StreamingProviderTests](Tests/StreamingProviderTests.cpp), [PreloadedProviderTests](Tests/PreloadedProviderTests.cpp) | 결과 대기열과 두 공급자 |
| [CellLoaderTests](Tests/CellLoaderTests.cpp) | 요청·적용·해제, 낡은 결과, 적용 개수, 준비 상태, 공급자 교체 |
| [ThreadJobRunnerTests](Tests/ThreadJobRunnerTests.cpp) | 실제 작업 스레드, 합류, 로더가 먼저 사라질 때 |
| [ObjectSpawnerTests](Tests/ObjectSpawnerTests.cpp), [RegionWatcherTests](Tests/RegionWatcherTests.cpp), [DiscoveryLogTests](Tests/DiscoveryLogTests.cpp) | 기능 셋 |
| [BuildConfigTests](Tests/BuildConfigTests.cpp) | 소스와 문자열이 UTF-8로 컴파일되는지 |

- 테스트에 `sleep`이 없다. 시간은 `Update`에 넘기는 경과 시간으로, 작업은 `ManualJobRunner`로 진행시킨다
- 몇몇 테스트는 일부러 버그를 넣어 실제로 실패하는지 확인했다
  - 유지 반경을 무시하게 바꾸기
  - 요청 번호 대신 "칸이 아직 필요한가"로 가리기
  - 작업 스레드 소멸자가 남은 작업을 버리게 바꾸기
  - 지역 판정이 이전에 기다리던 칸을 버리지 않게 바꾸기
- 테스트 데이터는 지역 이름에 데이터 판 번호를 붙일 수 있다. 옛 요청과 새 요청이 같은 데이터를 돌려주면 낡은 결과를 적용해도 테스트가 알아채지 못하기 때문이다

## 11. 한계와 다음 단계

특정 코드에 묶인 한계는 그 함수 주석에 "가정 / 어기면 / 필요해지면"으로 적었다. 문제를 따라 들어온 사람이 그 자리에서 만나게 하려고. 여기에는 목록만 둔다.

| 한계 | 어기면 | 적어 둔 곳 |
|---|---|---|
| 추적기의 알림 처리기 안에서 `Update`·`Teleport`를 부르지 않는다 | 호출을 무시하고 경고를 알린다. 다음 `Update`가 바로 확인한다 | [`CellTracker::Update`](Source/Tracking/CellTracker.h) |
| 로더의 적용·해제·준비 완료 알림 처리기 안에서 `ApplyPendingResults`를 부르지 않는다 | 호출을 무시하고 경고를 알린다. 남은 결과는 다음 호출에서 적용된다 | [`CellLoader::ApplyPendingResults`](Source/Loading/CellLoader.h) |
| 로더는 추적기가 첫 위치를 받기 전에 만든다 | 이미 활성인 칸은 요청하지 않는다. 데이터가 없어도 `IsReady()`가 true다 | [`CellLoader`](Source/Loading/CellLoader.h) |
| 로더의 알림 처리기 안에서 추적기를 움직인 직후에는 `IsReady()`로 판단하지 않는다 | 그 변경이 반영되지 않은 값을 돌려준다. 새 칸 데이터가 없어도 true일 수 있다 | [`CellLoader::IsReady`](Source/Loading/CellLoader.h) |
| 경고 처리기 안에서 경고를 낸 객체를 다시 부르지 않는다 | `Event`의 assert | [`CellTracker::SubscribeWarning`](Source/Tracking/CellTracker.h), [`CellLoader::SubscribeWarning`](Source/Loading/CellLoader.h) |
| 격자의 칸 수는 1 이상, 칸 크기는 0보다 크다 | 정의되지 않은 동작. Debug에서는 assert, 바로잡을 안전한 값이 없다 | [`GridLayout`](Source/Core/GridLayout.h) |
| 격자에서 칸을 찾는 위치에 NaN이 없다 | 정의되지 않은 동작. Debug에서는 assert. 추적기는 미리 걸러 경고로 알린다 | [`GridLayout::ToCell`](Source/Core/GridLayout.h) |
| 작업 실행기를 없앨 때 남은 작업은 짧고, 멈추는 중에 새 작업을 넣지 않는다 | 종료가 늦어지거나, 작업이 계속 작업을 넣으면 끝나지 않는다 | [`ThreadJobRunner`](Source/Loading/ThreadJobRunner.h) |
| 칸 데이터 읽기는 늘 성공한다 | 빈 데이터를 그대로 적용한다 | [`ICellSource::Read`](Source/Loading/ICellSource.h) |
| 오브젝트 생성기는 로더가 칸을 적용하기 전에 만든다 | 이미 적용된 칸의 오브젝트는 만들지 않는다 | [`ObjectSpawner`](Source/Features/ObjectSpawner.h) |
| 지역 감시자는 로더보다 먼저 사라지고, 추적기가 첫 위치를 받기 전에 만든다 | 해제된 로더를 읽는다 / 다음 중심 칸 변경 전까지 지역이 비어 있다 | [`RegionWatcher`](Source/Features/RegionWatcher.h) |
| 모든 칸에 지역 이름이 있다 | 빈 이름을 지역 하나로 보고 진입을 알린다 | [`RegionWatcher::Judge`](Source/Features/RegionWatcher.h) |
| 데이터가 이미 있는 칸으로 들어선 지역 진입의 처리기 안에서는 추적기를 움직이지 않는다 | `Update`·`Teleport`를 무시하고 경고를 알린다. 다음 `Update` 때 목적지를 넘겨야 옮겨진다 | [`RegionWatcher::SubscribeRegionEntered`](Source/Features/RegionWatcher.h) |
| 지역 진입 처리기들이 지역을 서로 번갈아 바꾸지 않는다 | 두 지역의 데이터가 이미 적용되어 있으면 알림이 끝나지 않는다 | [`RegionWatcher::SubscribeRegionEntered`](Source/Features/RegionWatcher.h) |
| 발견 기록은 추적기가 첫 위치를 받기 전에 만든다 | 지금 중심 칸은 다시 들어올 때까지 기록하지 않는다 | [`DiscoveryLog`](Source/Features/DiscoveryLog.h) |
| 확인 주기 동안 한 칸 넘게 움직이지 않는다 | 건너뛴 칸은 발견으로 기록하지 않는다 | [`DiscoveryLog`](Source/Features/DiscoveryLog.h) |
| 미리 읽기 공급자는 추적기와 같은 격자를 받는다 | 격자 밖 칸은 빈 데이터를 적용한다. Debug에서는 assert | [`PreloadedProvider`](Source/Loading/PreloadedProvider.h) |
| 알림은 한 스레드에서만 쓴다 | 데이터 경쟁. 막는 장치 없음 | [`Event`](Source/Core/Event.h) |
| 알림 처리기 안에서 발행자(추적기·로더)를 없애지 않는다 | 알림이 돌아온 뒤 발행자가 해제된 멤버를 쓴다 | [`Event`](Source/Core/Event.h), [`CellTracker`](Source/Tracking/CellTracker.h), [`CellLoader`](Source/Loading/CellLoader.h) |

프로젝트 전체에 걸친 한계는 여기에 적는다.

- **데이터 경쟁이 없음을 증명하지 못한다.** 공유 지점을 셋으로 줄였을 뿐이다. CI의 ThreadSanitizer 빌드도 테스트가 지나간 경로의 경쟁만 잡는다
- **시간과 메모리를 재지 않았다.** 다음 단계는 한 프레임 적용 시간 측정과 그에 맞춘 적용 개수 예산, 칸 크기·반경별 로드 횟수·메모리 비교표다
- **2차원 정사각형 격자만 다룬다.** 높이가 있는 월드나 칸 크기가 다른 영역은 다루지 않는다
