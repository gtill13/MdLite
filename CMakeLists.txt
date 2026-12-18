cmake_minimum_required(VERSION 3.16)
project(MdLite VERSION 0.1.0 LANGUAGES CXX DESCRIPTION "Editor de Markdown minimalista para Linux")

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

include(GNUInstallDirs)
include(CTest)

find_package(Qt6 REQUIRED COMPONENTS Widgets)

# --- cmark-gfm (opcional) -------------------------------------------------
# Se a lib estiver disponível no sistema, o preview usa cmark-gfm de verdade
# (Flatpak sempre compila a partir do fonte, ver o manisfesto).
# Sem ela, um renderer embutido com a mesma interface é usado -- os testes
# cobrem os dois caminhos (defina -DMDLITE_FORCE_BUNDLED_RENDERER=ON).
option(MDLITE_USE_CMARK_GFM "Usar cmark-gfm se disponível" ON)
option(MDLITE_FORCE_BUNDLED_RENDERER "Forçar o renderer embutido" OFF)

set(MDLITE_HAVE_CMARK_GFM OFF)
set(MDLITE_CMARK_INCLUDE_DIRS "")
set(MDLITE_CMARK_LIBS "")
if(MDLITE_USE_CMARK_GFM AND NOT MDLITE_FORCE_BUNDLED_RENDERER)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    # Sem IMPORTED_TARGET: resolvemos as bibliotecas explicitamente abaixo.
    pkg_check_modules(CMARK_GFM QUIET libcmark-gfm)
  endif()
  if(CMARK_GFM_FOUND)
    set(MDLITE_CMARK_INCLUDE_DIRS ${CMARK_GFM_INCLUDE_DIRS})
    set(_mdlite_cmark_hints ${CMARK_GFM_LIBRARY_DIRS})
  else()
    # Fallback: procura manualmente (ex.: prefixo fora do caminho padrão).
    find_path(CMARK_GFM_INCLUDE_DIR cmark-gfm.h)
    if(CMARK_GFM_INCLUDE_DIR)
      set(CMARK_GFM_FOUND TRUE)
      set(MDLITE_CMARK_INCLUDE_DIRS ${CMARK_GFM_INCLUDE_DIR})
      set(_mdlite_cmark_hints "")
    endif()
  endif()
  if(CMARK_GFM_FOUND)
    # O .pc do Debian/Ubuntu cita -lcmark-gfm-extensions, mas o symlink .so
    # só vem com libcmark-gfm-extensions-dev; sem ele, o ld falha no link.
    # Resolvendo os caminhos explicitamente, dá para cair para o renderer
    # embutido com um aviso claro em vez de um erro críptico do linker.
    find_library(MDLITE_CMARK_LIB NAMES cmark-gfm HINTS ${_mdlite_cmark_hints})
    find_library(MDLITE_CMARK_EXT_LIB NAMES cmark-gfm-extensions HINTS ${_mdlite_cmark_hints})
    if(MDLITE_CMARK_LIB AND MDLITE_CMARK_EXT_LIB)
      set(MDLITE_CMARK_LIBS ${MDLITE_CMARK_LIB} ${MDLITE_CMARK_EXT_LIB})
    else()
      message(WARNING "cmark-gfm encontrado, mas libcmark-gfm/libcmark-gfm-extensions não são linkáveis (no Debian/Ubuntu instale libcmark-gfm-dev + libcmark-gfm-extensions-dev). Usando o renderer embutido; apague o diretório de build e reconfigure após instalar.")
      set(CMARK_GFM_FOUND OFF)
    endif()
  endif()
endif()

# --- Núcleo (sem UI de janela): renderer, estatísticas e highlighter ----
add_library(mdlite_core STATIC
  src/MarkdownRenderer.cpp
  src/DocumentStats.cpp
  src/MarkdownHighlighter.cpp
)
add_library(MdLite::core ALIAS mdlite_core)
target_include_directories(mdlite_core PUBLIC src)
target_link_libraries(mdlite_core PUBLIC Qt6::Widgets)

if(CMARK_GFM_FOUND)
  set(MDLITE_HAVE_CMARK_GFM ON)
  target_compile_definitions(mdlite_core PUBLIC MDLITE_HAVE_CMARK_GFM=1)
  target_include_directories(mdlite_core PUBLIC ${MDLITE_CMARK_INCLUDE_DIRS})
  target_link_libraries(mdlite_core PUBLIC ${MDLITE_CMARK_LIBS})
  message(STATUS "MdLite: preview com cmark-gfm do sistema")
else()
  message(STATUS "MdLite: preview com renderer embutido (cmark-gfm não encontrado)")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(mdlite_core PRIVATE -Wall -Wextra)
endif()

# --- Aplicativo -------------------------------------------------------------
add_executable(MdLite
  src/main.cpp
  src/MainWindow.cpp
  resources/resources.qrc
)
target_link_libraries(MdLite PRIVATE MdLite::core)
set_target_properties(MdLite PROPERTIES OUTPUT_NAME MdLite)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(MdLite PRIVATE -Wall -Wextra)
endif()

# --- Testes -----------------------------------------------------------------
if(BUILD_TESTING)
  find_package(Qt6 REQUIRED COMPONENTS Test)
  add_executable(test_mdlite tests/test_mdlite.cpp)
  target_link_libraries(test_mdlite PRIVATE MdLite::core Qt6::Test)
  set_target_properties(test_mdlite PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
  add_test(NAME mdlite_tests COMMAND test_mdlite)
  set_tests_properties(mdlite_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

# --- Instalação ---------------------------------------------------------------
set(APP_ID io.github.gtill13.MdLite)

install(TARGETS MdLite RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${APP_ID}.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${APP_ID}.metainfo.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES resources/${APP_ID}.svg
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
