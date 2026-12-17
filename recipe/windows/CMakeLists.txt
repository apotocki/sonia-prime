# The core of sonia-prime for otok (build.lua runs it from the recipe's directory, the checkout as SONIA_SOURCE): the
# static library sonia-prime of fibers, services, logging, invocation, JSON and MVVM, which needs Boost alone besides
# the headers of numetron and dataforge; lua, net, ssl and the services built on them are not in it. The same file in
# recipe/windows, recipe/linux, recipe/android and recipe/apple: keep them identical.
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
# the checkout's root for build_config.hpp (bundle.cpp, environment.cpp), lexertl14 for the JSON parser; the
# dependencies' headers (Boost, numetron, dataforge) from build.lua
target_include_directories(sonia-prime PRIVATE ${S} ${S}/third_party/lexertl14/include ${SONIA_DEPENDENCY_INCLUDES})
target_compile_definitions(sonia-prime PRIVATE SONIA_PRIME_STATIC SONIA_NO_PRIME_BUNDLE)
if (MSVC)
    # Boost's libraries are the consumer's to link (the products of its recipe), not auto-linked by name
    target_compile_definitions(sonia-prime PRIVATE BOOST_NO_USER_CONFIG BOOST_ALL_NO_LIB
        _SILENCE_CXX23_DENORM_DEPRECATION_WARNING _SILENCE_CXX23_ALIGNED_STORAGE_DEPRECATION_WARNING)
    target_compile_options(sonia-prime PRIVATE /bigobj /Zc:__cplusplus /Zc:preprocessor)
elseif (APPLE)
    target_compile_definitions(sonia-prime PRIVATE BOOST_STACKTRACE_GNU_SOURCE_NOT_REQUIRED)
    target_compile_options(sonia-prime PRIVATE -fblocks)
endif()

install(TARGETS sonia-prime ARCHIVE DESTINATION lib)
