# XWK: real Kinect 360 support (libfreenect + ONNX Runtime pose model).
#
# Optional: built only when the local dependencies are present in
# deps/kinect (see docs/kinect.md). Without them XWK still builds, and
# --kinect=real falls back to the emulated standing player.

set(XWK_KINECT_DEPS "${PROJECT_SOURCE_DIR}/deps/kinect")
set(_freenect_lib "${XWK_KINECT_DEPS}/libfreenect/lib/freenect.lib")
set(_onnx_lib "${XWK_KINECT_DEPS}/onnxruntime/lib/onnxruntime.lib")

if(NOT WIN32 OR NOT EXISTS "${_freenect_lib}" OR NOT EXISTS "${_onnx_lib}")
  message(STATUS "XWK: Kinect sensor support disabled (no deps/kinect)")
  return()
endif()
message(STATUS "XWK: Kinect sensor support enabled (${XWK_KINECT_DEPS})")

add_library(xenia-kinect-real STATIC)
xe_platform_sources(xenia-kinect-real ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(xenia-kinect-real PRIVATE
  "${XWK_KINECT_DEPS}/libfreenect/include"
  "${XWK_KINECT_DEPS}/onnxruntime/include"
)
target_link_libraries(xenia-kinect-real
  PUBLIC xenia-base
  PRIVATE "${_freenect_lib}" "${_onnx_lib}"
)
# Load the sensor libraries only when --kinect=real is used, so the emulator
# starts even if the DLLs are missing.
target_link_libraries(xenia-kinect-real INTERFACE delayimp)
target_link_options(xenia-kinect-real INTERFACE
  "/DELAYLOAD:freenect.dll" "/DELAYLOAD:onnxruntime.dll")
xe_target_defaults(xenia-kinect-real)
# The tracker uses its own (non-Xenia) style and Windows headers.
target_compile_options(xenia-kinect-real PRIVATE /W3)

target_link_libraries(xenia-kernel PUBLIC xenia-kinect-real)
target_compile_definitions(xenia-kernel PRIVATE XWK_KINECT_REAL=1)

# Runtime files next to the executable.
set(_kinect_runtime_files
  "${XWK_KINECT_DEPS}/libfreenect/lib/freenect.dll"
  "${XWK_KINECT_DEPS}/libusb/libusb-1.0.dll"
  "${XWK_KINECT_DEPS}/onnxruntime/lib/onnxruntime.dll"
)
if(EXISTS "${XWK_KINECT_DEPS}/onnxruntime/lib/onnxruntime_providers_shared.dll")
  list(APPEND _kinect_runtime_files
    "${XWK_KINECT_DEPS}/onnxruntime/lib/onnxruntime_providers_shared.dll")
endif()
add_custom_target(xenia-kinect-real-runtime
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_kinect_runtime_files}
          "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>"
  COMMENT "Copying the Kinect sensor DLLs next to the executable"
)
add_dependencies(xenia-kernel xenia-kinect-real-runtime)
