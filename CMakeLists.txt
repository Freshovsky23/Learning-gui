cmake_minimum_required(VERSION 3.16)
project(QuizApp VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    add_compile_options(/Zc:__cplusplus /permissive-)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

qt_add_executable(QuizApp
    src/main.cpp
    src/models/Question.h
    src/models/Question.cpp
    src/models/QuizTest.h
    src/models/QuizTest.cpp
    src/services/StorageService.h
    src/services/StorageService.cpp
    src/services/TestManager.h
    src/services/TestManager.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    resources/resources.qrc
)

if(WIN32)
    target_sources(QuizApp PRIVATE app_icon.rc)
    set_target_properties(QuizApp PROPERTIES
        WIN32_EXECUTABLE TRUE
    )

    get_target_property(_qmake_exe Qt6::qmake IMPORTED_LOCATION)
    get_filename_component(_qt_bin_dir "${_qmake_exe}" DIRECTORY)
    find_program(WINDEPLOYQT_EXE windeployqt HINTS "${_qt_bin_dir}")

    if(WINDEPLOYQT_EXE)
        add_custom_command(TARGET QuizApp POST_BUILD
            COMMAND "${WINDEPLOYQT_EXE}" --no-translations --compiler-runtime "$<TARGET_FILE:QuizApp>"
            COMMENT "Kopiowanie bibliotek Qt i runtime (windeployqt)..."
        )
    endif()

    # Gwarancja obecności bibliotek MinGW na czystym Windowsie (pendrive / inny PC)
    if(MINGW)
        get_filename_component(_compiler_bin_dir "${CMAKE_CXX_COMPILER}" DIRECTORY)
        foreach(_dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll)
            if(EXISTS "${_compiler_bin_dir}/${_dll}")
                add_custom_command(TARGET QuizApp POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${_compiler_bin_dir}/${_dll}"
                        "$<TARGET_FILE_DIR:QuizApp>"
                )
            endif()
        endforeach()
    endif()
endif()

target_link_libraries(QuizApp PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Network
)

if(ANDROID)
    set_target_properties(QuizApp PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    )
endif()

# --- Testy jednostkowe (Qt Test - tylko Desktop) ---
if(NOT ANDROID)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()

    add_executable(QuizAppTests
        tests/unit/test_quizapp.cpp
        src/models/Question.cpp
        src/models/QuizTest.cpp
        src/services/StorageService.cpp
    )

    target_include_directories(QuizAppTests PRIVATE src)
    target_link_libraries(QuizAppTests PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Test
    )

    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
        target_compile_options(QuizAppTests PRIVATE --coverage)
        target_link_options(QuizAppTests PRIVATE --coverage)
    endif()

    add_test(NAME QuizAppTests COMMAND QuizAppTests)
endif()