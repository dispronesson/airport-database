cmake_minimum_required(VERSION 3.16)
project(dbmaster LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 COMPONENTS REQUIRED
        Core
        Gui
        Widgets
        Sql
)

add_subdirectory(src/connect_dialog)
add_subdirectory(src/main_window)
add_subdirectory(src/backup_dialog)
add_subdirectory(src/restore_dialog)
add_subdirectory(src/object_dialog)
add_subdirectory(src/column_dialog)
add_subdirectory(src/smart_table_model)
add_subdirectory(src/smart_delegate)

add_executable(dbmaster src/main.cpp resources/resources.qrc)
target_link_libraries(dbmaster PRIVATE
        main_window
)
