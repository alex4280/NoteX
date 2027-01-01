# Отдельные цели без возможности подмены источника в выпускаемой программе.
set(lab "${CMAKE_CURRENT_BINARY_DIR}/update-fixtures")
set(service "${CMAKE_CURRENT_SOURCE_DIR}/src/application/windows/update_service.cpp")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${service}")
file(READ "${service}" source)
string(REPLACE "https://github.com/" "http://127.0.0.1:38473/" source "${source}")
string(REPLACE "https://api.github.com/" "http://127.0.0.1:38473/" source "${source}")
string(FIND "${source}" "bool trusted(" start)
string(FIND "${source}" "QString networkError(" end)
string(SUBSTRING "${source}" 0 ${start} prefix)
string(SUBSTRING "${source}" ${end} -1 suffix)
file(GENERATE OUTPUT "${lab}/local_service.cpp" CONTENT
    "${prefix}bool trusted(const QUrl& u) {return u.isValid() && u.scheme()==\"http\" && u.host()==\"127.0.0.1\" && u.port()==38473 && u.userInfo().isEmpty();}\n${suffix}")
add_custom_command(OUTPUT "${lab}/update-key.xml"
    COMMAND "${NOTEX_PWSH}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/windows/update-lab.ps1"
        -Build "${CMAKE_CURRENT_BINARY_DIR}" -Keys
    VERBATIM)
set_source_files_properties("${lab}/update-key.xml" PROPERTIES GENERATED TRUE QT_RESOURCE_ALIAS update-key.xml)
set_source_files_properties(resources/application/install.ps1 PROPERTIES QT_RESOURCE_ALIAS install.ps1)
add_custom_target(notex_update_lab)
foreach(patch IN ITEMS 4 5)
    set(number "0.1.${patch}")
    set(dir "${lab}/${number}")
    set(target "notex_lab_${patch}")
    notex_launcher(${target}_boot "${number}" "${dir}/launcher/$<0:unused>")
    set_target_properties(${target}_boot PROPERTIES EXCLUDE_FROM_ALL TRUE)
    qt_add_executable(${target} WIN32 src/main.cpp "${lab}/local_service.cpp" resources/application/NoteX.rc)
    set_target_properties(${target} PROPERTIES EXCLUDE_FROM_ALL TRUE
        RUNTIME_OUTPUT_DIRECTORY "${dir}/editor/$<0:unused>" OUTPUT_NAME NoteX)
    target_compile_definitions(${target} PRIVATE NOTEX_VERSION="${number}" NOTEX_VERSION_MAJOR=0
        NOTEX_VERSION_MINOR=1 NOTEX_VERSION_PATCH=${patch} NOTEX_BUILD_DATE="${NOTEX_BUILD_DATE}")
    target_link_libraries(${target} PRIVATE notex_application)
    notex_enable_warnings(${target})
    qt_add_resources(${target} "${target}_resources" PREFIX "/"
        FILES "${lab}/update-key.xml" resources/application/install.ps1)
    qt_add_resources(${target} "${target}_icon" PREFIX "/application" BASE "resources/application"
        FILES resources/application/NoteX.ico)
    add_custom_target(${target}_package
        COMMAND "${NOTEX_PWSH}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/windows/package.ps1"
            -Build "${CMAKE_CURRENT_BINARY_DIR}" -Configuration "$<CONFIG>" -Version "${number}" -Lab "${dir}"
        VERBATIM)
    add_dependencies(${target}_package ${target} ${target}_boot notex_runtime)
    add_dependencies(notex_update_lab ${target}_package)
endforeach()
add_custom_command(TARGET notex_update_lab POST_BUILD
    COMMAND "${NOTEX_PWSH}" -NoProfile -File "${CMAKE_CURRENT_SOURCE_DIR}/tools/windows/update-lab.ps1"
        -Build "${CMAKE_CURRENT_BINARY_DIR}" VERBATIM)
