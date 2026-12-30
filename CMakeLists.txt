cmake_minimum_required(VERSION 3.21)
project(CarSleep LANGUAGES C CXX)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR "CarSleep (ViceHook plugin) must be built for x64")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(VICEHOOK_SDK "${CMAKE_SOURCE_DIR}/sdk" CACHE PATH "ViceHook SDK folder (inc/ and lib/)")
set(CARSLEEP_DEPLOY_DIR "" CACHE PATH "Optional target folder to copy CarSleep.asi after build")

# MinHook 1.3.4, linked in. Its own CMakeLists.txt is not used: SOURCE_SUBDIR names a folder it does not have.
include(FetchContent)
FetchContent_Declare(minhook
    GIT_REPOSITORY https://github.com/TsudaKageyu/minhook.git
    GIT_TAG c3fcafdc10146beb5919319d0683e44e3c30d537
    SOURCE_SUBDIR none
)
FetchContent_MakeAvailable(minhook)
add_library(MinHook STATIC
    "${minhook_SOURCE_DIR}/src/buffer.c"
    "${minhook_SOURCE_DIR}/src/hook.c"
    "${minhook_SOURCE_DIR}/src/trampoline.c"
    "${minhook_SOURCE_DIR}/src/hde/hde64.c"
)
target_include_directories(MinHook PUBLIC "${minhook_SOURCE_DIR}/include")

add_library(CarSleep SHARED
    src/Logger.h
    src/Logger.cpp
    src/Localization.h
    src/Localization.cpp
    src/ButtonIcons.h
    src/ButtonIcons.cpp
    src/PadGate.h
    src/PadGate.cpp
    src/PromptSight.h
    src/PromptSight.cpp
    src/RestRecord.h
    src/RestRecord.cpp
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
    gdi32
    MinHook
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
