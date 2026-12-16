juce_add_plugin(EmptyMountain
    VERSION 0.2.0
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.emptymountain
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE EmSb
    PRODUCT_NAME "Empty Mountain Singing Bowl"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    FORMATS VST3 Standalone
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(EmptyMountain PRIVATE Source/Processor.cpp Source/Editor.cpp Source/Engine.cpp)
target_compile_features(EmptyMountain PRIVATE cxx_std_20)
target_compile_definitions(EmptyMountain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(EmptyMountain PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags)

add_executable(EmptyMountainTests EXCLUDE_FROM_ALL Tests/Checks.cpp)
target_link_libraries(EmptyMountainTests PRIVATE EmptyMountain)
target_include_directories(EmptyMountainTests PRIVATE $<TARGET_PROPERTY:EmptyMountain,INCLUDE_DIRECTORIES>)
target_compile_definitions(EmptyMountainTests PRIVATE $<TARGET_PROPERTY:EmptyMountain,COMPILE_DEFINITIONS>)
target_compile_features(EmptyMountainTests PRIVATE cxx_std_20)

option(EMPTY_MOUNTAIN_HOST "Build the Empty Mountain VST3 host check" OFF)
if(EMPTY_MOUNTAIN_HOST)
    juce_add_console_app(EmptyMountainHost VERSION 0.1.0 PRODUCT_NAME "EmptyMountainHost")
    target_sources(EmptyMountainHost PRIVATE Tests/Host.cpp)
    target_compile_features(EmptyMountainHost PRIVATE cxx_std_20)
    target_compile_definitions(EmptyMountainHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(EmptyMountainHost PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
    if(MSVC)
        target_compile_options(EmptyMountainHost PRIVATE /MP6 /utf-8)
    endif()
endif()
if(MSVC)
    foreach(t EmptyMountain EmptyMountainTests)
        target_compile_options(${t} PRIVATE /MP6 /utf-8)
    endforeach()
endif()
