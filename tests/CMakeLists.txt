juce_add_console_app(CageMeterTests PRODUCT_NAME "CageMeterTests")
target_sources(CageMeterTests PRIVATE MeterTests.cpp)
target_compile_definitions(CageMeterTests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(CageMeterTests PRIVATE cage_shared juce::juce_audio_basics juce::juce_core
    PUBLIC juce::juce_recommended_config_flags)

# UI snapshot renderer (renders the editor to PNG with test audio)
juce_add_console_app(CageSnapshot PRODUCT_NAME "CageSnapshot")
target_sources(CageSnapshot PRIVATE Snapshot.cpp
    ../plugins/Reference/Source/PluginProcessor.cpp
    ../plugins/Reference/Source/PluginEditor.cpp)
target_compile_definitions(CageSnapshot PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
    JucePlugin_Name="Cage Reference" JUCE_STANDALONE_APPLICATION=1 JUCE_MODAL_LOOPS_PERMITTED=1)
target_link_libraries(CageSnapshot PRIVATE cage_shared juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)
