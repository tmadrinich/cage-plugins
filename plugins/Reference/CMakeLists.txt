juce_add_plugin(CageReference
    COMPANY_NAME             "The Cage"
    BUNDLE_ID                com.thecage.reference
    PLUGIN_MANUFACTURER_CODE Cage
    PLUGIN_CODE              CRef
    PRODUCT_NAME             "Cage Reference"
    VERSION                  ${PROJECT_VERSION}
    FORMATS                  ${CAGE_FORMATS}
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    IS_MIDI_EFFECT           FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD  ${CAGE_COPY_AFTER_BUILD}
    AU_MAIN_TYPE             kAudioUnitType_Effect
    VST3_CATEGORIES          Fx Analyzer)

target_sources(CageReference PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(CageReference PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(CageReference
    PRIVATE
        cage_shared
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
