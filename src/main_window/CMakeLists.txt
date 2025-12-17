add_library(main_window STATIC
        main_window.h
        main_window.cpp
        tree_view.h
)

target_link_libraries(main_window PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Sql     
)

target_link_libraries(main_window PRIVATE
        backup_dialog
)

target_include_directories(main_window PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)