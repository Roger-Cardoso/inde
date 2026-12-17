find_package(ZLIB REQUIRED)
pkg_check_modules(CARTOGRAPHY_GIO REQUIRED IMPORTED_TARGET gio-2.0)
pkg_check_modules(CARTOGRAPHY_CAIRO REQUIRED IMPORTED_TARGET cairomm-1.16)
pkg_check_modules(CARTOGRAPHY_GLIBMM REQUIRED IMPORTED_TARGET glibmm-2.68)
pkg_check_modules(CARTOGRAPHY_PANGO REQUIRED IMPORTED_TARGET pangocairo)

target_include_directories(inde_core PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cartography)
target_sources(inde_core PRIVATE
  cartography/authored_terrain.cpp
  cartography/cartography_project.cpp
  cartography/ecology.cpp
  cartography/ecology_editor.cpp
  cartography/ecology_store.cpp
  cartography/geometry_reads.cpp
  cartography/hydrology.cpp
  cartography/hydrology_store.cpp
  cartography/landscape.cpp
  cartography/procedural.cpp
  cartography/procedural_store.cpp
  cartography/real_provider.cpp
  cartography/regional_model.cpp
  cartography/unified_model.cpp)
target_link_libraries(inde_core PRIVATE PkgConfig::CARTOGRAPHY_GIO ZLIB::ZLIB)

add_library(inde_cartography_render STATIC
  cartography/compositor.cpp
  cartography/earth_archive.cpp
  cartography/earth_render.cpp
  cartography/region_authoring.cpp
  cartography/feature_atlas.cpp
  cartography/hydro_shapes.cpp
  cartography/regional_render.cpp
  cartography/river_profile.cpp
  cartography/vector_atlas.cpp)
target_link_libraries(inde_cartography_render PUBLIC inde_core PkgConfig::CARTOGRAPHY_CAIRO
  PRIVATE PkgConfig::CARTOGRAPHY_GIO PkgConfig::CARTOGRAPHY_GLIBMM PkgConfig::CARTOGRAPHY_PANGO ZLIB::ZLIB)

if(INDE_BUILD_CORE_TESTS)
  add_executable(inde_region_authoring_tests cartography/region_authoring_tests.cpp)
  target_link_libraries(inde_region_authoring_tests PRIVATE inde_cartography_render PkgConfig::GLIB)
  add_executable(inde_earth_render_tests cartography/earth_render_tests.cpp)
  target_link_libraries(inde_earth_render_tests PRIVATE inde_cartography_render)
  add_test(NAME inde_earth_render_tests COMMAND inde_earth_render_tests)
endif()

target_include_directories(inde PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/cartography)
target_sources(inde PRIVATE
  cartography/advanced_workspace.cpp
  cartography/earth_reference.cpp
  cartography/regional_workspace.cpp
  cartography/region_authoring_ui.cpp
  cartography/region_authoring_workspace.cpp
  cartography/unified_workspace.cpp
  cartography/workspace_integration.cpp
  cartography/workspace_layout.cpp)
target_link_libraries(inde PRIVATE inde_cartography_render)
configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/../recursos/cartografia-referencia/catalogo.json"
  "${CMAKE_BINARY_DIR}/cartografia-referencia/catalogo.json" COPYONLY)

# The atlas is part of every INDE installation, not an optional external pack.
set(INDE_CARTOGRAPHY_RESOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../recursos/cartografia-referencia")
execute_process(COMMAND ${Python3_EXECUTABLE}
  "${CMAKE_CURRENT_SOURCE_DIR}/../scripts/manutencao/verificar-cartografia-interna.py"
  "${INDE_CARTOGRAPHY_RESOURCES}" COMMAND_ERROR_IS_FATAL ANY OUTPUT_QUIET)
file(CREATE_LINK "${INDE_CARTOGRAPHY_RESOURCES}/mapas"
  "${CMAKE_BINARY_DIR}/cartografia-referencia/mapas" SYMBOLIC)
configure_file("${CMAKE_CURRENT_LIST_DIR}/CartographyVerify.cmake.in"
  "${CMAKE_BINARY_DIR}/cartografia-referencia/verify-install.cmake" @ONLY)
install(SCRIPT "${CMAKE_BINARY_DIR}/cartografia-referencia/verify-install.cmake")
