add_executable(ecs_bench bench_ecs.cpp)
target_link_libraries(ecs_bench PRIVATE ecs_dev benchmark::benchmark_main)
