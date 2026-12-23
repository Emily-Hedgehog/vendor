# Build from local sources only. Scope dependency settings to this directory.
set(CMAKE_DISABLE_FIND_PACKAGE_PkgConfig TRUE)
set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
foreach(flag GLFW_BUILD_DOCS GLFW_BUILD_EXAMPLES GLFW_BUILD_TESTS GLFW_INSTALL
        GLM_BUILD_LIBRARY GLM_BUILD_INSTALL GLM_BUILD_TESTS
        ASSIMP_BUILD_TESTS ASSIMP_BUILD_ASSIMP_TOOLS ASSIMP_INSTALL ASSIMP_WARNINGS_AS_ERRORS
        ASSIMP_BUILD_ALL_IMPORTERS_BY_DEFAULT ASSIMP_BUILD_USE_CCACHE ASSIMP_HUNTER_ENABLED
        USE_STATIC_MSVC_RUNTIME_LIBRARY ENABLE_ALL_WARNINGS OVERRIDE_CXX_FLAGS
        JPH_USE_DX12 JPH_USE_VK JPH_USE_MTL ENABLE_INSTALL INTERPROCEDURAL_OPTIMIZATION PROFILER_IN_DEBUG_AND_RELEASE)
    set(${flag} OFF CACHE BOOL "" FORCE)
endforeach()
foreach(flag ASSIMP_BUILD_GLTF_IMPORTER ASSIMP_NO_EXPORT ASSIMP_BUILD_ZLIB
        FT_DISABLE_ZLIB FT_DISABLE_BZIP2 FT_DISABLE_PNG FT_DISABLE_HARFBUZZ FT_DISABLE_BROTLI)
    set(${flag} ON CACHE BOOL "" FORCE)
endforeach()

add_library(glad STATIC glad/src/gl.c)
target_include_directories(glad PUBLIC glad/include)
add_subdirectory(glfw)
add_subdirectory(glm)
add_subdirectory(freetype)
add_subdirectory(assimp)
add_subdirectory(Jolt/Build)
if(MSVC)
    # MSVC fast math can cause transformed rays to miss the entrance mesh.
    set_source_files_properties(Jolt/Jolt/Physics/Collision/TransformedShape.cpp
        TARGET_DIRECTORY Jolt PROPERTIES
        COMPILE_OPTIONS /fp:precise
        SKIP_PRECOMPILE_HEADERS ON)
    target_compile_options(assimp PRIVATE /MP6)
    target_compile_options(freetype PRIVATE /MP4 /utf-8)
endif()


