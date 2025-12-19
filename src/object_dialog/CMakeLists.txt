add_library(object_dialog STATIC
        object_dialog.h
        object_dialog.cpp
)

target_link_libraries(object_dialog PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets 
)

target_include_directories(object_dialog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)