# Angel for otok (build.lua runs it from recipe/linux/angel in the tool slice, with the option angel; the checkout as
# SONIA_SOURCE): the static libraries sonia-prime-lib and sonia-prime of the checkout's projects/cmake (with Lua, net and
# SSL), and the program angel linked statically against them and the dependencies, which build.lua gives as
# ANGEL_DEP_<NAME>_INCLUDE, ANGEL_DEP_<NAME>_LIBRARIES and ANGEL_DEP_<NAME>_DEFINES.
cmake_minimum_required(VERSION 3.25)
project(angel LANGUAGES C CXX ASM)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(S ${SONIA_SOURCE})
set(PROJECT_HOME ${S})
set(SONIA_HOME ${S})
set(COMMON_INCLUDE ${S}/projects/cmake/angel/common.cmake)
set(LIBRARY_TYPE STATIC)

find_package(Threads REQUIRED)

# every dependency in one interface target; their static archives in one group, so that their order does not matter
set(_includes)
set(_defines)
set(_libraries)
foreach(_name BOOST NUMETRON DATAFORGE LEXERTL OPENSSL LUA LZMA ZLIB BZIP2)
    list(APPEND _includes ${ANGEL_DEP_${_name}_INCLUDE})
    list(APPEND _defines ${ANGEL_DEP_${_name}_DEFINES})
    list(APPEND _libraries ${ANGEL_DEP_${_name}_LIBRARIES})
endforeach()
list(REMOVE_DUPLICATES _includes)
list(REMOVE_DUPLICATES _defines)
list(REMOVE_DUPLICATES _libraries)

include_directories(${S} ${_includes})
add_compile_definitions(SONIA_PRIME_STATIC ${_defines})

add_library(angel_dependencies INTERFACE)
target_link_libraries(angel_dependencies INTERFACE
    -Wl,--start-group ${_libraries} -Wl,--end-group Threads::Threads ${CMAKE_DL_LIBS})

# the targets and variables projects/cmake/sonia-prime*/CMakeLists.txt link; the dependencies come through numetron
add_library(numetron INTERFACE)
target_link_libraries(numetron INTERFACE angel_dependencies)
add_library(dataforge INTERFACE)
add_library(lexertl INTERFACE)
set(Boost_INCLUDE_DIRS ${ANGEL_DEP_BOOST_INCLUDE})
foreach(_variable ZLIB BZLIB LIBLZMA OPENSSL LUALIB BOOST_LOG_SETUP BOOST_LOG BOOST_SERIALIZATION BOOST_FILESYSTEM
        BOOST_THREAD BOOST_PROGRAM_OPTIONS BOOST_CONTEXT BOOST_REGEX BOOST_RANDOM BOOST_STACKTRACE)
    set(${_variable})
endforeach()
set(PLATFORM_LIBS angel_dependencies)

add_subdirectory(${S}/projects/cmake/sonia-prime-lib ${CMAKE_BINARY_DIR}/sonia-prime-lib)
add_subdirectory(${S}/projects/cmake/sonia-prime ${CMAKE_BINARY_DIR}/sonia-prime)

add_executable(angel ${S}/applied/linux_console.cpp ${S}/applied/scoped_services.cpp)
# sonia-prime-lib goes after sonia-prime, its dependent; the group makes the remaining cross references safe
target_link_libraries(angel PRIVATE "$<LINK_GROUP:RESCAN,sonia-prime,sonia-prime-lib>" angel_dependencies)
target_compile_options(angel PRIVATE -Ulinux -Wno-deprecated-declarations)
target_link_options(angel PRIVATE -static-libstdc++ -static-libgcc)

install(TARGETS angel RUNTIME DESTINATION bin)
