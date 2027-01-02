cmake_minimum_required(VERSION 3.16)
# The version of the next release, the only place to change it. A release takes its version from its
# tag instead (v0.1.0 gives 0.1.0, see .github/workflows/firmware.yml).
set(HUB_VERSION "0.1.3")
# Between releases the version shows the commit it was built from (config page, log, Home Assistant device info)
execute_process(COMMAND git rev-parse --short HEAD WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
                OUTPUT_VARIABLE GIT_SHORT OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(GIT_SHORT)
    set(PROJECT_VER "${HUB_VERSION}-${GIT_SHORT}")
else()
    set(PROJECT_VER "${HUB_VERSION}")
endif()
# The firmware is in src/, the default of PlatformIO, instead of main/
list(APPEND EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/src")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(sureflap_hub)
