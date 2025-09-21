cmake_minimum_required(VERSION 3.10.0)
project(depgraph VERSION 0.1.0 LANGUAGES C CXX)

add_subdirectory(database)
add_subdirectory(third-party)

add_executable(db db.cpp)
target_link_libraries(db sqldb)

add_executable(depgraph main.cpp)
target_link_libraries(depgraph sqldb)

add_executable(rand-graph rand-graph.cpp)
target_link_libraries(rand-graph sqldb)

add_executable(decomp decomp.cpp)
add_executable(depgraph3 main-graph.cpp compressed_reachability.cpp)

add_executable(file-index file-index.cpp)
target_link_libraries(file-index sqldb unordered_dense)

add_executable(string-storage string_storage.cpp)
target_link_libraries(string-storage sqldb unordered_dense)
