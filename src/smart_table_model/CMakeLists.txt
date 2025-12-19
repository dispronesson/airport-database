add_library(smart_table_model STATIC
        smart_table_model.h
        smart_table_model.cpp
)

target_link_libraries(smart_table_model PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Sql
)

target_include_directories(smart_table_model PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
)