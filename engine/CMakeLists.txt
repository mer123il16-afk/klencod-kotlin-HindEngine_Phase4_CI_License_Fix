cmake_minimum_required(VERSION 3.18)

find_package(ZLIB REQUIRED)

add_library(hind_engine STATIC
    src/Log.cpp
    src/Ids.cpp
    src/Json.cpp
    src/FileSystem.cpp
    src/Component.cpp
    src/Scene.cpp
    src/AssetDatabase.cpp
    src/Project.cpp
    src/EngineSession.cpp
    src/editor/Command.cpp
    src/editor/EditorCamera.cpp
    src/editor/Gizmo.cpp
    src/editor/Editor.cpp
    src/editor/SceneViewRender.cpp
    src/editor/Layout.cpp
    src/editor/EditorApi.cpp
    src/import/Zip.cpp
    src/import/MeshIO.cpp
    src/import/Probes.cpp
    src/import/ImportManager.cpp
    src/import/UnityPackage.cpp
    src/import/UnityYaml.cpp
    src/import/UnityConvert.cpp)

target_include_directories(hind_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(hind_engine PUBLIC ZLIB::ZLIB)
target_compile_features(hind_engine PUBLIC cxx_std_17)
set_target_properties(hind_engine PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(NOT MSVC)
    target_compile_options(hind_engine PRIVATE -Wall -Wextra)
endif()
