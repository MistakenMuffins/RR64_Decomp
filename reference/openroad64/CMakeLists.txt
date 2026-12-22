cmake_minimum_required(VERSION 3.20)
project(OpenRoad64 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Hand-written, platform-independent game code. No generated or ROM-derived
# sources belong here: build/m2c drafts are reference material only.
file(GLOB_RECURSE OPENROAD64_GAME_SOURCES CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/src/game/*.cpp)

add_library(openroad64_game STATIC ${OPENROAD64_GAME_SOURCES})
target_include_directories(openroad64_game PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(MSVC)
    target_compile_options(openroad64_game PRIVATE /W4)
else()
    target_compile_options(openroad64_game PRIVATE -Wall -Wextra)
endif()

# Platform layer (window, input, audio, renderer) is added later under src/port.
