
add_subdirectory(sqlite3)

add_library(sqldb INTERFACE)
target_link_libraries(sqldb INTERFACE sqlite3)
target_include_directories(sqldb INTERFACE ${CMAKE_CURRENT_SOURCE_DIR})
