include(GoogleTest)

add_executable(ecs_tests
    test_random.cpp
    test_registry.cpp
    test_storage.cpp
    test_view.cpp)
target_link_libraries(ecs_tests PRIVATE ecs_dev GTest::gtest_main)

gtest_discover_tests(ecs_tests PROPERTIES TIMEOUT 30)
