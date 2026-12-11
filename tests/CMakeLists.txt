juce_add_console_app(CageMeterTests PRODUCT_NAME "CageMeterTests")
target_sources(CageMeterTests PRIVATE MeterTests.cpp)
target_compile_definitions(CageMeterTests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(CageMeterTests PRIVATE cage_shared juce::juce_audio_basics juce::juce_core
    PUBLIC juce::juce_recommended_config_flags)
