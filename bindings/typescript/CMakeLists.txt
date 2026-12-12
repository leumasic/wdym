if (WDYM_GENERATE_TYPESCRIPT_TYPES)
  set(WDYM_BINDINGS_GENERATED_DIR ${PROJECT_BINARY_DIR}/bindings)
  set(WDYM_BOUND_TYPES_HEADER ${WDYM_BINDINGS_GENERATED_DIR}/bound_types.h)
  set(WDYM_TYPESCRIPT_INTERFACES ${CMAKE_CURRENT_SOURCE_DIR}/interfaces.d.ts)

  add_executable(wdym_bindings_generator generate_bindings.cpp)
  target_link_libraries(wdym_bindings_generator PRIVATE wdym::wdym wdym_binding_reflection)

  add_custom_command(
    OUTPUT ${WDYM_BOUND_TYPES_HEADER} ${WDYM_TYPESCRIPT_INTERFACES}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${WDYM_BINDINGS_GENERATED_DIR}
    COMMAND wdym_bindings_generator ${WDYM_BOUND_TYPES_HEADER} ${WDYM_TYPESCRIPT_INTERFACES}
    DEPENDS wdym_bindings_generator
    VERBATIM)
  add_custom_target(wdym_bindings DEPENDS ${WDYM_BOUND_TYPES_HEADER} ${WDYM_TYPESCRIPT_INTERFACES})
endif()

if (WDYM_BUILD_WASM)
  if (NOT EMSCRIPTEN)
    message(FATAL_ERROR "WDYM_BUILD_WASM needs an Emscripten build; see bindings/typescript/build-wasm.sh")
  endif()

  set(WDYM_BINDINGS_GENERATED_DIR "" CACHE PATH "Directory of the bound_types.h a native build generated")

  add_executable(wdym_wasm wdym_binding.cpp)
  target_link_libraries(wdym_wasm PRIVATE wdym::wdym)
  target_include_directories(wdym_wasm PRIVATE ${WDYM_BINDINGS_GENERATED_DIR})
  target_link_options(wdym_wasm PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_ES6=1
    -sENVIRONMENT=web,worker,node
    -sALLOW_MEMORY_GROWTH=1)
  set_target_properties(wdym_wasm PROPERTIES
    OUTPUT_NAME wdym
    SUFFIX .mjs
    POSITION_INDEPENDENT_CODE ON
    RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/wasm)
endif()
