# Tests
# This file is included by the root CMakeLists.txt

# Test sources
set(TEST_HEADERS
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/catch.hpp
)

set(TEST_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/main.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_colormanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layerbitmap.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layercamera.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layermanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layersound.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layergroup.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_blendmode.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_layervector.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_object.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_filemanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_bitmapimage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_bitmapbucket.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_propertyinfo.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_qminiz.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_strokeengine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_legacybrushbehavior.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_toolsettings.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_vectorimage.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_viewmanager.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/src/test_util.cpp
)

set(TEST_RESOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/data/tests.qrc
)

# Create test executable with core_lib sources
add_executable(vibe2d_tests
    ${CORE_LIB_HEADERS}
    ${CORE_LIB_SOURCES}
    ${CORE_LIB_OBJCXX_SOURCES}
    ${CORE_LIB_RESOURCES}
    ${TEST_HEADERS}
    ${TEST_SOURCES}
    ${TEST_RESOURCES}
)

# Include directories
target_include_directories(vibe2d_tests PRIVATE
    ${CORE_LIB_INCLUDE_DIRS}
    ${CMAKE_CURRENT_SOURCE_DIR}/core_lib/ui
)

# Link libraries
target_link_libraries(vibe2d_tests PRIVATE
    Qt6::Core
    Qt6::Widgets
    Qt6::Gui
    Qt6::Xml
    Qt6::Multimedia
    Qt6::Svg
)

# Platform-specific libraries
if(APPLE)
    target_link_libraries(vibe2d_tests PRIVATE ${APPKIT_FRAMEWORK})
endif()

# Enable testing
enable_testing()
add_test(NAME vibe2d_tests COMMAND vibe2d_tests)
