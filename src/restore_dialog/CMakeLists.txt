add_library(restore_dialog STATIC
        restore_dialog.h
        restore_dialog.cpp
)

target_link_libraries(restore_dialog PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets 
        Qt6::Sql
)

target_include_directories(restore_dialog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)