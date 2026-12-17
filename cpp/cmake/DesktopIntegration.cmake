# The base is EXCLUDE_FROM_ALL, so its install rules are not inherited.
# Install the active target and current metadata without editing frozen sources.
include(GNUInstallDirs)
if(INDE_PRIVATE_ICU_PREFIX)
  foreach(component icudata icuuc icui18n)
    set(private_library "${INDE_PRIVATE_ICU_PREFIX}/lib/lib${component}.so.74.2")
    if(NOT EXISTS "${private_library}")
      message(FATAL_ERROR "Private ICU 74.2 component missing: ${private_library}")
    endif()
    # Copy real regular files under their ABI names, without global symlinks.
    install(FILES "${private_library}" DESTINATION lib/inde RENAME "lib${component}.so.74")
  endforeach()
  install(FILES "${INDE_PRIVATE_ICU_PREFIX}/ICU-LICENSE.txt" DESTINATION share/doc/inde)
  install(FILES "${INDE_PRIVATE_ICU_PREFIX}/ICU-SOURCE.json" DESTINATION share/doc/inde)
endif()
install(TARGETS inde RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../packaging/io.github.inde.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../packaging/io.github.inde.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/mime/packages)
install(FILES ${INDE_FROZEN_SOURCE}/assets/inde.png
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../LICENSE
  ${CMAKE_CURRENT_LIST_DIR}/../../THIRD_PARTY_NOTICES.md
  DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/inde)
file(RELATIVE_PATH INDE_RESOURCES_RELATIVE
  "${CMAKE_INSTALL_FULL_BINDIR}" "${CMAKE_INSTALL_FULL_DATADIR}/inde")
execute_process(COMMAND ${Python3_EXECUTABLE} -c
  "import sys; print(repr(sys.argv[1]))" "${INDE_RESOURCES_RELATIVE}"
  OUTPUT_VARIABLE INDE_RESOURCES_RELATIVE_PY OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY)
configure_file(${CMAKE_CURRENT_LIST_DIR}/../../packaging/inde.in
  ${CMAKE_BINARY_DIR}/desktop/inde @ONLY)
install(PROGRAMS ${CMAKE_BINARY_DIR}/desktop/inde DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../packaging/application-x-inde-project.svg
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/mimetypes)
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../ambiente.py
  ${CMAKE_CURRENT_LIST_DIR}/../../publicacao.py ${CMAKE_CURRENT_LIST_DIR}/../../crud.py
  ${CMAKE_CURRENT_LIST_DIR}/../../ponte_inde.py ${CMAKE_CURRENT_LIST_DIR}/../../identidade_publica.py
  ${CMAKE_CURRENT_LIST_DIR}/../../importacao.py ${CMAKE_CURRENT_LIST_DIR}/../../importar_obra.py
  DESTINATION ${CMAKE_INSTALL_DATADIR}/inde)
install(DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/../../motor
  ${CMAKE_CURRENT_LIST_DIR}/../../interface ${CMAKE_CURRENT_LIST_DIR}/../../recursos
  DESTINATION ${CMAKE_INSTALL_DATADIR}/inde
  PATTERN __pycache__ EXCLUDE PATTERN "*.pyc" EXCLUDE)
install(FILES ${CMAKE_CURRENT_LIST_DIR}/../../servicos/comentarios/src/worker.mjs
  DESTINATION ${CMAKE_INSTALL_DATADIR}/inde/servicos/comentarios/src)
install(DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/../../servicos/comentarios/migrations/
  DESTINATION ${CMAKE_INSTALL_DATADIR}/inde/servicos/comentarios/migrations
  FILES_MATCHING PATTERN "*.sql")
# Existing import adapters look up this relative compatibility path.
install(TARGETS inde_web_bridge RUNTIME DESTINATION ${CMAKE_INSTALL_DATADIR}/inde/build-nativo)

# Package managers may refresh caches themselves (DESTDIR must never touch host caches).
configure_file(${CMAKE_CURRENT_LIST_DIR}/../../packaging/update-caches.cmake.in
  ${CMAKE_BINARY_DIR}/desktop/update-caches.cmake @ONLY)
install(SCRIPT ${CMAKE_BINARY_DIR}/desktop/update-caches.cmake)
