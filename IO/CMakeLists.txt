
add_library(IO STATIC)
add_library(GViS::IO ALIAS IO)
set(IO_BIN
BIN/BINReader.h
BIN/BINReader.cpp

# BINWriter is not implemented yet; keep it out of production targets.
# BIN/BINWriter.h
# BIN/BINWriter.cpp
)
# IO_GRD
# IO_HDF5
target_sources(IO PUBLIC
            ReaderFactory.cpp
            ReaderFactory.h
            ReadResult.h
            SchemePresets.h
            SchemePresets.cpp
            PhysicalUnitsIniReader.h
            PhysicalUnitsIniReader.cpp
            ${IO_BIN}
)   

target_include_directories(IO PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(IO PUBLIC
        GViS::Common
        Qt6::Core
        OpenMP::OpenMP_CXX
)

if(ENABLE_TESTS)
    add_subdirectory(BIN/Testing)
endif()