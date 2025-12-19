add_library(column_dialog STATIC
        column_dialog.h
        column_dialog.cpp
)

target_link_libraries(column_dialog PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets 
)

target_include_directories(column_dialog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)