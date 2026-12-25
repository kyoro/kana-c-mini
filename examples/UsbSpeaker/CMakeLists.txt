cmake_minimum_required(VERSION 3.16)
# Koyori-TTS Nano comes from its own repository; its model and voice terms apply.
set(KOYORI_TAG v2.0.1)
set(KOYORI_COMMIT d27d2b6d23f022abcbe404095658fd51d6ffc89b)
set(KOYORI_DIR "${CMAKE_BINARY_DIR}/koyori-src")
if(NOT EXISTS "${KOYORI_DIR}/ok")
    file(REMOVE_RECURSE "${KOYORI_DIR}")
    message(STATUS "Downloading Koyori-TTS Nano ${KOYORI_TAG}")
    execute_process(COMMAND git -c advice.detachedHead=false clone -q --depth 1 --branch ${KOYORI_TAG}
                            https://github.com/yossy79/Koyori-TTS-Nano.git "${KOYORI_DIR}"
                    RESULT_VARIABLE rc)
    execute_process(COMMAND git -C "${KOYORI_DIR}" rev-parse HEAD
                    OUTPUT_VARIABLE commit OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(rc OR NOT commit STREQUAL KOYORI_COMMIT)
        message(FATAL_ERROR "Could not download Koyori-TTS Nano ${KOYORI_TAG} (${KOYORI_COMMIT})")
    endif()
    file(TOUCH "${KOYORI_DIR}/ok")
endif()

set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../..")
set(COMPONENTS main)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(usb_speaker)
