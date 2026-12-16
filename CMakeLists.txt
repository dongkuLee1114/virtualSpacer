cmake_minimum_required(VERSION 3.14.0)

option(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES "Enable VST 3 Plug-in Examples" OFF)
option(SMTG_ENABLE_VST3_HOSTING_EXAMPLES "Enable VST 3 Hosting Examples" OFF)

set(CMAKE_OSX_DEPLOYMENT_TARGET 10.13 CACHE STRING "")

set(vst3sdk_SOURCE_DIR "" CACHE PATH "Path to the VST 3 SDK")
if(NOT vst3sdk_SOURCE_DIR)
    message(FATAL_ERROR "Path to VST3 SDK is empty!")
endif()

project(Virtualspacer2
    # This is your plug-in version number. Change it here only.
    # Version number symbols usable in C++ can be found in
    # source/version.h and ${PROJECT_BINARY_DIR}/projectversion.h.
    VERSION 1.0.0.0 
    DESCRIPTION "Virtualspacer2 VST 3 Plug-in"
)

set(SMTG_VSTGUI_ROOT "${vst3sdk_SOURCE_DIR}")

add_subdirectory(${vst3sdk_SOURCE_DIR} ${PROJECT_BINARY_DIR}/vst3sdk)
smtg_enable_vst3_sdk()

smtg_add_vst3plugin(Virtualspacer2
    source/version.h
    source/cids.h
    source/parameters.h
    source/processor.h
    source/processor.cpp
    source/controller.h
    source/controller.cpp
    source/entry.cpp
)

#- VSTGUI Wanted ----
if(SMTG_ENABLE_VSTGUI_SUPPORT)
    target_sources(Virtualspacer2
        PRIVATE
            resource/editor.uidesc
    )
    target_link_libraries(Virtualspacer2
        PRIVATE
            vstgui_support
    )
    smtg_target_add_plugin_resources(Virtualspacer2
        RESOURCES
            "resource/editor.uidesc"
    )
endif(SMTG_ENABLE_VSTGUI_SUPPORT)
# -------------------

smtg_target_add_plugin_snapshots (Virtualspacer2
    RESOURCES
        resource/D9B24321BFDC53C3A61A88C451DDDD60_snapshot.png
        resource/D9B24321BFDC53C3A61A88C451DDDD60_snapshot_2.0x.png
)

target_link_libraries(Virtualspacer2
    PRIVATE
        sdk
)

smtg_target_configure_version_file(Virtualspacer2)

if(SMTG_MAC)
    smtg_target_set_bundle(Virtualspacer2
        BUNDLE_IDENTIFIER com.ptu.it
        COMPANY_NAME "My Plug-in Company"
    )
    smtg_target_set_debug_executable(Virtualspacer2
        "/Applications/VST3PluginTestHost.app"
        "--pluginfolder;$(BUILT_PRODUCTS_DIR)"
    )
elseif(SMTG_WIN)
    target_sources(Virtualspacer2 PRIVATE 
        resource/win32resource.rc
    )
    if(MSVC)
        set_property(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY VS_STARTUP_PROJECT Virtualspacer2)

        smtg_target_set_debug_executable(Virtualspacer2
            "$(ProgramW6432)/Steinberg/VST3PluginTestHost/VST3PluginTestHost.exe"
            "--pluginfolder \"$(OutDir)/\""
        )
    endif()
endif(SMTG_MAC)
