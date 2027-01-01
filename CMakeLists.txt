cmake_minimum_required(VERSION 3.25)

project(NoteX VERSION 0.1.4 LANGUAGES CXX)

option(NOTEX_REQUIRE_MSVC_X64 "Require Windows MSVC x64 for the Windows presets" OFF)
if(NOTEX_REQUIRE_MSVC_X64 AND
        (NOT WIN32 OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "MSVC"))
    message(FATAL_ERROR "Windows presets require Microsoft MSVC x64. Use tools/windows/build.ps1.")
endif()

# Локальный override исправляет /showIncludes, если CMake неверно декодировал
# локализованный вывод MSVC. Без него Ninja не отслеживает зависимости заголовков.
if(MSVC AND DEFINED NOTEX_MSVC_SHOWINCLUDES_PREFIX)
    set(CMAKE_CL_SHOWINCLUDES_PREFIX "${NOTEX_MSVC_SHOWINCLUDES_PREFIX}")
endif()

if(WIN32)
    if(MSVC AND (NOT CMAKE_SIZEOF_VOID_P EQUAL 8
            OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64"))
        message(FATAL_ERROR "Windows MSVC builds require x64. Use tools/windows/build.ps1.")
    endif()
    enable_language(RC)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

# Папки запуска содержат приложение, зависимости и служебные данные; сборочные файлы находятся отдельно.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/libraries/$<CONFIG>")
set(CMAKE_PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/symbols/$<CONFIG>")
set(CMAKE_COMPILE_PDB_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/symbols/$<CONFIG>")

include(CTest)
find_package(Qt6 6.8.3 EXACT REQUIRED COMPONENTS Core Network PrintSupport Svg Widgets)
if(BUILD_TESTING)
    find_package(Qt6 6.8.3 EXACT REQUIRED COMPONENTS Test)
endif()

if(WIN32)
    set(NOTEX_PLATFORM_SOURCES
        src/ui/platform/windows_window_frame_controller.cpp
        src/ui/platform/windows_file_dialog.cpp
    )
else()
    set(NOTEX_PLATFORM_SOURCES
        src/ui/platform/qt_window_frame_controller.cpp
        src/ui/platform/qt_file_dialog.cpp
    )
endif()

function(notex_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8)
        target_link_options(${target} PRIVATE
            "$<$<CONFIG:Debug>:/ILK:${CMAKE_CURRENT_BINARY_DIR}/symbols/$<CONFIG>/${target}.ilk>")
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

add_library(notex_core STATIC
    src/core/disk_text_p.h
    src/core/document_file.cpp
    src/core/document_file.h
    src/core/document_state.cpp
    src/core/document_state.h
    src/core/document_types.h
    src/core/legacy_encoding.cpp
    src/core/legacy_encoding.h
    src/core/path_identity.cpp
    src/core/path_identity.h
)
target_include_directories(notex_core PUBLIC src)
target_link_libraries(notex_core PUBLIC Qt6::Core)
notex_enable_warnings(notex_core)
qt_add_resources(notex_core legacy_encodings
    PREFIX "/core"
    BASE "src/core"
    OPTIONS -no-compress
    FILES src/core/legacy_encoding_tables.bin
)

add_library(notex_ui STATIC
    src/ui/custom_color_palette.cpp
    src/ui/custom_color_palette.h
    src/ui/platform/file_dialog.h
    src/ui/animation_settings.cpp
    src/ui/animation_settings.h
    src/ui/animation_settings_page.cpp
    src/ui/animation_settings_page.h
    src/ui/appearance_color_settings.cpp
    src/ui/appearance_color_settings.h
    src/ui/application_palette.cpp
    src/ui/application_palette.h
    src/ui/command_bar.cpp
    src/ui/command_bar.h
    src/ui/command_bar_metrics.h
    src/ui/context_menu_style.cpp
    src/ui/context_menu_style.h
    src/ui/corner_radius_settings.cpp
    src/ui/corner_radius_settings.h
    src/ui/document_tab_bar.cpp
    src/ui/document_tab_bar.h
    src/ui/document_view.cpp
    src/ui/document_settings.cpp
    src/ui/document_settings.h
    src/ui/document_settings_page.cpp
    src/ui/document_settings_page.h
    src/ui/document_view.h
    src/ui/editor_shadow_settings.cpp
    src/ui/editor_shadow_settings.h
    src/ui/editor_shadow_paint.cpp
    src/ui/editor_shadow_paint.h
    src/ui/document_action_panel.cpp
    src/ui/document_action_panel.h
    src/ui/file_name_validation.cpp
    src/ui/file_name_validation.h
    src/ui/input_panel_widgets.cpp
    src/ui/input_panel_widgets.h
    src/ui/find_replace_dialog.cpp
    src/ui/find_replace_dialog.h
    src/ui/find_panel_appearance_settings.cpp
    src/ui/find_panel_appearance_settings.h
    src/ui/hover_delay.cpp
    src/ui/hover_delay.h
    src/ui/in_app_message_dialog.cpp
    src/ui/in_app_message_dialog.h
    src/ui/logical_pixel_font.cpp
    src/ui/logical_pixel_font.h
    src/ui/logical_pixel_font_editor.cpp
    src/ui/logical_pixel_font_editor.h
    src/ui/main_window.cpp
    src/ui/main_window.h
    src/ui/document_printing.cpp
    src/ui/print_panel.cpp
    src/ui/document_printing.h
    src/ui/menu_visibility_settings.cpp
    src/ui/menu_visibility_settings.h
    src/ui/status_bar_settings.h
    src/ui/message_appearance_settings.cpp
    src/ui/message_appearance_settings.h
    src/ui/message_appearance_page.cpp
    src/ui/message_appearance_page.h
    src/ui/message_text_label.cpp
    src/ui/message_text_label.h
    src/ui/notification_appearance_settings.cpp
    src/ui/notification_appearance_settings.h
    src/ui/notification_appearance_page.cpp
    src/ui/notification_appearance_page.h
    src/ui/settings_controls.cpp
    src/ui/settings_combo_popup.cpp
    src/ui/settings_combo_popup.h
    src/ui/settings_color_button.cpp
    src/ui/settings_color_button.h
    src/ui/settings_controls.h
    src/ui/settings_appearance.cpp
    src/ui/settings_appearance.h
    src/ui/settings_page.cpp
    src/ui/settings_page.h
    src/ui/settings_search_catalog.h
    src/ui/settings_changes.cpp
    src/ui/settings_changes.h
    src/ui/smooth_scroll.cpp
    src/ui/smooth_scroll.h
    src/ui/scroll_settings_page.cpp
    src/ui/tab_strip_animator.cpp
    src/ui/tab_strip_animator.h
    src/ui/rounded_scroll_bar.cpp
    src/ui/rounded_scroll_bar.h
    src/ui/rounded_surface_paint.cpp
    src/ui/rounded_surface_paint.h
    src/ui/text_editor.cpp
    src/ui/text_editor.h
    src/ui/theme_icon.h
    src/ui/title_bar.cpp
    src/ui/title_bar.h
    src/ui/title_bar_colors.h
    src/ui/title_bar_metrics.h
    src/ui/transient_notification.cpp
    src/ui/transient_notification.h
    src/ui/platform/window_button_vector_glyph.cpp
    src/ui/platform/window_button_visual_style.cpp
    src/ui/platform/window_button_visual_style.h
    src/ui/window_frame_controller.h
    ${NOTEX_PLATFORM_SOURCES}
)
target_include_directories(notex_ui PUBLIC src)
target_link_libraries(notex_ui PUBLIC notex_core Qt6::Widgets PRIVATE Qt6::Svg Qt6::PrintSupport)
if(WIN32)
    target_link_libraries(notex_ui PRIVATE dwmapi user32 gdi32 ole32 shell32 uuid)
endif()
notex_enable_warnings(notex_ui)

set(notex_themed_icons
    always-on-top.svg
    copy.svg
    cut.svg
    delete.svg
    find.svg
    full-screen.svg
    go-to-line.svg
    new-document.svg
    new-window.svg
    open.svg
    paste.svg
    pinned-document.svg
    print.svg
    print-all.svg
    replace.svg
    save-all.svg
    save-as.svg
    save.svg
    select-all.svg
    settings-category-general.svg
    settings-category-appearance.svg
    settings-category-developer.svg
    settings-category-editor.svg
    settings-category-format.svg
    settings-category-interface.svg
    settings-category-windows.svg
    settings.svg
    undo.svg
)
set(notex_themed_icon_files)
foreach(icon IN LISTS notex_themed_icons)
    list(APPEND notex_themed_icon_files "resources/icons/light/${icon}" "resources/icons/dark/${icon}")
endforeach()

qt_add_resources(notex_ui "notex_icons"
    PREFIX "/icons"
    BASE "resources/icons"
    # Небольшие SVG редко достигают штатного порога экономии rcc (70%).
    OPTIONS -threshold 5
    FILES
        ${notex_themed_icon_files}
        resources/icons/dropdown.svg
        resources/icons/settings-check.svg
        resources/icons/settings-warning.svg
        resources/icons/settings-down.svg
        resources/icons/settings-up.svg
)

# Оба шрифта регистрируются при каждом запуске. Для них сохраняем штатный порог rcc.
qt_add_resources(notex_ui "notex_fonts"
    PREFIX "/fonts"
    BASE "resources/fonts"
    FILES
        resources/fonts/GolosText.ttf
        resources/fonts/GolosText-OFL.txt
        resources/fonts/Inter.ttf
        resources/fonts/Inter-OFL.txt
)

add_library(notex_application STATIC
    src/application/portable_storage.cpp
    src/application/portable_storage.h
    src/application/portable_settings.cpp
    src/application/portable_settings.h
    src/application/application_coordinator.cpp
    src/application/application_coordinator.h
    src/application/application_controller.cpp
    src/application/application_controller.h
    src/application/single_instance_channel.cpp
    src/application/single_instance_channel.h
)
target_include_directories(notex_application PUBLIC src)
target_link_libraries(notex_application PUBLIC notex_ui Qt6::Network)
notex_enable_warnings(notex_application)

qt_add_executable(NoteX WIN32
    src/main.cpp
)
target_link_libraries(NoteX PRIVATE notex_application)
target_compile_definitions(NoteX PRIVATE NOTEX_VERSION="${PROJECT_VERSION}")
string(TIMESTAMP NOTEX_BUILD_DATE "%d.%m.%Y")
set_source_files_properties(src/application/windows/update_service.cpp PROPERTIES
    COMPILE_DEFINITIONS "NOTEX_VERSION=\"${PROJECT_VERSION}\";NOTEX_BUILD_DATE=\"${NOTEX_BUILD_DATE}\"")
notex_enable_warnings(NoteX)

if(WIN32)
    set(NOTEX_QT_APPLICATION_ICON resources/application/NoteX.ico)
else()
    set(NOTEX_QT_APPLICATION_ICON resources/application/NoteX.png)
endif()

qt_add_resources(NoteX "notex_application_icon"
    PREFIX "/application"
    BASE "resources/application"
    FILES
        ${NOTEX_QT_APPLICATION_ICON}
)

if(WIN32)
    function(notex_launcher target number directory)
        string(REPLACE "." ";" parts "${number}")
        list(GET parts 0 major)
        list(GET parts 1 minor)
        list(GET parts 2 patch)
        add_executable(${target} WIN32 src/application/windows/launcher.cpp resources/application/NoteX.rc)
        set_target_properties(${target} PROPERTIES AUTOMOC OFF MSVC_RUNTIME_LIBRARY "MultiThreaded"
            RUNTIME_OUTPUT_DIRECTORY "${directory}" OUTPUT_NAME "NoteX")
        target_compile_definitions(${target} PRIVATE NOTEX_BOOT NOTEX_VERSION="${number}"
            NOTEX_VERSION_MAJOR=${major} NOTEX_VERSION_MINOR=${minor} NOTEX_VERSION_PATCH=${patch})
        notex_enable_warnings(${target})
    endfunction()
    notex_launcher(notex_boot "${PROJECT_VERSION}" "${CMAKE_CURRENT_BINARY_DIR}/launcher/$<CONFIG>")
    target_compile_definitions(NoteX PRIVATE
        NOTEX_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
        NOTEX_VERSION_MINOR=${PROJECT_VERSION_MINOR}
        NOTEX_VERSION_PATCH=${PROJECT_VERSION_PATCH})
    target_sources(NoteX PRIVATE resources/application/NoteX.rc)
    target_sources(notex_application PRIVATE src/application/windows/update_service.cpp)
    qt_add_resources(NoteX "updater" PREFIX "/" BASE "resources/application"
        FILES resources/application/update-key.xml resources/application/install.ps1)
    set_property(SOURCE resources/application/NoteX.rc APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/${NOTEX_QT_APPLICATION_ICON};${CMAKE_CURRENT_SOURCE_DIR}/resources/application/recover_legacy.ps1")
endif()

function(notex_collect_msvc_runtime debug output)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS "")
    set(CMAKE_INSTALL_DEBUG_LIBRARIES ${debug})
    set(CMAKE_INSTALL_DEBUG_LIBRARIES_ONLY ${debug})
    # Windows supplies release UCRT; Debug also needs the SDK's ucrtbased.dll.
    set(CMAKE_INSTALL_UCRT_LIBRARIES ${debug})
    include(InstallRequiredSystemLibraries)
    if(NOT CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
        message(FATAL_ERROR "MSVC runtime DLLs were not found. Check CMake/toolset and SDK installation.")
    endif()
    set(${output} "${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}" PARENT_SCOPE)
endfunction()

if(MSVC)
    notex_collect_msvc_runtime(FALSE NOTEX_RELEASE_RUNTIME_LIBS)
    notex_collect_msvc_runtime(TRUE NOTEX_DEBUG_RUNTIME_LIBS)
endif()

function(notex_add_runtime deployment_target)
    if(NOT WIN32)
        return()
    endif()
    if(NOT TARGET Qt6::windeployqt)
        message(FATAL_ERROR "windeployqt is required to prepare the Windows runtime directory.")
    endif()
    set(executables "")
    foreach(target IN LISTS ARGN)
        list(APPEND executables "$<TARGET_FILE:${target}>")
    endforeach()
    list(GET ARGN 0 first_target)
    # В Qt 6.8.3 windeployqt --json игнорирует --exclude-plugins и --skip-plugin-types.
    set(release_plugins
        "$<TARGET_FILE:Qt6::QSchannelBackendPlugin>"
        "$<TARGET_FILE:Qt6::QWindowsIntegrationPlugin>"
        "$<TARGET_FILE:Qt6::QICOPlugin>"
        "$<TARGET_FILE:Qt6::QSvgPlugin>"
        "$<TARGET_FILE:Qt6::QSvgIconPlugin>")
    # Existing diagnostic executables are valid in the agent's test directory.
    if(first_target STREQUAL "NoteX")
        set(allow_extra_files FALSE)
    else()
        set(allow_extra_files TRUE)
    endif()
    # An ALL target runs even when the executable is current, restoring missing DLLs.
    # Each destination has one deployment target, so test DLLs are copied only once.
    add_custom_target(${deployment_target} ALL
        COMMAND ${CMAKE_COMMAND}
                "-DNOTEX_WINDEPLOYQT=$<TARGET_FILE:Qt6::windeployqt>"
                "-DNOTEX_LINKER=${CMAKE_LINKER}"
                "-DNOTEX_RELEASE_PLUGINS=${release_plugins}"
                "-DNOTEX_EXECUTABLES=${executables}"
                "-DNOTEX_RUNTIME_LIBS=$<IF:$<CONFIG:Debug>,${NOTEX_DEBUG_RUNTIME_LIBS},${NOTEX_RELEASE_RUNTIME_LIBS}>"
                "-DNOTEX_RUNTIME_DIR=$<TARGET_FILE_DIR:${first_target}>"
                "-DNOTEX_MANIFEST=${CMAKE_CURRENT_BINARY_DIR}/runtime/$<CONFIG>/${deployment_target}.files.txt"
                "-DNOTEX_CONFIGURATION=$<CONFIG>"
                "-DNOTEX_REQUIRE_MSVC=${MSVC}"
                "-DNOTEX_ALLOW_EXTRA_FILES=${allow_extra_files}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy_runtime.cmake"
        DEPENDS ${ARGN}
        COMMENT "Preparing runtime: ${deployment_target}"
        VERBATIM
    )
endfunction()
notex_add_runtime(notex_runtime NoteX)
if(TARGET notex_runtime)
    # Архивируем только файлы поставки, даже если NoteX уже создала data.
    find_program(NOTEX_PWSH pwsh HINTS "${CMAKE_CURRENT_SOURCE_DIR}/.tools/powershell-7.4" REQUIRED)
    add_custom_target(notex_package
        COMMAND "${NOTEX_PWSH}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/windows/package.ps1"
            -Build "${CMAKE_CURRENT_BINARY_DIR}" -Configuration "$<CONFIG>" -Version "${PROJECT_VERSION}"
        VERBATIM)
    add_dependencies(notex_package notex_runtime notex_boot)
endif()

if(BUILD_TESTING)
    set(NOTEX_TEST_REPORT_DIR "${CMAKE_CURRENT_BINARY_DIR}/reports")
    file(MAKE_DIRECTORY "${NOTEX_TEST_REPORT_DIR}")
    foreach(test_config IN LISTS CMAKE_CONFIGURATION_TYPES)
        file(MAKE_DIRECTORY "${NOTEX_TEST_REPORT_DIR}/${test_config}")
    endforeach()
    if(CMAKE_BUILD_TYPE)
        file(MAKE_DIRECTORY "${NOTEX_TEST_REPORT_DIR}/${CMAKE_BUILD_TYPE}")
    endif()

    function(notex_configure_test_output target)
        set_target_properties(${target} PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tests/$<CONFIG>")
        target_include_directories(${target} PRIVATE tests)
        target_compile_definitions(${target} PRIVATE
            NOTEX_TEST_ARTIFACT_ROOT="${CMAKE_CURRENT_BINARY_DIR}/test-artifacts/$<CONFIG>")
        set_property(GLOBAL APPEND PROPERTY NOTEX_TEST_TARGETS ${target})
    endfunction()

    qt_add_executable(notex_core_tests
        tests/core/document_file_tests.cpp
    )
    target_link_libraries(notex_core_tests PRIVATE notex_core Qt6::Test)
    notex_enable_warnings(notex_core_tests)
    notex_configure_test_output(notex_core_tests)

    add_test(NAME notex_core_tests COMMAND notex_core_tests
        -o -,txt
        -o "${NOTEX_TEST_REPORT_DIR}/$<CONFIG>/notex_core_tests.txt,txt")

    add_library(notex_ui_test_support STATIC
        tests/support/ui_test_support.cpp
        tests/support/ui_test_support.h
        tests/support/test_artifacts.h
    )
    target_include_directories(notex_ui_test_support PUBLIC tests)
    target_link_libraries(notex_ui_test_support PUBLIC notex_application Qt6::Test)
    notex_enable_warnings(notex_ui_test_support)

    if(WIN32)
        set(notex_gui_base_environment
            "QT_ENABLE_HIGHDPI_SCALING=0" "QT_SCREEN_SCALE_FACTORS=" "QT_FONT_DPI=96")
    endif()

    # Явные журналы сохраняют причину сбоя GUI-теста даже без консоли Windows.
    function(notex_add_ui_test target source)
        qt_add_executable(${target} ${source})
        target_link_libraries(${target} PRIVATE notex_application Qt6::Test ${ARGN})
        if(WIN32)
            target_link_libraries(${target} PRIVATE user32)
        endif()
        notex_enable_warnings(${target})
        notex_configure_test_output(${target})
        add_test(NAME ${target} COMMAND ${target}
            -o -,txt
            -o "${NOTEX_TEST_REPORT_DIR}/$<CONFIG>/${target}.xml,junitxml"
        )
        set_tests_properties(${target} PROPERTIES RESOURCE_LOCK notex_gui)
        if(WIN32)
            set_tests_properties(${target} PROPERTIES
                ENVIRONMENT "${notex_gui_base_environment};QT_SCALE_FACTOR=1")
        endif()
    endfunction()

    notex_add_ui_test(notex_ui_tests tests/ui/main_window_tests.cpp notex_ui_test_support)
    if(WIN32)
        include(tests/application/update_lab.cmake)
        notex_add_ui_test(notex_update_tests tests/application/update_tests.cpp)
        add_test(NAME notex_install_tests COMMAND "${NOTEX_PWSH}" -NoProfile -File
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/application/install_tests.ps1"
            -TestRoot "${CMAKE_CURRENT_BINARY_DIR}/test-artifacts/$<CONFIG>")
    endif()
    notex_add_ui_test(notex_document_tab_bar_tests tests/ui/document_tab_bar_tests.cpp
        notex_ui_test_support)
    notex_add_ui_test(notex_text_editor_tests tests/ui/text_editor_tests.cpp notex_ui_test_support)
    notex_add_ui_test(notex_document_view_tests tests/ui/document_view_tests.cpp)
    notex_add_ui_test(notex_window_frame_tests tests/ui/window_frame_tests.cpp notex_ui_test_support)
    notex_add_ui_test(notex_single_instance_channel_tests
        tests/application/single_instance_channel_tests.cpp)
    notex_add_ui_test(notex_portable_storage_tests tests/application/portable_storage_tests.cpp)
    target_compile_definitions(notex_portable_storage_tests PRIVATE
        NOTEX_PACKAGED_EXECUTABLE="$<TARGET_FILE:NoteX>")

    # Геометрию текста проверяем отдельно при целых и дробных масштабах Qt.
    foreach(scale_spec IN ITEMS "100:1" "125:1.25" "150:1.5" "200:2")
        string(REPLACE ":" ";" scale_parts "${scale_spec}")
        list(GET scale_parts 0 scale_percent)
        list(GET scale_parts 1 scale_factor)
        set(geometry_environment
            "QT_SCALE_FACTOR=${scale_factor}" "NOTEX_EXPECTED_DPR=${scale_factor}")
        if(WIN32)
            # Только тесты: исключаем системный множитель и унаследованные overrides Qt.
            list(APPEND geometry_environment ${notex_gui_base_environment})
        endif()
        set(geometry_test "notex_ui_text_geometry_${scale_percent}")
        add_test(NAME ${geometry_test} COMMAND ${CMAKE_COMMAND}
            "-DNOTEX_COMMAND_TEST=$<TARGET_FILE:notex_ui_tests>"
            "-DNOTEX_TAB_TEST=$<TARGET_FILE:notex_document_tab_bar_tests>"
            "-DNOTEX_EDITOR_TEST=$<TARGET_FILE:notex_text_editor_tests>"
            "-DNOTEX_SETTINGS_TEST=$<TARGET_FILE:notex_settings_page_tests>"
            "-DNOTEX_MESSAGE_TEST=$<TARGET_FILE:notex_message_appearance_tests>"
            "-DNOTEX_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
            "-DNOTEX_REPORT_DIR=${NOTEX_TEST_REPORT_DIR}/$<CONFIG>/text-geometry/${scale_percent}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/run_text_geometry.cmake"
        )
        set_tests_properties(${geometry_test} PROPERTIES
            ENVIRONMENT "${geometry_environment}"
            LABELS "ui;text-geometry"
            RESOURCE_LOCK notex_gui
        )
        if(WIN32)
            add_test(NAME notex_update_geometry_${scale_percent} COMMAND notex_update_tests geometry
                -o "${NOTEX_TEST_REPORT_DIR}/$<CONFIG>/update_geometry_${scale_percent}.txt,txt")
            set_tests_properties(notex_update_geometry_${scale_percent} PROPERTIES
                ENVIRONMENT "${geometry_environment}" LABELS "ui;text-geometry" RESOURCE_LOCK notex_gui)
        endif()
        set(scroll_geometry_test "notex_scroll_geometry_${scale_percent}")
        add_test(NAME ${scroll_geometry_test} COMMAND notex_smooth_scroll_tests
            settingsAreSearchableAndLive editorScrollReusesPixels -o -,txt
            -o "${NOTEX_TEST_REPORT_DIR}/$<CONFIG>/${scroll_geometry_test}.xml,junitxml")
        set_tests_properties(${scroll_geometry_test} PROPERTIES
            ENVIRONMENT "${geometry_environment}"
            LABELS "ui;text-geometry"
            RESOURCE_LOCK notex_gui
        )
    endforeach()

    notex_add_ui_test(notex_message_appearance_tests tests/ui/message_appearance_tests.cpp
        notex_ui_test_support)
    notex_add_ui_test(notex_settings_changes_tests tests/ui/settings_changes_tests.cpp
        notex_ui_test_support)
    notex_add_ui_test(notex_settings_page_tests tests/ui/settings_page_tests.cpp notex_ui_test_support)
    notex_add_ui_test(notex_smooth_scroll_tests tests/ui/smooth_scroll_tests.cpp notex_ui_test_support)
    notex_add_ui_test(notex_animation_settings_tests tests/ui/animation_settings_tests.cpp)
    notex_add_ui_test(notex_document_settings_tests tests/ui/document_settings_tests.cpp
        notex_ui_test_support)
    # Явный диагностический запуск, без нестабильных порогов времени/памяти в CTest.
    qt_add_executable(notex_resource_usage_probe tests/ui/resource_usage_probe.cpp)
    target_link_libraries(notex_resource_usage_probe PRIVATE notex_application Qt6::Test)
    notex_enable_warnings(notex_resource_usage_probe)
    notex_configure_test_output(notex_resource_usage_probe)
    get_property(test_targets GLOBAL PROPERTY NOTEX_TEST_TARGETS)
    notex_add_runtime(notex_test_runtime ${test_targets})
    if(TARGET notex_test_runtime)
        # Проверки портативности запускают подготовленный пакет NoteX.
        add_dependencies(notex_test_runtime notex_runtime)
    endif()
    add_test(NAME notex_runtime_layout COMMAND ${CMAKE_COMMAND}
        "-DNOTEX_RUNTIME_DIR=$<TARGET_FILE_DIR:NoteX>"
        "-DNOTEX_EXECUTABLE_NAME=$<TARGET_FILE_NAME:NoteX>"
        "-DNOTEX_MANIFEST=${CMAKE_CURRENT_BINARY_DIR}/runtime/$<CONFIG>/notex_runtime.files.txt"
        "-DNOTEX_WINDOWS_RUNTIME=${WIN32}"
        "-DNOTEX_REQUIRE_MSVC=${MSVC}"
        "-DNOTEX_CONFIGURATION=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_runtime_layout.cmake")
    add_test(NAME notex_runtime_checks COMMAND ${CMAKE_COMMAND}
        "-DNOTEX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DNOTEX_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/test-artifacts/$<CONFIG>/cmake"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/runtime_checks.cmake")
    add_test(NAME notex_configuration_checks COMMAND ${CMAKE_COMMAND}
        "-DNOTEX_SOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DNOTEX_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        "-DNOTEX_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/test-artifacts/$<CONFIG>/cmake"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/configuration_checks.cmake")
endif()
