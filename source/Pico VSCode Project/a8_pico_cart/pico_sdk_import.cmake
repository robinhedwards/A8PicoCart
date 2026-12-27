# This file must be included before project() so the SDK can select the toolchain.
if (NOT PICO_SDK_PATH AND DEFINED ENV{PICO_SDK_PATH})
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()

if (PICO_SDK_PATH)
    get_filename_component(PICO_SDK_PATH "${PICO_SDK_PATH}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
else()
    include(FetchContent)
    FetchContent_Declare(pico_sdk
        GIT_REPOSITORY https://github.com/raspberrypi/pico-sdk.git
        GIT_TAG 2.2.0
        GIT_SHALLOW TRUE
        GIT_SUBMODULES lib/tinyusb
        GIT_SUBMODULES_RECURSE FALSE
        # Fetch sources only; pico_sdk_init() adds the SDK after project().
        SOURCE_SUBDIR _fetch_only
    )
    FetchContent_MakeAvailable(pico_sdk)
    set(PICO_SDK_PATH "${pico_sdk_SOURCE_DIR}")
endif()

include("${PICO_SDK_PATH}/pico_sdk_init.cmake")
