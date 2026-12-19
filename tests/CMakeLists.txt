find_package(GTest CONFIG QUIET)

if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(shake_cursor_tests
    MouseMovementEventTests.cpp
    InputAbstractionTests.cpp
    MicroBinBufferTests.cpp
    ShakeDetectorTests.cpp
    OverlayAnimationTests.cpp
    CursorVisibilityTests.cpp
    UserSettingsTests.cpp
    Phase7HardeningTests.cpp
)

target_link_libraries(shake_cursor_tests PRIVATE
    shake_input_core
    shake_detection
    shake_overlay_core
    shake_config
    GTest::gtest_main
)

shakecursor_apply_warnings(shake_cursor_tests)

include(GoogleTest)
gtest_discover_tests(shake_cursor_tests)
