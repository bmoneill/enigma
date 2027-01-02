# Global Parameters
set(LIBRARY_NAME "enigma")

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

set(LIBRARY_BASE_PATH ".")

# Warnings for the library only (-Werror comes from ENIGMA_WERROR)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wmissing-prototypes -Wshadow")

set(LIBRARY_PUBLIC_SRC
 "${LIBRARY_BASE_PATH}/enigma/brute.c"
 "${LIBRARY_BASE_PATH}/enigma/crack.c"
 "${LIBRARY_BASE_PATH}/enigma/enigma.c"
 "${LIBRARY_BASE_PATH}/enigma/io.c"
 "${LIBRARY_BASE_PATH}/enigma/ioc.c"
 "${LIBRARY_BASE_PATH}/enigma/ngram.c"
 "${LIBRARY_BASE_PATH}/enigma/reflector.c"
 "${LIBRARY_BASE_PATH}/enigma/rotor.c"
 "${LIBRARY_BASE_PATH}/enigma/score.c"
)

set(LIBRARY_PUBLIC_HEADERS
 "${LIBRARY_BASE_PATH}/enigma/brute.h"
 "${LIBRARY_BASE_PATH}/enigma/common.h"
 "${LIBRARY_BASE_PATH}/enigma/crack.h"
 "${LIBRARY_BASE_PATH}/enigma/enigma.h"
 "${LIBRARY_BASE_PATH}/enigma/io.h"
 "${LIBRARY_BASE_PATH}/enigma/ioc.h"
 "${LIBRARY_BASE_PATH}/enigma/ngram.h"
 "${LIBRARY_BASE_PATH}/enigma/reflector.h"
 "${LIBRARY_BASE_PATH}/enigma/rotor.h"
 "${LIBRARY_BASE_PATH}/enigma/score.h"
)

# Getters and setters: optional, as the library does not use them itself
if(ENIGMA_ACCESSORS)
  list(APPEND LIBRARY_PUBLIC_SRC "${LIBRARY_BASE_PATH}/enigma/accessors.c")
  list(APPEND LIBRARY_PUBLIC_HEADERS "${LIBRARY_BASE_PATH}/enigma/accessors.h")
endif()

add_library(${LIBRARY_NAME} SHARED ${LIBRARY_PUBLIC_SRC})
add_library(${LIBRARY_NAME}_static STATIC ${LIBRARY_PUBLIC_SRC})
add_library(enigma::enigma ALIAS ${LIBRARY_NAME})
add_library(enigma::enigma_static ALIAS ${LIBRARY_NAME}_static)

set_target_properties(${LIBRARY_NAME} PROPERTIES
  VERSION ${PROJECT_VERSION}
  SOVERSION ${PROJECT_VERSION_MAJOR}.${PROJECT_VERSION_MINOR}
  EXPORT_NAME enigma)
# libenigma.a beside libenigma.so; MSVC would give both an enigma.lib
if(NOT MSVC)
  set_target_properties(${LIBRARY_NAME}_static PROPERTIES OUTPUT_NAME ${LIBRARY_NAME})
endif()

foreach(target ${LIBRARY_NAME} ${LIBRARY_NAME}_static)
  # Consumers write #include <enigma/enigma.h>, from the source tree or the install
  target_include_directories(${target} PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
  if(TEST)
    target_compile_definitions(${target} PRIVATE TEST)
  endif()
endforeach()

# The n-gram loader uses log10f()
find_library(MATH_LIBRARY m)
if(MATH_LIBRARY)
    target_link_libraries(${LIBRARY_NAME} PUBLIC ${MATH_LIBRARY})
    target_link_libraries(${LIBRARY_NAME}_static PUBLIC ${MATH_LIBRARY})
endif()

# OpenMP is optional. When available, enigma_crack_all() runs on all cores.
find_package(OpenMP COMPONENTS C)
if(OpenMP_C_FOUND)
    target_link_libraries(${LIBRARY_NAME} PUBLIC OpenMP::OpenMP_C)
    target_link_libraries(${LIBRARY_NAME}_static PUBLIC OpenMP::OpenMP_C)
endif()

# Installation: the libraries, headers, a CMake package (find_package(enigma)) and pkg-config
install(TARGETS ${LIBRARY_NAME} ${LIBRARY_NAME}_static
  EXPORT enigmaTargets
  LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
  ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
  RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES ${LIBRARY_PUBLIC_HEADERS} DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/enigma)

set(ENIGMA_CMAKE_DIR ${CMAKE_INSTALL_LIBDIR}/cmake/enigma)
install(EXPORT enigmaTargets NAMESPACE enigma:: DESTINATION ${ENIGMA_CMAKE_DIR})
set(ENIGMA_USES_OPENMP ${OpenMP_C_FOUND})
configure_package_config_file(enigmaConfig.cmake.in
  ${CMAKE_CURRENT_BINARY_DIR}/enigmaConfig.cmake
  INSTALL_DESTINATION ${ENIGMA_CMAKE_DIR})
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/enigmaConfigVersion.cmake
  COMPATIBILITY SameMinorVersion)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/enigmaConfig.cmake
  ${CMAKE_CURRENT_BINARY_DIR}/enigmaConfigVersion.cmake
  DESTINATION ${ENIGMA_CMAKE_DIR})

# pkg-config: the static library also needs libm and, when built with it, OpenMP
set(ENIGMA_PC_LIBS_PRIVATE "")
if(MATH_LIBRARY)
  string(APPEND ENIGMA_PC_LIBS_PRIVATE " -lm")
endif()
if(OpenMP_C_FOUND)
  string(APPEND ENIGMA_PC_LIBS_PRIVATE " ${OpenMP_C_FLAGS}")
endif()
if(IS_ABSOLUTE "${CMAKE_INSTALL_LIBDIR}")
  set(ENIGMA_PC_LIBDIR "${CMAKE_INSTALL_LIBDIR}")
else()
  set(ENIGMA_PC_LIBDIR "\${prefix}/${CMAKE_INSTALL_LIBDIR}")
endif()
if(IS_ABSOLUTE "${CMAKE_INSTALL_INCLUDEDIR}")
  set(ENIGMA_PC_INCLUDEDIR "${CMAKE_INSTALL_INCLUDEDIR}")
else()
  set(ENIGMA_PC_INCLUDEDIR "\${prefix}/${CMAKE_INSTALL_INCLUDEDIR}")
endif()
configure_file(libenigma.pc.in ${CMAKE_CURRENT_BINARY_DIR}/libenigma.pc @ONLY)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/libenigma.pc
  DESTINATION ${CMAKE_INSTALL_LIBDIR}/pkgconfig)
