set(BUILD_ID "$ENV{XCARET_BUILD_ID}")
if(NOT BUILD_ID)
  string(TIMESTAMP BUILD_ID "local-%Y%m%d-%H%M%SZ" UTC)
endif()
if(NOT BUILD_ID MATCHES "^[A-Za-z0-9._-]+$")
  message(FATAL_ERROR "Invalid build ID")
endif()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/version.txt" "${PROJECT_VERSION}")
add_custom_target(version
  COMMAND ${CMAKE_COMMAND} -E echo "XCaret ${PROJECT_VERSION} / ${BUILD_ID}"
  VERBATIM
)

set(ui_dir "${CMAKE_CURRENT_SOURCE_DIR}/src/settings/ui")
set(icon "${CMAKE_CURRENT_SOURCE_DIR}/src/resources/XCaret.ico")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  "${ui_dir}/settings.css" "${ui_dir}/settings.js" "${ui_dir}/i18n.js" "${icon}")
file(READ "${ui_dir}/settings.css" SETTINGS_CSS)
file(READ "${ui_dir}/i18n.js" I18N_JS)
file(READ "${ui_dir}/settings.js" SETTINGS_JS)
# Use the SVG in the about dialog so the artwork stays sharp at any scale.
set(logo "${CMAKE_CURRENT_SOURCE_DIR}/docs/logo-concepts/svg/D-corner.svg")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${logo}")
file(READ "${logo}" ABOUT_LOGO)
configure_file("${ui_dir}/settings.html" settings.html @ONLY)
configure_file(src/resources/app.rc.in app.rc @ONLY)
set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/app.rc" PROPERTY OBJECT_DEPENDS
  "${CMAKE_CURRENT_BINARY_DIR}/settings.html;${icon}")
