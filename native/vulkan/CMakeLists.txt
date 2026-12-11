cmake_minimum_required(VERSION 3.16)
project(WCWVulkanProbe LANGUAGES CXX)
find_package(Vulkan REQUIRED)
add_executable(WCWVulkanProbe probe.cpp)
target_compile_features(WCWVulkanProbe PRIVATE cxx_std_17)
target_link_libraries(WCWVulkanProbe PRIVATE Vulkan::Vulkan)
install(TARGETS WCWVulkanProbe RUNTIME DESTINATION .)

add_executable(WCWVulkanTextureTest texture_test.cpp)
target_compile_features(WCWVulkanTextureTest PRIVATE cxx_std_17)
target_link_libraries(WCWVulkanTextureTest PRIVATE Vulkan::Vulkan)
install(TARGETS WCWVulkanTextureTest RUNTIME DESTINATION .)

add_executable(WCWCachePolicyTest cache_policy_test.cpp)
target_compile_features(WCWCachePolicyTest PRIVATE cxx_std_17)
target_link_libraries(WCWCachePolicyTest PRIVATE Vulkan::Vulkan)
enable_testing()
add_test(NAME WCWCachePolicy COMMAND WCWCachePolicyTest)

install(TARGETS WCWCachePolicyTest RUNTIME DESTINATION .)

add_executable(WCWMeshTest mesh_test.cpp)
target_compile_features(WCWMeshTest PRIVATE cxx_std_17)
target_link_libraries(WCWMeshTest PRIVATE Vulkan::Vulkan)
add_test(NAME WCWMeshTopology COMMAND WCWMeshTest)
install(TARGETS WCWMeshTest RUNTIME DESTINATION .)

# vcpkg's glslang package provides CMake library targets, but does not
# necessarily ship the glslangValidator executable.
# Use glslang's CMake targets and build a small offline compiler instead.
find_package(glslang CONFIG REQUIRED)
add_executable(WCWShaderCompiler shader_compiler.cpp)
target_compile_features(WCWShaderCompiler PRIVATE cxx_std_17)
target_link_libraries(WCWShaderCompiler PRIVATE glslang::glslang glslang::SPIRV glslang::glslang-default-resource-limits)
set(WCW_SHADER_COMPILER "$<TARGET_FILE:WCWShaderCompiler>")
foreach(stage vert frag)
 set(src "${CMAKE_CURRENT_SOURCE_DIR}/shaders/mesh.${stage}")
 set(out "${CMAKE_CURRENT_BINARY_DIR}/shaders/mesh.${stage}.spv")
 add_custom_command(OUTPUT "${out}"
 COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
 COMMAND ${WCW_SHADER_COMPILER} "${src}" "${out}"
 DEPENDS "${src}" WCWShaderCompiler VERBATIM)
 list(APPEND WCW_SHADER_OUTPUTS "${out}")
endforeach()
add_custom_target(WCWShaders ALL DEPENDS ${WCW_SHADER_OUTPUTS})
install(FILES ${WCW_SHADER_OUTPUTS} DESTINATION shaders)

add_executable(WCWCAWRender caw_render.cpp)
target_compile_features(WCWCAWRender PRIVATE cxx_std_17)
target_link_libraries(WCWCAWRender PRIVATE Vulkan::Vulkan)
add_dependencies(WCWCAWRender WCWShaders)
install(TARGETS WCWCAWRender RUNTIME DESTINATION .)

add_library(WCWVulkanRenderer SHARED vulkan_dll.cpp)
target_compile_features(WCWVulkanRenderer PRIVATE cxx_std_17)
target_link_libraries(WCWVulkanRenderer PRIVATE Vulkan::Vulkan)
add_dependencies(WCWVulkanRenderer WCWShaders)
install(TARGETS WCWVulkanRenderer RUNTIME DESTINATION . LIBRARY DESTINATION .)

# Pin upstream meshoptimizer; static linkage avoids an extra runtime DLL.
include(FetchContent)
set(MESHOPT_BUILD_DEMO OFF CACHE BOOL "" FORCE)
set(MESHOPT_BUILD_GLTFPACK OFF CACHE BOOL "" FORCE)
set(MESHOPT_BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(meshoptimizer
 GIT_REPOSITORY https://github.com/zeux/meshoptimizer.git
 GIT_TAG v0.22
 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(meshoptimizer)
target_link_libraries(WCWVulkanRenderer PRIVATE meshoptimizer)
target_link_libraries(WCWMeshTest PRIVATE meshoptimizer)

add_executable(WCWMeshPoseTest animation/mesh_pose_test.cpp)
target_compile_features(WCWMeshPoseTest PRIVATE cxx_std_17)
add_test(NAME WCWMeshPose COMMAND WCWMeshPoseTest)

add_executable(WCWPaletteBankTest animation/palette_bank_test.cpp)
target_compile_features(WCWPaletteBankTest PRIVATE cxx_std_17)
add_test(NAME WCWPaletteBank COMMAND WCWPaletteBankTest)

add_executable(WCWCostumeNamesTest animation/costume_names_test.cpp)
target_compile_features(WCWCostumeNamesTest PRIVATE cxx_std_17)
add_executable(WCWCAWMenuNamesTest animation/caw_menu_names_test.cpp)
target_compile_features(WCWCAWMenuNamesTest PRIVATE cxx_std_17)
set(WCW_FLUFF_OVERLAY "" CACHE FILEPATH "Path to original FLUFF.OVR for name regression tests")
if(WCW_FLUFF_OVERLAY)
 if(NOT EXISTS "${WCW_FLUFF_OVERLAY}")
  message(FATAL_ERROR "WCW_FLUFF_OVERLAY does not exist")
 endif()
 add_test(NAME WCWCostumeNames COMMAND WCWCostumeNamesTest "${WCW_FLUFF_OVERLAY}")
 add_test(NAME WCWCAWMenuNames COMMAND WCWCAWMenuNamesTest "${WCW_FLUFF_OVERLAY}")
endif()

add_executable(WCWPlaybackClockTest animation/playback_clock_test.cpp)
target_compile_features(WCWPlaybackClockTest PRIVATE cxx_std_17)
add_test(NAME WCWPlaybackClock COMMAND WCWPlaybackClockTest)
