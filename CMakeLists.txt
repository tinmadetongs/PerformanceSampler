cmake_minimum_required(VERSION 3.22)
project(PerformanceSampler VERSION 0.8.0 LANGUAGES CXX)

option(PERFORMANCE_SAMPLER_BUILD_APP "Build the JUCE desktop application" ON)
include(CTest)

add_library(SamplerCore STATIC Source/SamplerEngine.cpp Source/InputConverter.cpp Source/AudioSession.cpp Source/MidiMapping.cpp)
target_compile_features(SamplerCore PUBLIC cxx_std_17)
target_include_directories(SamplerCore PUBLIC Source)
set_target_properties(SamplerCore PROPERTIES CXX_EXTENSIONS OFF)

if(BUILD_TESTING)
    add_executable(SamplerTests Tests/SamplerTests.cpp)
    target_link_libraries(SamplerTests PRIVATE SamplerCore)
    add_test(NAME SamplerCore COMMAND SamplerTests)
endif()

if(PERFORMANCE_SAMPLER_BUILD_APP)
    enable_language(C)
    include(FetchContent)
    FetchContent_Declare(juce
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.18-security
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(juce)

    juce_add_gui_app(PerformanceSampler PRODUCT_NAME "PerformanceSampler")
    target_sources(PerformanceSampler PRIVATE Source/Main.cpp Source/MidiPorts.cpp)
    target_link_libraries(PerformanceSampler PRIVATE
        SamplerCore juce::juce_audio_utils juce::juce_recommended_config_flags
    )
    target_compile_definitions(PerformanceSampler PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)

    if(WIN32)
        # The pinned JUCE release supplies the ASIO headers.
        target_compile_definitions(PerformanceSampler PRIVATE JUCE_ASIO=1)
    endif()
endif()
