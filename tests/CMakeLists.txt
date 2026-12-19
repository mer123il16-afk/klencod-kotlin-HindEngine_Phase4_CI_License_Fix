add_executable(hind_tests
    main.cpp
    test_core.cpp
    test_scene.cpp
    test_project.cpp
    test_assets.cpp
    test_session.cpp
    test_editor.cpp
    test_editor_api.cpp
    test_probes.cpp
    test_zip.cpp
    test_meshio.cpp
    test_import_manager.cpp
    test_import_api.cpp
    test_unitypackage.cpp
    test_unityyaml.cpp
    test_unityconvert.cpp
    test_csharp.cpp)
target_link_libraries(hind_tests PRIVATE hind_engine)
add_test(NAME hind_tests COMMAND hind_tests)
