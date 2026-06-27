cmake_minimum_required(VERSION 3.12)
project(GameServerLoadSimulator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Create include directories
include_directories(${PROJECT_SOURCE_DIR}/include)

# Compile flags
if(MSVC)
    add_compile_options(/W4 /WX /EHsc)
else()
    add_compile_options(-Wall -Wextra -Werror -pedantic)
endif()

# Source files
set(SOURCES
    src/main.cpp
    src/Logger.cpp
    src/Utils.cpp
    src/ThreadPool.cpp
    src/MetricsCollector.cpp
    src/ReportGenerator.cpp
    src/Server.cpp
    src/ClientSimulator.cpp
)

# Header files (for IDE visibility)
set(HEADERS
    include/Config.h
    include/Logger.h
    include/Utils.h
    include/ThreadPool.h
    include/MetricsCollector.h
    include/ReportGenerator.h
    include/Server.h
    include/ClientSimulator.h
)

# Define executable
add_executable(LoadSimulator ${SOURCES} ${HEADERS})

# Link Libraries
if(WIN32)
    target_link_libraries(LoadSimulator PRIVATE ws2_32)
else()
    target_link_libraries(LoadSimulator PRIVATE pthread)
endif()

# Output directories
set_target_properties(LoadSimulator PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin"
)
