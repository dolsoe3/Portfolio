add_library(CellTracking
    Source/Core/CellCoord.h
    Source/Core/Event.h
    Source/Core/GridLayout.h
    Source/Core/GridLayout.cpp
    Source/Tracking/CellSetDiff.h
    Source/Tracking/CellTracker.h
    Source/Tracking/CellTracker.cpp
    Source/Tracking/TrackerConfig.h
    Source/Tracking/TrackerConfig.cpp
    Source/Loading/CellContent.h
    Source/Loading/CellLoader.h
    Source/Loading/CellLoader.cpp
    Source/Loading/ICellDataProvider.h
    Source/Loading/ICellSource.h
    Source/Loading/IJobRunner.h
    Source/Loading/PreloadedProvider.h
    Source/Loading/PreloadedProvider.cpp
    Source/Loading/ResultQueue.h
    Source/Loading/StreamingProvider.h
    Source/Loading/StreamingProvider.cpp
    Source/Loading/ThreadJobRunner.h
    Source/Loading/ThreadJobRunner.cpp
    Source/Features/DiscoveryLog.h
    Source/Features/DiscoveryLog.cpp
    Source/Features/ObjectSpawner.h
    Source/Features/ObjectSpawner.cpp
    Source/Features/RegionWatcher.h
    Source/Features/RegionWatcher.cpp
)
target_include_directories(CellTracking PUBLIC Source)
# ThreadJobRunner가 std::thread를 쓴다. 플랫폼에 맞는 스레드 라이브러리를 붙인다.
find_package(Threads REQUIRED)
target_link_libraries(CellTracking PUBLIC Threads::Threads PRIVATE CT_CompileOptions)

add_executable(CellTrackingTests
    Tests/TestMain.cpp
    Tests/TestPrinters.h
    Tests/TestWorld.h
    Tests/FakeCellSource.h
    Tests/ManualJobRunner.h
    Tests/StreamingWorld.h
    Tests/BuildConfigTests.cpp
    Tests/CellCoordTests.cpp
    Tests/CellLoaderTests.cpp
    Tests/CellTrackerTests.cpp
    Tests/DiscoveryLogTests.cpp
    Tests/EventTests.cpp
    Tests/GridLayoutTests.cpp
    Tests/ObjectSpawnerTests.cpp
    Tests/PreloadedProviderTests.cpp
    Tests/RegionWatcherTests.cpp
    Tests/ResultQueueTests.cpp
    Tests/StreamingProviderTests.cpp
    Tests/ThreadJobRunnerTests.cpp
    Tests/TrackerConfigTests.cpp
)
if (WIN32)
    target_sources(CellTrackingTests PRIVATE ${PROJECT_SOURCE_DIR}/CMake/Utf8CodePage.manifest)
    target_compile_definitions(CellTrackingTests PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX)
endif ()
target_link_libraries(CellTrackingTests PRIVATE CellTracking CT_CompileOptions Catch2::Catch2)

# 테스트 실행 파일 하나를 CTest 테스트 하나로 등록한다.
# catch_discover_tests는 Windows에서 한국어 테스트 이름이 든 목록을 시스템 코드 페이지로 읽다가 깨진다.
add_test(NAME CellTrackingTests COMMAND CellTrackingTests --order lex)
# 동시성 코드가 틀리면 실패 대신 멈출 수 있다. 전체가 1초 안에 끝나므로 넉넉히 잡아 멈춤을 실패로 바꾼다.
set_tests_properties(CellTrackingTests PROPERTIES TIMEOUT 120)
