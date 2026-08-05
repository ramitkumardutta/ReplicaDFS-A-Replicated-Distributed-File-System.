cmake_minimum_required(VERSION 3.16)
project(DistributedFS LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(metadata_server metadata_server/metadata_server.cpp)
add_executable(storage_node storage_node/storage_node.cpp)
add_executable(dfs_client client/client.cpp)

target_include_directories(metadata_server PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(storage_node PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(dfs_client PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

if(WIN32)
  target_link_libraries(metadata_server PRIVATE ws2_32)
  target_link_libraries(storage_node PRIVATE ws2_32)
  target_link_libraries(dfs_client PRIVATE ws2_32)
endif()
