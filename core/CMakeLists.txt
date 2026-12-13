# Calculation core: plain C++17, no Qt. Tested on the Mac, linked into the Qt app.
add_library(pd_core STATIC
    src/json.cpp
    src/catalog.cpp
    src/trace.cpp
    src/source_sizing.cpp
    src/evs.cpp
    src/network.cpp
    src/circuit.cpp
    src/recognize.cpp
    src/advise.cpp
    src/evs_document.cpp
    src/evs_drawing.cpp
    src/charges.cpp
    src/structures.cpp
    src/drawing.cpp
    src/structure_drawing.cpp
    src/soils.cpp
    src/soil_drawing.cpp
    src/report.cpp
    src/project.cpp
    src/choices.cpp
    src/user_layer.cpp
    src/io.cpp
)

target_include_directories(pd_core PUBLIC include)
