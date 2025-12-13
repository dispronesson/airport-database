add_library(connect_dialog STATIC
        connect_dialog.h
        connect_dialog.cpp
)

target_link_libraries(connect_dialog PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        Qt6::Sql     
)

target_include_directories(connect_dialog PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)