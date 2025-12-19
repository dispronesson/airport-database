add_library(backup_dialog STATIC
        backup_dialog.h
        backup_dialog.cpp
)

target_link_libraries(backup_dialog PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets 
        Qt6::Sql
)

target_include_directories(backup_dialog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)