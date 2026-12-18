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
if(MDLITE_USE_CMARK_GFM AND NOT MDLITE_FORCE_BUNDLED_RENDERER)
  find_package(PkgConfig QUIET)
  if(PkgConfig_FOUND)
    pkg_check_modules(CMARK_GFM QUIET IMPORTED_TARGET libcmark-gfm)
  endif()
  if(NOT CMARK_GFM_FOUND)
    # Fallback: procura manualmente (ex.: prefixo fora do caminho padrão).
    find_path(CMARK_GFM_INCLUDE_DIR cmark-gfm.h)
    find_library(CMARK_GFM_LIB NAMES cmark-gfm)
    find_library(CMARK_GFM_EXT_LIB NAMES cmark-gfm-extensions)
    if(CMARK_GFM_INCLUDE_DIR AND CMARK_GFM_LIB AND CMARK_GFM_EXT_LIB)
      set(CMARK_GFM_FOUND TRUE)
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
  if(TARGET PkgConfig::CMARK_GFM)
    target_link_libraries(mdlite_core PUBLIC PkgConfig::CMARK_GFM)
  else()
    target_include_directories(mdlite_core PUBLIC ${CMARK_GFM_INCLUDE_DIR})
    target_link_libraries(mdlite_core PUBLIC ${CMARK_GFM_LIB} ${CMARK_GFM_EXT_LIB})
  endif()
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
set(APP_ID io.github.seuusuario.MdLite) # TODO: substituir "seuusuario" pelo seu usuário GitHub

install(TARGETS MdLite RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${APP_ID}.desktop
  DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${APP_ID}.metainfo.xml
  DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES resources/${APP_ID}.svg
  DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
