# The core of sonia-prime for otok (build.lua runs it from the recipe's directory, the checkout as SONIA_SOURCE): the
# static library sonia-prime of fibers, services, logging, invocation, JSON and MVVM, which needs Boost alone besides
# the headers of numetron and dataforge; lua, net, ssl and the services built on them are not in it. Beside it the
# static libraries sonia-prime-tests, the Boost.Test runner of sonia's tests (applied/tests_external.cpp), and
# sonia-prime-tests-main, its main (applied/tests_main.cpp).
# The same file in recipe/windows, recipe/linux, recipe/android and recipe/apple: keep them identical.
cmake_minimum_required(VERSION 3.25)
project(sonia-prime LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if (NOT CMAKE_CXX_STANDARD)
    set(CMAKE_CXX_STANDARD 23)
endif()

set(S ${SONIA_SOURCE})

set(SOURCES
    ${S}/applied/scoped_services.cpp
    ${S}/sonia/fibers/algo/algorithm.cpp
    ${S}/sonia/fibers/algo/round_robin.cpp
    ${S}/sonia/fibers/barrier.cpp
    ${S}/sonia/fibers/condition_variable.cpp
    ${S}/sonia/fibers/context.cpp
    ${S}/sonia/fibers/context_shared.cpp
    ${S}/sonia/fibers/default_stack.cpp
    ${S}/sonia/fibers/fiber.cpp
    ${S}/sonia/fibers/future.cpp
    ${S}/sonia/fibers/mutex.cpp
    ${S}/sonia/fibers/postponer.cpp
    ${S}/sonia/fibers/scheduler.cpp
    ${S}/sonia/logger/logger.cpp
    ${S}/sonia/services/basic_service_factory.cpp
    ${S}/sonia/services/bundle.cpp
    ${S}/sonia/services/durable_type_registry.cpp
    ${S}/sonia/services/environment.cpp
    ${S}/sonia/services/local_service_registry.cpp
    ${S}/sonia/services/local_type_registry.cpp
    ${S}/sonia/services/multimethod_registry.cpp
    ${S}/sonia/services/services.cpp
    ${S}/sonia/services/services_host.cpp
    ${S}/sonia/services/service_locator.cpp
    ${S}/sonia/services/singleton_locator.cpp
    ${S}/sonia/utility/assert_handler.cpp
    ${S}/sonia/utility/file_persister.cpp
    ${S}/sonia/utility/invocation/invocable.cpp
    ${S}/sonia/utility/invocation/invocation.cpp
    ${S}/sonia/utility/invocation/value_decoder.cpp
    ${S}/sonia/utility/invocation/value_encoder.cpp
    ${S}/sonia/utility/iterators/file_region_iterator.cpp
    ${S}/sonia/utility/json/json_value.cpp
    ${S}/sonia/utility/parsers/json/json_model.cpp
    ${S}/sonia/utility/mvvm/view_model.cpp
)
if (WIN32)
    list(APPEND SOURCES
        ${S}/sonia/sal/windows_sal.cpp
        ${S}/sonia/sys/windows/thread_pool.cpp
        ${S}/sonia/sys/windows/thread_pool_api.cpp
        ${S}/sonia/sys/windows/windows.cpp
    )
elseif (APPLE)
    list(APPEND SOURCES ${S}/sonia/sal/posix_sal.cpp ${S}/sonia/sys/posix/posix.cpp ${S}/sonia/sys/macos/dispatch.cpp)
else()
    # Linux and Android
    list(APPEND SOURCES
        ${S}/sonia/sal/posix_sal.cpp
        ${S}/sonia/sys/posix/posix.cpp
        ${S}/sonia/sys/linux/signals.cpp
        ${S}/sonia/sys/linux/linux_timer.cpp
        ${S}/sonia/sys/linux/signals_api.cpp
    )
endif()

add_library(sonia-prime STATIC ${SOURCES})
set(TARGETS sonia-prime)
# no tests runner on Apple (recipe/apple/recipe.toml): its symbols meet those of Boost.Test's own libraries in an app
if (NOT APPLE)
    add_library(sonia-prime-tests STATIC ${S}/applied/tests_external.cpp)
    add_library(sonia-prime-tests-main STATIC ${S}/applied/tests_main.cpp)
    # the test cases register themselves (BOOST_AUTO_TEST_CASE): no all_tests_registrar() of the consumer's
    target_compile_definitions(sonia-prime-tests PRIVATE AUTO_TEST_REGISTRATION)
    list(APPEND TARGETS sonia-prime-tests sonia-prime-tests-main)
endif()
foreach (target ${TARGETS})
    # the checkout's root for build_config.hpp (bundle.cpp, environment.cpp); the dependencies' headers (Boost,
    # numetron, dataforge, lexertl for the JSON parser) from build.lua
    target_include_directories(${target} PRIVATE ${S} ${SONIA_DEPENDENCY_INCLUDES})
    target_compile_definitions(${target} PRIVATE SONIA_PRIME_STATIC SONIA_NO_PRIME_BUNDLE)
    # Boost's DLLs and shared libraries: their names and namespaces differ from the static ones' (Boost.Log's v2_mt
    # against v2s_mt), so the code must be compiled for the Boost it is linked with (build.lua: SONIA_BOOST_DYNAMIC)
    if (SONIA_BOOST_DYNAMIC)
        target_compile_definitions(${target} PRIVATE BOOST_ALL_DYN_LINK)
    endif()
    if (MSVC)
        # Boost's libraries are the consumer's to link (the products of its recipe), not auto-linked by name
        target_compile_definitions(${target} PRIVATE BOOST_NO_USER_CONFIG BOOST_ALL_NO_LIB
            _SILENCE_CXX23_DENORM_DEPRECATION_WARNING _SILENCE_CXX23_ALIGNED_STORAGE_DEPRECATION_WARNING)
        target_compile_options(${target} PRIVATE /bigobj /Zc:__cplusplus /Zc:preprocessor)
    elseif (APPLE)
        target_compile_definitions(${target} PRIVATE BOOST_STACKTRACE_GNU_SOURCE_NOT_REQUIRED)
        target_compile_options(${target} PRIVATE -fblocks)
    endif()
endforeach()

install(TARGETS ${TARGETS} ARCHIVE DESTINATION lib)
