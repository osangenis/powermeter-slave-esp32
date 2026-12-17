cmake_minimum_required(VERSION 3.22)

# Shared components live at the repo root; role-only ones in ./components
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/../../sdkconfig.defaults.common;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")

# Demo build (make demo-flash): random readings instead of the real meter
if(COLL_DEMO)
    list(APPEND SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.demo")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(powermeter_coll)
