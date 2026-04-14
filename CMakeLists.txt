cmake_minimum_required(VERSION 3.20)
project(borealis_nwn_mdl VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Library sources
set(BOREALIS_NWN_MDL_SOURCES
    src/Loader.cpp
    src/BinaryParser.cpp
    src/BinaryWriter.cpp
    src/AsciiParser.cpp
    src/AsciiWriter.cpp
    src/AnimationPlayer.cpp
    src/MaterialLoader.cpp
    src/TxiLoader.cpp
    src/texture/TextureLoader.cpp
    src/texture/TgaLoader.cpp
    src/texture/DdsLoader.cpp
    src/texture/PltLoader.cpp
)

# Create static library
add_library(${PROJECT_NAME} STATIC ${BOREALIS_NWN_MDL_SOURCES})

# Add alias for cleaner usage
add_library(borealis::nwn::mdl ALIAS ${PROJECT_NAME})

# Public include directories
target_include_directories(${PROJECT_NAME}
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

# Dependencies
find_package(glm CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PUBLIC glm::glm)

# Compiler warnings
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(${PROJECT_NAME} PRIVATE
        -Wall -Wextra -Wpedantic
        -Wno-missing-field-initializers
    )
endif()

# Export compile features
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_23)

# Documentation option - ON if standalone, OFF if subdirectory
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    option(BOREALIS_NWN_MDL_BUILD_DOCS "Build documentation" ON)
else()
    option(BOREALIS_NWN_MDL_BUILD_DOCS "Build documentation" OFF)
endif()

if(BOREALIS_NWN_MDL_BUILD_DOCS)
    find_package(Doxygen)
    if(DOXYGEN_FOUND)
        configure_file(${CMAKE_CURRENT_SOURCE_DIR}/Doxyfile.in
                       ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile @ONLY)
        add_custom_target(borealis_nwn_mdl_docs
            COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile
            WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM)
    endif()
endif()
