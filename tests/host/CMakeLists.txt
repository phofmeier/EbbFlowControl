cmake_minimum_required(VERSION 3.24)
project(EbbFlowControlHostTests LANGUAGES C)

include(FetchContent)
enable_testing()

FetchContent_Declare(unity
    URL https://codeload.github.com/ThrowTheSwitch/Unity/tar.gz/refs/tags/v2.6.1
    URL_HASH SHA256=b41a66d45a6b99758fb3202ace6178177014d52fc524bf1f72687d93e9867292
)
FetchContent_MakeAvailable(unity)

set(pump_control_dir "${CMAKE_CURRENT_LIST_DIR}/../../components/pump_control")
add_executable(test_pump_schedule
    test_pump_schedule.c
    "${pump_control_dir}/pump_schedule.c"
)
target_include_directories(test_pump_schedule PRIVATE "${pump_control_dir}")
target_link_libraries(test_pump_schedule PRIVATE unity::framework)
set_target_properties(test_pump_schedule PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    C_EXTENSIONS OFF
)
add_test(NAME pump_schedule COMMAND test_pump_schedule)
