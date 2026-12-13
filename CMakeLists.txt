cmake_minimum_required(VERSION 4.5)

project(wdym
  VERSION 0.1.2
  HOMEPAGE_URL "https://github.com/leumasic/wdym"
  LANGUAGES CXX
)

set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Choose the type of build." FORCE)
  set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

option(WDYM_BUILD_PYTHON "Build the nanobind Python extension" OFF)
option(WDYM_GENERATE_TYPESCRIPT_TYPES "Generate the WebAssembly build's bound types and TypeScript declarations" OFF)
option(WDYM_BUILD_WASM "Build the WebAssembly module (configure with emcmake)" OFF)
option(WDYM_BUILD_TESTS "Build the test suite" ${PROJECT_IS_TOP_LEVEL})

include(FetchContent)

FetchContent_Declare(unordered_dense
  GIT_REPOSITORY https://github.com/martinus/unordered_dense.git
  GIT_TAG        v5.3.3
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(unordered_dense)

FetchContent_Declare(nlohmann_json
  GIT_REPOSITORY https://github.com/nlohmann/json.git
  GIT_TAG        v3.12.0
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(nlohmann_json)

FetchContent_Declare(darts_clone
  GIT_REPOSITORY https://github.com/s-yata/darts-clone.git
  GIT_TAG        v0.32h
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(darts_clone)

set(FLATBUFFERS_BUILD_TESTS OFF)
FetchContent_Declare(flatbuffers
  GIT_REPOSITORY https://github.com/google/flatbuffers.git
  GIT_TAG        v25.12.19
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(flatbuffers)

set(PCRE2_BUILD_PCRE2GREP OFF)
set(PCRE2_BUILD_TESTS OFF)
set(PCRE2_SHOW_REPORT OFF)
set(PCRE2_STATIC_PIC ON)
if (NOT EMSCRIPTEN)
  set(PCRE2_SUPPORT_JIT ON CACHE BOOL "Compile word splitting patterns to machine code")
endif()
FetchContent_Declare(pcre2
  GIT_REPOSITORY https://github.com/PCRE2Project/pcre2.git
  GIT_TAG        pcre2-10.49
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(pcre2)

set(WDYM_SCHEMAS
  ${PROJECT_SOURCE_DIR}/src/normalization.fbs
  ${PROJECT_SOURCE_DIR}/src/inline_token.fbs
  ${PROJECT_SOURCE_DIR}/src/markup_token.fbs
  ${PROJECT_SOURCE_DIR}/src/tokenizers/bpe.fbs
  ${PROJECT_SOURCE_DIR}/src/tokenizer.fbs)
set(WDYM_GENERATED_DIR ${PROJECT_BINARY_DIR}/generated)
set(WDYM_GENERATED_HEADERS
  ${WDYM_GENERATED_DIR}/normalization_generated.h
  ${WDYM_GENERATED_DIR}/inline_token_generated.h
  ${WDYM_GENERATED_DIR}/markup_token_generated.h
  ${WDYM_GENERATED_DIR}/bpe_generated.h
  ${WDYM_GENERATED_DIR}/tokenizer_generated.h)

if (EMSCRIPTEN)
  find_program(WDYM_FLATC flatc REQUIRED DOC "A native flatc, since Emscripten would build flatc as WebAssembly")
else()
  set(WDYM_FLATC flatc)
endif()

add_custom_command(
  OUTPUT ${WDYM_GENERATED_HEADERS}
  COMMAND ${WDYM_FLATC} --cpp --scoped-enums
    -I ${PROJECT_SOURCE_DIR}/src
    -o ${WDYM_GENERATED_DIR}
    ${WDYM_SCHEMAS}
  DEPENDS ${WDYM_FLATC} ${WDYM_SCHEMAS}
  VERBATIM
)

add_library(wdym STATIC
  src/compatibility/hugging_face_bpe.cpp
  src/compatibility/sentencepiece_bpe.cpp
  src/normalization.cpp
  src/tokenizers/bpe.cpp
  src/utils/double_array_trie.cpp
  src/word_splitting.cpp
  ${WDYM_GENERATED_HEADERS}
)
add_library(wdym::wdym ALIAS wdym)

target_sources(wdym PUBLIC
  FILE_SET CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}/src FILES
    src/wdym.cppm
    src/utils/containers.cppm
    src/utils/double_array_trie.cppm
    src/utils/utf8.cppm
    src/markup_token.cppm
    src/normalization.cppm
    src/word_splitting.cppm
    src/training_rules.cppm
    src/tokenizer.cppm
    src/tokenizers/bpe.cppm)
target_sources(wdym PRIVATE
  FILE_SET private_modules TYPE CXX_MODULES BASE_DIRS ${PROJECT_SOURCE_DIR}/src FILES
    src/compatibility/pieces.cppm
    src/compatibility/sentencepiece_model.cppm
    src/generated/unicode_data.cppm
    src/tokenizer_file.cppm)
target_compile_features(wdym PUBLIC cxx_std_26)
target_compile_options(wdym PRIVATE -Wall -Wextra)
# BUILD_INTERFACE keeps these header-only dependencies out of the installed wdymTargets export
target_link_libraries(wdym PRIVATE
  $<BUILD_INTERFACE:unordered_dense::unordered_dense>
  $<BUILD_INTERFACE:nlohmann_json::nlohmann_json>)
target_sources(wdym PRIVATE $<TARGET_OBJECTS:pcre2-8-static>)
target_compile_definitions(wdym PRIVATE PCRE2_STATIC)
target_include_directories(wdym SYSTEM PRIVATE
  $<BUILD_INTERFACE:${pcre2_BINARY_DIR}/interface>
  $<BUILD_INTERFACE:${darts_clone_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${flatbuffers_SOURCE_DIR}/include>
  $<BUILD_INTERFACE:${WDYM_GENERATED_DIR}>)
set_target_properties(wdym PROPERTIES POSITION_INDEPENDENT_CODE ON)

if (WDYM_BUILD_PYTHON OR WDYM_GENERATE_TYPESCRIPT_TYPES)
  add_subdirectory(bindings)
endif()

if (WDYM_BUILD_PYTHON)
  add_subdirectory(bindings/python)
endif()

if (WDYM_GENERATE_TYPESCRIPT_TYPES OR WDYM_BUILD_WASM)
  add_subdirectory(bindings/typescript)
endif()

if (WDYM_BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

install(FILES
  ${unordered_dense_SOURCE_DIR}/include/ankerl/unordered_dense.h
  ${unordered_dense_SOURCE_DIR}/include/ankerl/stl.h
  DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wdym/third_party/ankerl)
target_include_directories(wdym SYSTEM PUBLIC
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/wdym/third_party>)

install(TARGETS wdym EXPORT wdymTargets
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  FILE_SET CXX_MODULES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/wdym)
install(EXPORT wdymTargets NAMESPACE wdym::
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/wdym
  CXX_MODULES_DIRECTORY modules)

file(WRITE ${PROJECT_BINARY_DIR}/wdymConfig.cmake
  "include(\"\${CMAKE_CURRENT_LIST_DIR}/wdymTargets.cmake\")\n")
write_basic_package_version_file(${PROJECT_BINARY_DIR}/wdymConfigVersion.cmake
  COMPATIBILITY SameMinorVersion)
install(FILES ${PROJECT_BINARY_DIR}/wdymConfig.cmake ${PROJECT_BINARY_DIR}/wdymConfigVersion.cmake
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/wdym)
