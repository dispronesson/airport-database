add_library(main_window STATIC
        main_window.h
        main_window.cpp
)

target_link_libraries(main_window PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Sql     
)

target_link_libraries(main_window PRIVATE
        connect_dialog
        backup_dialog
        restore_dialog
        object_dialog
        column_dialog
        smart_table_model
        smart_delegate
)

target_include_directories(main_window PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)