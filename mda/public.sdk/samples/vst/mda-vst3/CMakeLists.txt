
option(SMTG_MDA_VST3_VST2_COMPATIBLE "Build the MDA examples as a replacement for their VST2 counterpart" ON)

cmake_minimum_required(VERSION 3.25.0)

project(smtg-vst3-mda
    VERSION ${vstsdk_VERSION}.0
    DESCRIPTION "Steinberg VST 3 MDA plug-ins example"
)

if(SMTG_MDA_VST3_VST2_COMPATIBLE)
    set(COMPATIBILITY_FILE resource/vst3_compatibility.json)
else()
    set(COMPATIBILITY_FILE resource/vst2_compatibility.json)
endif()

smtg_add_vst3plugin(mda-vst3
	SOURCES_LIST
		source/helpers.h
		source/mdaBaseController.cpp
		source/mdaBaseController.h
		source/mdaBaseProcessor.cpp
		source/mdaBaseProcessor.h
		source/mdafactory.cpp
		source/mdaJX10Controller.cpp
		source/mdaJX10Controller.h
		source/mdaJX10Processor.cpp
		source/mdaJX10Processor.h
		source/mdaLimiterController.cpp
		source/mdaLimiterController.h
		source/mdaLimiterProcessor.cpp
		source/mdaLimiterProcessor.h
		source/version.h
)

target_compile_features(mda-vst3 PUBLIC cxx_std_17)
target_link_libraries(mda-vst3 PRIVATE sdk)

if(SMTG_MDA_VST3_VST2_COMPATIBLE)
    target_compile_definitions(mda-vst3
        PUBLIC
            SMTG_MDA_VST2_COMPATIBILITY
    )
endif(SMTG_MDA_VST3_VST2_COMPATIBLE)

smtg_target_configure_version_file(mda-vst3)
target_sources(mda-vst3 PRIVATE source/mdaParameter.cpp)
