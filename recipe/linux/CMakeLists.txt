# The core of sonia-prime for otok (build.lua runs it from the recipe's directory, the checkout as SONIA_SOURCE): the
# static library sonia-prime of fibers, services, logging, invocation, JSON and MVVM, which needs Boost alone besides
# the headers of numetron and dataforge, and the parts of SONIA_FEATURES (the option features of recipe.toml, checked by
# build.lua) with the headers of their dependencies (SONIA_FEATURE_INCLUDES; their defines are in the toolchain's
# flags). A part left out is compiled out of the rest by its SONIA_NO_* (prime_bundle.cpp installs only the services
# there are), as the NO_* switches of projects/cmake do; the headers do not depend on them. On Windows the core is two
# libraries, as the workspace's projects/vs builds it: sonia-prime, what the modules of a process share (the service
# locator, the environment and its services, invocation, the fibers' shared context), and sonia-prime-lib, the rest,
# which every module links itself; with SONIA_DYNAMIC (build.lua: the dynamic linkage) sonia-prime is sonia-prime.dll,
# which an executable and its DLLs share. Beside them the static libraries sonia-prime-tests, the Boost.Test runner of
# sonia's tests (applied/tests_external.cpp), and sonia-prime-tests-main, its main (applied/tests_main.cpp). With
# SONIA_ANGEL (build.lua: the tool slice with the option angel) also the program angel, the console host of the services
# (applied/*_console.cpp), linked with the static libraries of the core and of the dependencies.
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
    if (ANDROID)
        # the JNI invocation of the Java side and the logcat sink
        list(APPEND SOURCES
            ${S}/sonia/java/jni_env.cpp
            ${S}/sonia/utility/invocation/jni_decoder.cpp
            ${S}/sonia/utility/invocation/jni_encoder.cpp
            ${S}/sonia/utility/invocation/jni_invoker.cpp
            ${S}/sonia/logger/android_sink.cpp
        )
    endif()
endif()

# the features: each adds its sources, or defines its SONIA_NO_* when left out
set(FEATURE_DEFINES)
macro(sonia_feature name no_define)
    if ("${name}" IN_LIST SONIA_FEATURES)
        list(APPEND SOURCES ${ARGN})
    elseif (NOT "${no_define}" STREQUAL "")
        list(APPEND FEATURE_DEFINES ${no_define})
    endif()
endmacro()

# services: the prime bundle (prime_bundle.cpp) with the scheduler and auth services, the schedulers, parameters,
# files and the free space of a volume (sal of the platform)
if (WIN32)
    set(_platform_services ${S}/sonia/sys/windows/path.cpp)
elseif (APPLE)
    set(_platform_services ${S}/sonia/sal/macos_sal.cpp)
else()
    set(_platform_services ${S}/sonia/sal/linux_sal.cpp)
endif()
sonia_feature(services SONIA_NO_PRIME_BUNDLE
    ${S}/sonia/services/prime_bundle.cpp
    ${S}/sonia/services/scheduler/basic_scheduler.cpp
    ${S}/sonia/services/scheduler/fiber_work_stealing_scheduler.cpp
    ${S}/sonia/services/scheduler/scheduler_service.cpp
    ${S}/sonia/services/scheduler/scheduler_service_builder.cpp
    ${S}/sonia/services/auth/auth_service.cpp
    ${S}/sonia/services/auth/auth_service_builder.cpp
    ${S}/sonia/services/io/file.cpp
    ${S}/sonia/utility/parameters/parameters.cpp
    ${_platform_services}
)

# archive: the tar and archive iterators (zlib, bzip2, LZMA)
sonia_feature(archive ""
    ${S}/sonia/utility/iterators/tar_iterator.cpp
    ${S}/sonia/utility/iterators/archive_extract_iterator.cpp
)

# net: uri, sockets, HTTP, and the services io, net-server, http-server, http-static and http-auth
if (WIN32)
    set(_platform_io ${S}/sonia/services/io/io_factory_win.cpp)
elseif (APPLE)
    set(_platform_io ${S}/sonia/services/io/io_factory_macos.cpp)
else()
    set(_platform_io ${S}/sonia/services/io/io_factory_linux.cpp)
endif()
sonia_feature(net SONIA_NO_NET
    ${S}/sonia/sal/sal.cpp
    ${S}/sonia/net/uri.cpp
    ${S}/sonia/net/http/http.cpp
    ${S}/sonia/net/http/http_message.cpp
    ${S}/sonia/net/http/sonnet.cpp
    ${S}/sonia/services/io/io_factory.cpp
    ${S}/sonia/services/io/socket_address.cpp
    ${S}/sonia/services/io/io_service.cpp
    ${S}/sonia/services/io/io_service_builder.cpp
    ${S}/sonia/services/net/net_service.cpp
    ${S}/sonia/services/net/net_service_builder.cpp
    ${S}/sonia/services/net/http/mime_mapping.cpp
    ${S}/sonia/services/net/http/http_connector.cpp
    ${S}/sonia/services/net/http/http_connector_builder.cpp
    ${S}/sonia/services/net/http/http_static_application.cpp
    ${S}/sonia/services/net/http/http_static_application_builder.cpp
    ${S}/sonia/services/net/http/http_digest_authentication_application.cpp
    ${S}/sonia/services/net/http/http_digest_authentication_application_builder.cpp
    ${_platform_io}
)
sonia_feature(io-cache SONIA_NO_IO_CACHE
    ${S}/sonia/services/io/io_cache_service.cpp
    ${S}/sonia/services/io/io_cache_service_builder.cpp
)
sonia_feature(http-default SONIA_NO_HTTP_DEFAULT
    ${S}/sonia/services/net/http/http_default_application.cpp
    ${S}/sonia/services/net/http/http_default_application_builder.cpp
)
sonia_feature(echo SONIA_NO_ECHO
    ${S}/sonia/services/net/echo/echo_connector.cpp
    ${S}/sonia/services/net/echo/echo_connector_builder.cpp
)
sonia_feature(transceiver SONIA_NO_TRANSCEIVER
    ${S}/sonia/services/transceiver/transceiver_builder.cpp
    ${S}/sonia/services/transceiver/transceiver_service.cpp
)
# ssl: the SSL sockets and the service io-ssl (OpenSSL)
sonia_feature(ssl SONIA_NO_SSL
    ${S}/sonia/services/io/io_ssl_factory.cpp
    ${S}/sonia/services/io/io_ssl_service_builder.cpp
)
sonia_feature(registry SONIA_NO_REGISTRY
    ${S}/sonia/services/registry/registry_service.cpp
    ${S}/sonia/services/registry/registry_service_builder.cpp
)
sonia_feature(bookkeeper SONIA_NO_BOOKKEEPER
    ${S}/sonia/services/bookkeeper/bookkeeper_service.cpp
    ${S}/sonia/services/bookkeeper/bookkeeper_service_builder.cpp
)
# lua: Lua, its view model and the template engine
sonia_feature(lua SONIA_NO_LUA
    ${S}/sonia/utility/lua/lua.cpp
    ${S}/sonia/utility/lua/variant_lib.cpp
    ${S}/sonia/utility/lua/bigint_lib.cpp
    ${S}/sonia/utility/lua/sonia_lib.cpp
    ${S}/sonia/utility/mvvm/lua_view_model.cpp
    ${S}/sonia/utility/template-engine/compound.cpp
    ${S}/sonia/utility/template-engine/code_element.cpp
    ${S}/sonia/utility/template-engine/document_element.cpp
    ${S}/sonia/utility/template-engine/foreach_element.cpp
    ${S}/sonia/utility/template-engine/file_template_element.cpp
    ${S}/sonia/utility/template-engine/lua_build_visitor.cpp
    ${S}/sonia/utility/template-engine/templated_unit.cpp
    ${S}/sonia/utility/template-engine/templated_bunch.cpp
)
sonia_feature(tenger SONIA_NO_TENGER
    ${S}/sonia/services/tenger/tenger_service.cpp
    ${S}/sonia/services/tenger/tenger_service_builder.cpp
)
# xmlbuilder: the SAX-style XML parser; with lua also the XML-to-objects builder of the template engine
sonia_feature(xmlbuilder ""
    ${S}/sonia/utility/xmlbuilder/xmlbuilder.cpp
    ${S}/sonia/utility/xmlbuilder/detail/xmlbuilder_model.cpp
)
if ("xmlbuilder" IN_LIST SONIA_FEATURES AND "lua" IN_LIST SONIA_FEATURES)
    list(APPEND SOURCES
        ${S}/sonia/utility/xmlbuilder/advxmlbuilder.cpp
        ${S}/sonia/utility/xmlbuilder/bunch_builder.cpp
        ${S}/sonia/utility/xmlbuilder/attr_parser.cpp
        ${S}/sonia/utility/xmlbuilder/basic_attribute_resolver.cpp
        ${S}/sonia/utility/xmlbuilder/ui_attribute_resolver.cpp
        ${S}/sonia/utility/xmlbuilder/detail/xmlbuilder_types.cpp
    )
endif()

# icu: the environment sets ICU's data directory (its option icu-data-path) and initializes ICU (environment.cpp)
if ("icu" IN_LIST SONIA_FEATURES)
    list(APPEND FEATURE_DEFINES HAS_ICU)
endif()

# Windows: the sources of sonia-prime, those of projects/vs/sonia-prime (the others are sonia-prime-lib's)
set(SHARED_SOURCES
    ${S}/sonia/fibers/context_shared.cpp
    ${S}/sonia/fibers/default_stack.cpp
    ${S}/sonia/services/auth/auth_service.cpp
    ${S}/sonia/services/auth/auth_service_builder.cpp
    ${S}/sonia/services/basic_service_factory.cpp
    ${S}/sonia/services/bookkeeper/bookkeeper_service.cpp
    ${S}/sonia/services/bookkeeper/bookkeeper_service_builder.cpp
    ${S}/sonia/services/environment.cpp
    ${S}/sonia/services/io/io_cache_service.cpp
    ${S}/sonia/services/io/io_cache_service_builder.cpp
    ${S}/sonia/services/io/io_service.cpp
    ${S}/sonia/services/io/io_service_builder.cpp
    ${S}/sonia/services/io/io_ssl_service_builder.cpp
    ${S}/sonia/services/local_service_registry.cpp
    ${S}/sonia/services/net/echo/echo_connector.cpp
    ${S}/sonia/services/net/echo/echo_connector_builder.cpp
    ${S}/sonia/services/net/http/http_connector.cpp
    ${S}/sonia/services/net/http/http_connector_builder.cpp
    ${S}/sonia/services/net/http/http_default_application.cpp
    ${S}/sonia/services/net/http/http_default_application_builder.cpp
    ${S}/sonia/services/net/http/http_digest_authentication_application.cpp
    ${S}/sonia/services/net/http/http_digest_authentication_application_builder.cpp
    ${S}/sonia/services/net/http/http_static_application.cpp
    ${S}/sonia/services/net/http/http_static_application_builder.cpp
    ${S}/sonia/services/net/net_service.cpp
    ${S}/sonia/services/net/net_service_builder.cpp
    ${S}/sonia/services/prime_bundle.cpp
    ${S}/sonia/services/registry/registry_service.cpp
    ${S}/sonia/services/registry/registry_service_builder.cpp
    ${S}/sonia/services/scheduler/scheduler_service.cpp
    ${S}/sonia/services/scheduler/scheduler_service_builder.cpp
    ${S}/sonia/services/service_locator.cpp
    ${S}/sonia/services/services.cpp
    ${S}/sonia/services/services_host.cpp
    ${S}/sonia/services/tenger/tenger_service.cpp
    ${S}/sonia/services/tenger/tenger_service_builder.cpp
    ${S}/sonia/services/transceiver/transceiver_builder.cpp
    ${S}/sonia/services/transceiver/transceiver_service.cpp
    ${S}/sonia/utility/invocation/invocation.cpp
)
if (WIN32)
    set(CORE_SOURCES)
    set(LIB_SOURCES)
    foreach (_source ${SOURCES})
        if (_source IN_LIST SHARED_SOURCES)
            list(APPEND CORE_SOURCES ${_source})
        else()
            list(APPEND LIB_SOURCES ${_source})
        endif()
    endforeach()
    add_library(sonia-prime-lib STATIC ${LIB_SOURCES})
    if (SONIA_DYNAMIC)
        # start_environment of applied/embedded.cpp: the C entry of the DLL
        add_library(sonia-prime SHARED ${CORE_SOURCES} ${S}/applied/dllmain.cpp ${S}/applied/embedded.cpp)
        # the dependencies' libraries (build.lua), and WaitOnAddress of Boost.Log; the sockets come by #pragma comment
        target_link_libraries(sonia-prime PRIVATE sonia-prime-lib ${SONIA_DEPENDENCY_LIBRARIES} synchronization)
        # scoped_services.cpp (in sonia-prime-lib, compiled with SONIA_PRIME_STATIC) must not register the prime bundle
        # itself when the DLL holds it: prime_bundle and environment are not exported from the DLL
        set_source_files_properties(${S}/applied/scoped_services.cpp PROPERTIES COMPILE_DEFINITIONS SONIA_NO_PRIME_BUNDLE)
    else()
        add_library(sonia-prime STATIC ${CORE_SOURCES})
    endif()
    set(CORE_TARGETS sonia-prime sonia-prime-lib)
else()
    add_library(sonia-prime STATIC ${SOURCES})
    set(CORE_TARGETS sonia-prime)
endif()
foreach (target ${CORE_TARGETS})
    target_include_directories(${target} PRIVATE ${SONIA_FEATURE_INCLUDES})
    target_compile_definitions(${target} PRIVATE ${FEATURE_DEFINES})
endforeach()
set(TARGETS ${CORE_TARGETS})
# no tests runner on Apple (recipe/apple/recipe.toml): its symbols meet those of Boost.Test's own libraries in an app
if (NOT APPLE)
    add_library(sonia-prime-tests STATIC ${S}/applied/tests_external.cpp)
    add_library(sonia-prime-tests-main STATIC ${S}/applied/tests_main.cpp)
    # the test cases register themselves (BOOST_AUTO_TEST_CASE): no all_tests_registrar() of the consumer's
    target_compile_definitions(sonia-prime-tests PRIVATE AUTO_TEST_REGISTRATION)
    list(APPEND TARGETS sonia-prime-tests sonia-prime-tests-main)
endif()
if (SONIA_ANGEL)
    if (WIN32)
        add_executable(angel ${S}/applied/win_console.cpp)
        # as the products of recipe.toml, and the certificate store of OpenSSL
        set(_angel_system synchronization ws2_32 crypt32)
    elseif (APPLE)
        add_executable(angel ${S}/applied/macos_console.cpp)
        set(_angel_system z)
    else()
        add_executable(angel ${S}/applied/linux_console.cpp)
        find_package(Threads REQUIRED)
        set(_angel_system Threads::Threads ${CMAKE_DL_LIBS} rt)
        target_link_options(angel PRIVATE -static-libstdc++ -static-libgcc)
    endif()
    # GNU ld looks through an archive once: one group of all, whatever their order (the other linkers need none)
    if (WIN32 OR APPLE)
        target_link_libraries(angel PRIVATE ${CORE_TARGETS} ${SONIA_DEPENDENCY_LIBRARIES} ${_angel_system})
    else()
        target_link_libraries(angel PRIVATE -Wl,--start-group ${CORE_TARGETS} ${SONIA_DEPENDENCY_LIBRARIES}
            -Wl,--end-group ${_angel_system})
    endif()
    list(APPEND TARGETS angel)
endif()
foreach (target ${TARGETS})
    # the checkout's root for build_config.hpp (bundle.cpp, environment.cpp); the dependencies' headers (Boost,
    # numetron, dataforge, lexertl for the JSON parser) from build.lua
    target_include_directories(${target} PRIVATE ${S} ${SONIA_DEPENDENCY_INCLUDES})
    # SONIA_PRIME_API of sonia/prime_config.hpp: exported from the DLL, empty in the static libraries
    if (SONIA_DYNAMIC AND target STREQUAL "sonia-prime")
        target_compile_definitions(${target} PRIVATE SONIA_PRIME_EXPORTS)
    else()
        target_compile_definitions(${target} PRIVATE SONIA_PRIME_STATIC)
    endif()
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
    # hidden visibility: a dynamic library linking the static one and exporting its symbols (efs-core of potohex:
    # `export = true`, otok-toml.md 5.2) exports only those marked so - the JNI entry points (JNIEXPORT), get_bundle
    # (BOOST_SYMBOL_EXPORT) -, not the whole library
    set_target_properties(${target} PROPERTIES C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden
        VISIBILITY_INLINES_HIDDEN ON)
endforeach()

install(TARGETS ${TARGETS} ARCHIVE DESTINATION lib RUNTIME DESTINATION bin)
if (SONIA_DYNAMIC AND MSVC)
    install(FILES $<TARGET_PDB_FILE:sonia-prime> DESTINATION bin OPTIONAL)
endif()
