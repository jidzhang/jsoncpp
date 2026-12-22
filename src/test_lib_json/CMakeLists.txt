# vim: et ts=4 sts=4 sw=4 tw=0

add_executable(jsoncpp_test
    jsontest.cpp
    jsontest.h
    fuzz.cpp
    fuzz.h
    main.cpp
)


if(BUILD_SHARED_LIBS)
    target_link_libraries(jsoncpp_test jsoncpp_lib)
else()
    target_link_libraries(jsoncpp_test jsoncpp_static)
endif()

# another way to solve issue #90
#set_target_properties(jsoncpp_test PROPERTIES COMPILE_FLAGS -ffloat-store)

## Create tests for dashboard submission, allows easy review of CI results https://my.cdash.org/index.php?project=jsoncpp
add_test(NAME jsoncpp_test
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:jsoncpp_test>
)
set_target_properties(jsoncpp_test PROPERTIES OUTPUT_NAME jsoncpp_test)

# Run unit tests in post-build
# (default cmake workflow hides away the test result into a file, resulting in poor dev workflow?!?)
if(JSONCPP_WITH_POST_BUILD_UNITTEST)
    add_custom_command(TARGET jsoncpp_test
        POST_BUILD
        COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:jsoncpp_test>
    )
endif()

if(JSONCPP_WITH_FUZZER)
    # AppleClang accepts -fsanitize=fuzzer compile flags but does not ship the
    # libFuzzer runtime archive; require upstream LLVM Clang.
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
        message(FATAL_ERROR "JSONCPP_WITH_FUZZER requires upstream Clang (libFuzzer runtime not shipped with AppleClang)")
    endif()
    if(NOT CMAKE_CXX_FLAGS MATCHES "fuzzer-no-link")
        message(WARNING "JSONCPP_WITH_FUZZER is ON, but CMAKE_CXX_FLAGS does not contain -fsanitize=fuzzer-no-link for the jsoncpp library itself; coverage-guided fuzzing will only be instrumented inside jsoncpp_fuzzer. Also pass -DCMAKE_CXX_FLAGS=-fsanitize=fuzzer-no-link,address,undefined and matching linker flags.")
    endif()
    add_executable(jsoncpp_fuzzer
        fuzz.cpp
        fuzz.h
    )
    if(BUILD_SHARED_LIBS)
        target_link_libraries(jsoncpp_fuzzer jsoncpp_lib)
    else()
        target_link_libraries(jsoncpp_fuzzer jsoncpp_static)
    endif()
    target_compile_options(jsoncpp_fuzzer PRIVATE
        -fsanitize=fuzzer-no-link,address,undefined
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
    )
    set_target_properties(jsoncpp_fuzzer PROPERTIES
        OUTPUT_NAME jsoncpp_fuzzer
        LINK_FLAGS "-fsanitize=fuzzer,address,undefined"
    )
endif()
