cmake_minimum_required(VERSION 3.21)
project(CarSleep LANGUAGES CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "CarSleep (ViceHook plugin) must be built for x64")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/sdk" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")
set(CARSLEEP_DEPLOY_DIR "" CACHE PATH "Optional target folder to copy CarSleep.asi after build")

add_library(CarSleep SHARED
    src/Logger.h
    src/Logger.cpp
    src/Localization.h
    src/Localization.cpp
    src/GameBridge.h
    src/GameBridge.cpp
    src/CarSleepMod.h
    src/CarSleepMod.cpp
    src/Main.cpp
)

set_target_properties(CarSleep PROPERTIES
    OUTPUT_NAME "CarSleep"
    PREFIX ""
    SUFFIX ".asi"
)

target_include_directories(CarSleep PRIVATE
    "${VICEHOOK_SDK}/inc"
    "${CMAKE_SOURCE_DIR}/src"
)

target_link_libraries(CarSleep PRIVATE
    "${VICEHOOK_SDK}/lib/ViceHook.lib"
)

target_compile_definitions(CarSleep PRIVATE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    UNICODE
    _UNICODE
)

if(MSVC)
    target_compile_options(CarSleep PRIVATE /W4 /WX /utf-8)
endif()

if(CARSLEEP_DEPLOY_DIR)
    add_custom_command(TARGET CarSleep POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CARSLEEP_DEPLOY_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "$<TARGET_FILE:CarSleep>" "${CARSLEEP_DEPLOY_DIR}/CarSleep.asi"
        COMMENT "Deploying CarSleep.asi to ${CARSLEEP_DEPLOY_DIR}"
    )
endif()
