find_package(Python 3.12 COMPONENTS Interpreter Development.Module REQUIRED
  OPTIONAL_COMPONENTS Development.SABIModule)

FetchContent_Declare(nanobind
  GIT_REPOSITORY https://github.com/wjakob/nanobind.git
  GIT_TAG        v3.1.0
  GIT_SHALLOW    TRUE
  EXCLUDE_FROM_ALL
  SYSTEM
)
FetchContent_MakeAvailable(nanobind)

nanobind_add_module(wdym_ext NB_STATIC STABLE_ABI NOMINSIZE wdym_binding.cpp)
target_link_libraries(wdym_ext PRIVATE wdym::wdym wdym_binding_reflection)
# nanobind's old CMake policy range turns off module scanning for its targets
set_target_properties(wdym_ext PROPERTIES CXX_SCAN_FOR_MODULES ON)

nanobind_add_stub(wdym_ext_stub
  MODULE wdym_ext
  OUTPUT wdym_ext.pyi
  MARKER_FILE py.typed
  PYTHON_PATH $<TARGET_FILE_DIR:wdym_ext>
  DEPENDS wdym_ext
)

install(TARGETS wdym_ext LIBRARY DESTINATION wdym COMPONENT python EXCLUDE_FROM_ALL)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/wdym_ext.pyi ${CMAKE_CURRENT_BINARY_DIR}/py.typed
  DESTINATION wdym COMPONENT python EXCLUDE_FROM_ALL)
