juce_add_plugin(GlassySky
    VERSION 0.1.1
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.glassysky
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE GsKy
    PRODUCT_NAME "Amp-Glassy Sky"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(GlassySkyArt NAMESPACE GlassySkyArt HEADER_NAME GlassySkyArt.h
    SOURCES Assets/Above.png)
target_link_libraries(GlassySky PRIVATE GlassySkyArt)
target_sources(GlassySky PRIVATE Source/Registration.cpp Source/Processor.cpp Source/Panel.cpp Source/Editor.cpp)
target_compile_features(GlassySky PRIVATE cxx_std_20)
target_compile_definitions(GlassySky PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(GlassySky PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

option(GLASSYSKY_TESTS "Build offline checks and VST3 host" OFF)
if(GLASSYSKY_TESTS)
    add_executable(GlassySkyChecks Tests/Checks.cpp)
    target_compile_features(GlassySkyChecks PRIVATE cxx_std_20)
    target_link_libraries(GlassySkyChecks PRIVATE GlassySky)
    target_include_directories(GlassySkyChecks PRIVATE $<TARGET_PROPERTY:GlassySky,INCLUDE_DIRECTORIES>)
    target_compile_definitions(GlassySkyChecks PRIVATE $<TARGET_PROPERTY:GlassySky,COMPILE_DEFINITIONS>)

    juce_add_console_app(GlassySkyHost VERSION 0.1.0 PRODUCT_NAME GlassySkyHost)
    target_sources(GlassySkyHost PRIVATE Tests/Host.cpp)
    target_compile_features(GlassySkyHost PRIVATE cxx_std_20)
    target_compile_definitions(GlassySkyHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(GlassySkyHost PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)
endif()

if(MSVC)
    foreach(t GlassySky GlassySkyChecks GlassySkyHost)
        if(TARGET ${t})
            target_compile_options(${t} PRIVATE /MP5 /utf-8)
        endif()
    endforeach()
endif()
