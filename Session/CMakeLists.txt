if(ENABLE_TESTS)
    add_subdirectory(Testing)
endif()
add_library(Session STATIC)
add_library(GViS::Session ALIAS Session)
target_sources(Session PRIVATE 
    JsonProjectFormatCodec.h
    JsonProjectFormatCodec.cpp
    ProjectFormatFactory.h
    ProjectFormatFactory.cpp
    SessionStorage.h
    SessionStorage.cpp
    Reflection.cpp
    Reflection.h
  
    )

target_include_directories(Session PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(Session PUBLIC
            project_config
            GViS::Common
            Qt6::Widgets
)