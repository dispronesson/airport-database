add_library(smart_delegate STATIC
        smart_delegate.h
        smart_delegate.cpp
)

target_link_libraries(smart_delegate PUBLIC
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
        smart_table_model
)

target_include_directories(smart_delegate PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/..
        ${CMAKE_CURRENT_SOURCE_DIR}/../smart_table_model
)