cmake_minimum_required(VERSION 3.16)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(poseidon_c5_node)

# NODE-HOST bench build: the C5_BENCH=1 knob turns on the wired Ethernet
# autostart AND the onboard web UI together (see main/CMakeLists.txt, where the
# defines are scoped to the main component so they take effect — a top-level
# add_compile_definitions() here would run after project() has already created
# the component targets). Build a bench image with:  C5_BENCH=1 idf.py build
# (CI's c5-node-bench job sets it).
