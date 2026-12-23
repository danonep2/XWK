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

add_library(xwk-kinect-real STATIC)
xe_platform_sources(xwk-kinect-real ${CMAKE_CURRENT_SOURCE_DIR})
target_include_directories(xwk-kinect-real PRIVATE
  "${XWK_KINECT_DEPS}/libfreenect/include"
  "${XWK_KINECT_DEPS}/onnxruntime/include"
)
target_link_libraries(xwk-kinect-real
  PUBLIC xwk-base
  PRIVATE "${_freenect_lib}" "${_onnx_lib}"
)
# Load the sensor libraries only when --kinect=real is used, so the emulator
# starts even if the DLLs are missing.
target_link_libraries(xwk-kinect-real INTERFACE delayimp)
target_link_options(xwk-kinect-real INTERFACE
  "/DELAYLOAD:freenect.dll" "/DELAYLOAD:onnxruntime.dll")
xe_target_defaults(xwk-kinect-real)
# The tracker uses its own (non-Xenia) style and Windows headers.
target_compile_options(xwk-kinect-real PRIVATE /W3)

target_link_libraries(xwk-kernel PUBLIC xwk-kinect-real)
target_compile_definitions(xwk-kernel PRIVATE XWK_KINECT_REAL=1)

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
add_custom_target(xwk-kinect-real-runtime
  COMMAND ${CMAKE_COMMAND} -E make_directory
          "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different ${_kinect_runtime_files}
          "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/$<CONFIG>"
  COMMENT "Copying the Kinect sensor DLLs next to the executable"
)
add_dependencies(xwk-kernel xwk-kinect-real-runtime)
