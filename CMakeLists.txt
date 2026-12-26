cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
project(Gaia VERSION 0.1.0 LANGUAGES C CXX)
if(APPLE)
    enable_language(OBJC OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COPIAR_PLUGIN "Copia o plugin para ~/Library/Audio/Plug-Ins depois de compilar" OFF)
option(COMPILAR_TESTES "Compila os testes" OFF)

# Para usar copias locais: -DFETCHCONTENT_SOURCE_DIR_JUCE=... -DFETCHCONTENT_SOURCE_DIR_WEBP=...
include(FetchContent)
# Sem instrucoes por processador: a versao universal compila arm64 e x86_64 juntos
set(WEBP_ENABLE_SIMD OFF CACHE BOOL "" FORCE)
foreach(x ANIM_UTILS CWEBP DWEBP GIF2WEBP IMG2WEBP VWEBP WEBPINFO WEBPMUX EXTRAS LIBWEBPMUX)
    set(WEBP_BUILD_${x} OFF CACHE BOOL "" FORCE)
endforeach()
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
FetchContent_Declare(webp GIT_REPOSITORY https://github.com/webmproject/libwebp.git GIT_TAG v1.5.0 GIT_SHALLOW ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
FetchContent_MakeAvailable(JUCE webp)

set(FORMATOS VST3)
if(APPLE)
    list(APPEND FORMATOS AU)
endif()

file(GLOB ARTE CONFIGURE_DEPENDS Arte/*.webp)
juce_add_binary_data(GaiaArte SOURCES ${ARTE} Arte/pecas.json Arte/Sniglet-Regular.ttf)

# PRODUCT_NAME, BUNDLE_ID e PLUGIN_CODE nao mudam: assim a versao nova substitui a antiga
# e os projetos salvos continuam abrindo.
juce_add_plugin(Gaia
    PRODUCT_NAME "Gaia"
    COMPANY_NAME "George Faria"
    BUNDLE_ID com.georgefaria.gaia
    PLUGIN_MANUFACTURER_CODE Gfar
    PLUGIN_CODE Gaia
    FORMATS ${FORMATOS}
    VST3_CATEGORIES Fx Delay
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${COPIAR_PLUGIN})

set(FONTES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Massinha.cpp)
target_sources(Gaia PRIVATE ${FONTES})
target_compile_definitions(Gaia PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_include_directories(Gaia PRIVATE ${webp_SOURCE_DIR}/src)
target_link_libraries(Gaia PRIVATE juce::juce_audio_utils GaiaArte webpdecoder
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(COMPILAR_TESTES)
    juce_add_console_app(GaiaTestes PRODUCT_NAME "GaiaTestes")
    target_sources(GaiaTestes PRIVATE Tests/Testes.cpp ${FONTES})
    target_include_directories(GaiaTestes PRIVATE Source ${webp_SOURCE_DIR}/src)
    target_compile_definitions(GaiaTestes PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_Name="Gaia")
    target_link_libraries(GaiaTestes PRIVATE juce::juce_audio_utils GaiaArte webpdecoder juce::juce_recommended_config_flags)
endif()
