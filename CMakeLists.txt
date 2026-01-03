cmake_minimum_required(VERSION 3.16)
project(vtf2png VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Add GLM
add_subdirectory(external/glm)

# Create the executable
add_executable(vtf2png
    src/main.cpp
    src/vtf.cpp
    src/dxt.cpp
)

# Include directories
target_include_directories(vtf2png PRIVATE
    ${CMAKE_SOURCE_DIR}/external/stb
    ${CMAKE_SOURCE_DIR}/src
)

# Link libraries
target_link_libraries(vtf2png PRIVATE glm::glm)

# Compiler warnings
if(MSVC)
    target_compile_options(vtf2png PRIVATE /W4)
else()
    target_compile_options(vtf2png PRIVATE -Wall -Wextra -pedantic)
endif()
