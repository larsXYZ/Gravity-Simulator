cmake_minimum_required(VERSION 3.3)

project(Gravity-Simulator)
set(Gravity_Simulator_VERSION_MAJOR 1)
set(Gravity_Simulator_VERSION_MINOR 5)
set(Gravity_Simulator_VERSION_PATCH 0)
set(Gravity_Simulator_HOMEPAGE_URL "https://www.youtube.com/@LarsGames_")
set(Gravity_Simulator_DESCRIPTION "A simple 2D gravity simulator")

set(CMAKE_CXX_STANDARD 20) 
set(CMAKE_CXX_STANDARD_REQUIRED True) 
set(CMAKE_CXX_EXTENSIONS OFF)

set(TGUI_BUILD_GUI_BUILDER False)

set(SFML_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/SFML/Include)
set(TGUI_INCLUDE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/TGUI/Include)
set(SFML_DIR ${CMAKE_CURRENT_SOURCE_DIR}/SFML/)

set(TGUI_BACKEND "SFML_GRAPHICS")
# Everything except main.cpp is compiled once into a library that the game and
# the unit tests share.
file(GLOB_RECURSE CORE_SOURCE CONFIGURE_DEPENDS "src/*.cpp" "src/*.h")
list(FILTER CORE_SOURCE EXCLUDE REGEX "src/main\\.cpp$")

find_package(OpenMP)
find_package(OpenGL REQUIRED)

if(MSVC)
    add_compile_options(/MP)      # Compile files in parallel (also SFML and TGUI)
    add_compile_options($<$<CONFIG:Debug>:/ZI>)
    add_link_options($<$<CONFIG:Debug>:/INCREMENTAL>)

    # Optimization flags for Release builds
    add_compile_options($<$<CONFIG:Release>:/O2>)      # Maximize Speed
    add_compile_options($<$<CONFIG:Release>:/Oi>)      # Enable Intrinsic Functions
    add_compile_options($<$<CONFIG:Release>:/Ot>)      # Favor Fast Code
    add_compile_options($<$<CONFIG:Release>:/GL>)      # Whole Program Optimization
    add_compile_options($<$<CONFIG:Release>:/Gy>)      # Enable Function-Level Linking
    
    add_link_options($<$<CONFIG:Release>:/LTCG>)      # Link Time Code Generation
    add_link_options($<$<CONFIG:Release>:/OPT:REF>)   # Eliminate Unreferenced Data
    add_link_options($<$<CONFIG:Release>:/OPT:ICF>)   # Enable COMDAT Folding

    if(OpenMP_CXX_FOUND)
        add_compile_options($<$<CONFIG:Release>:${OpenMP_CXX_FLAGS}>)
        add_compile_options($<$<CONFIG:Debug>:${OpenMP_CXX_FLAGS}>)
    endif()
endif()

# Detect the target architecture
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(ARCHITECTURE "x64")
else()
    set(ARCHITECTURE "x86")
endif()

message(STATUS "Target architecture: ${ARCHITECTURE}")

add_subdirectory(SFML)
add_subdirectory(TGUI)

include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${SFML_INCLUDE_DIR} ${TGUI_INCLUDE_DIR})

add_library(GravityCore STATIC ${CORE_SOURCE})
target_precompile_headers(GravityCore PRIVATE
    <SFML/Graphics.hpp> <SFML/Network.hpp> <TGUI/TGUI.hpp> <TGUI/Backend/SFML-Graphics.hpp>
    <algorithm> <cmath> <map> <memory> <random> <sstream> <string> <unordered_map> <vector>)
target_link_libraries(GravityCore PUBLIC sfml-graphics
					sfml-window
					sfml-system
					sfml-audio
					sfml-network
					tgui
					OpenGL::GL
					${SFML_DEPENDENCIES})
if(OpenMP_CXX_FOUND)
    target_link_libraries(GravityCore PUBLIC OpenMP::OpenMP_CXX)
endif()

# Add executable with conditional subsystem
add_executable(Gravity-Simulator src/main.cpp src/utf8.manifest ${CMAKE_SOURCE_DIR}/resources/resources.rc)
target_link_libraries(Gravity-Simulator GravityCore)

set_target_properties(Gravity-Simulator PROPERTIES LINK_FLAGS_DEBUG "/DEBUG /SUBSYSTEM:CONSOLE")
set_target_properties(Gravity-Simulator PROPERTIES LINK_FLAGS_RELEASE "/SUBSYSTEM:WINDOWS")
set_target_properties(Gravity-Simulator PROPERTIES LINK_FLAGS_RELWITHDEBINFO "/DEBUG /SUBSYSTEM:WINDOWS")
set_target_properties(Gravity-Simulator PROPERTIES LINK_FLAGS_MINSIZEREL "/SUBSYSTEM:WINDOWS")

# Built on request only (--target UnitTests), so it does not slow down the game
# build or the installers.
add_executable(UnitTests EXCLUDE_FROM_ALL tests/unit/unit_tests.cpp)
target_link_libraries(UnitTests GravityCore)
set_target_properties(UnitTests PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
add_dependencies(UnitTests Gravity-Simulator) # its build copies the DLLs both need

# Set the output directory for binaries
set_target_properties(Gravity-Simulator  PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin
)

# Copy DLLs and runtime resources to output directory
add_custom_command(TARGET Gravity-Simulator  POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_BINARY_DIR}/SFML/lib ${CMAKE_BINARY_DIR}/bin
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_BINARY_DIR}/TGUI/lib ${CMAKE_BINARY_DIR}/bin
    # Copying leaves old files behind, and every file in scenarios/ is listed in the game.
    COMMAND ${CMAKE_COMMAND} -E rm -rf
    $<TARGET_FILE_DIR:Gravity-Simulator>/resources/scenarios ${CMAKE_BINARY_DIR}/scenarios
    # Runtime assets next to the executable (keeps resources/shaders/ layout).
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/resources $<TARGET_FILE_DIR:Gravity-Simulator>/resources
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    ${CMAKE_SOURCE_DIR}/resources/sansation.ttf $<TARGET_FILE_DIR:Gravity-Simulator>/sansation.ttf
    # Also keep resources available from the build root (used by packaging/install).
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${CMAKE_SOURCE_DIR}/resources ${CMAKE_BINARY_DIR}/
)

install(FILES ${CMAKE_BINARY_DIR}/sansation.ttf DESTINATION "./bin")
install(DIRECTORY resources DESTINATION "./bin")
install(TARGETS Gravity-Simulator)

set(CMAKE_INSTALL_OPENMP_LIBRARIES TRUE) # vcomp140.dll
include(InstallRequiredSystemLibraries)

set(CPACK_WIX_VERSION 4)
# Never change these: a new version replaces an installed one with the same number. Those of 1.4.0, so that it is replaced too.
if(ARCHITECTURE STREQUAL "x64")
    set(CPACK_WIX_UPGRADE_GUID "1F2D9908-EFD7-4103-846C-4AF76AC12DD1")
else()
    set(CPACK_WIX_UPGRADE_GUID "84C7F4EF-F38C-4EFE-8F1E-2FAFADC997D5")
endif()
set(CPACK_PACKAGE_NAME "Gravity-Simulator")
set(CPACK_PACKAGE_EXECUTABLES Gravity-Simulator "Gravity-Simulator")
set(CPACK_PACKAGE_VENDOR "Lars Games")
set(CPACK_PACKAGE_ICON  "${CMAKE_BINARY_DIR}/logo/logo.ico")
set(CPACK_PACKAGE_VERSION_MAJOR ${Gravity_Simulator_VERSION_MAJOR})
set(CPACK_PACKAGE_VERSION_MINOR ${Gravity_Simulator_VERSION_MINOR})
set(CPACK_PACKAGE_VERSION_PATCH ${Gravity_Simulator_VERSION_PATCH})
set(CPACK_PACKAGE_DESCRIPTION ${Gravity_Simulator_DESCRIPTION})
set(CPACK_PACKAGE_HOMEPAGE_URL ${Gravity_Simulator_HOMEPAGE_URL})
set(CPACK_CREATE_DESKTOP_LINKS Gravity-Simulator)
set(CPACK_RESOURCE_FILE_LICENSE "${CMAKE_SOURCE_DIR}/LICENSE.txt")
set(CPACK_MONOLITHIC_INSTALL TRUE)

include(CPack)