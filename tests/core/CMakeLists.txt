add_executable(pd_core_tests
    test_main.cpp
    test_json.cpp
    test_catalog.cpp
    test_source_sizing.cpp
    test_evs.cpp
    test_circuit.cpp
    test_advise.cpp
    test_document.cpp
    test_evs_drawing.cpp
    test_charges.cpp
    test_structures.cpp
    test_drawing.cpp
    test_soils.cpp
    test_report.cpp
    test_project.cpp
    test_user_layer.cpp
)

target_link_libraries(pd_core_tests PRIVATE pd_core)
target_compile_definitions(pd_core_tests PRIVATE PD_SOURCE_DIR="${PROJECT_SOURCE_DIR}")

add_test(NAME pd_core_tests COMMAND pd_core_tests)
