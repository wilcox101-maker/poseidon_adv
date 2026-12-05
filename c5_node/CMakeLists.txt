cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(poseidon_c5_node)

# NODE-HOST bench build: one knob turns on the wired Ethernet autostart AND the
# onboard web UI, leaving the stock C5 image byte-identical when unset. Build a
# bench image with:  C5_BENCH=1 idf.py build   (CI's c5-node-bench job sets it).
# These are C preprocessor defines, matching node_host_eth.h / web_ui.h, so the
# default-off headers keep the feature out of a plain build.
if(DEFINED ENV{C5_BENCH} AND "$ENV{C5_BENCH}" STREQUAL "1")
    add_compile_definitions(NODE_HOST_ETH_AUTOSTART=1 C5_WEB_UI=1)
    message(STATUS "C5 BENCH build: NODE-HOST Ethernet autostart + web UI ON")
endif()
