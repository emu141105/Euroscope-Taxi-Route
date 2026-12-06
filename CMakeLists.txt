cmake_minimum_required(VERSION 3.20)
project(TaxiRoute VERSION 1.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(taxi_route_store STATIC route_store.cpp taxi_command.cpp)
target_include_directories(taxi_route_store PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")

if(WIN32)
    if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
        message(FATAL_ERROR "EuroScope needs a 32-bit Win32 build. Use -A Win32.")
    endif()

    set(EUROSCOPE_SDK_DIR "" CACHE PATH "Directory containing EuroScopePlugIn.h and EuroScopePlugInDll.lib")
    find_path(EUROSCOPE_INCLUDE_DIR NAMES EuroScopePlugIn.h
              HINTS "${EUROSCOPE_SDK_DIR}" PATH_SUFFIXES include)
    find_library(EUROSCOPE_LIBRARY NAMES EuroScopePlugInDll
                 HINTS "${EUROSCOPE_SDK_DIR}" PATH_SUFFIXES lib)
    if(NOT EUROSCOPE_INCLUDE_DIR OR NOT EUROSCOPE_LIBRARY)
        message(FATAL_ERROR "Missing EuroScope SDK: specify -DEUROSCOPE_SDK_DIR=path-to-header-and-lib")
    endif()

    add_library(TaxiRoute SHARED TaxiRoutePlugin.cpp)
    target_include_directories(TaxiRoute PRIVATE "${EUROSCOPE_INCLUDE_DIR}")
    target_link_libraries(TaxiRoute PRIVATE taxi_route_store "${EUROSCOPE_LIBRARY}")
    set_target_properties(TaxiRoute PROPERTIES PREFIX "" OUTPUT_NAME "TaxiRoute")
    if(MSVC)
        target_compile_options(TaxiRoute PRIVATE /W4 /EHsc)
    endif()
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(taxi_route_tests tests/route_store_test.cpp)
    target_link_libraries(taxi_route_tests PRIVATE taxi_route_store)
    add_test(NAME TaxiRoutePersistence COMMAND taxi_route_tests)

    add_executable(taxi_command_tests tests/taxi_command_test.cpp)
    target_link_libraries(taxi_command_tests PRIVATE taxi_route_store)
    add_test(NAME TaxiRouteCommandParsing COMMAND taxi_command_tests)

    # assert() must remain active in test builds, even under Release /DNDEBUG.
    foreach(test_name IN ITEMS taxi_route_tests taxi_command_tests)
        if(MSVC)
            target_compile_options(${test_name} PRIVATE /UNDEBUG)
        else()
            target_compile_options(${test_name} PRIVATE -UNDEBUG)
        endif()
    endforeach()
endif()
