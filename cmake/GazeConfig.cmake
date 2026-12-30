# A source package. Consumers use the very same targets and sources as Studio.
if(NOT TARGET Gaze::Runtime)
  get_filename_component(_gaze_root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
  set(GAZE_RUNTIME_ONLY ON)
  add_subdirectory("${_gaze_root}" "${CMAKE_CURRENT_BINARY_DIR}/gaze-sdk" EXCLUDE_FROM_ALL)
  unset(GAZE_RUNTIME_ONLY)
endif()
