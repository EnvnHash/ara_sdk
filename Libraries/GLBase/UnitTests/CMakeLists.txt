cmake_minimum_required(VERSION 3.10)
project(GLBase_UnitTests VERSION 1.0 LANGUAGES CXX)

set(CMAKE_MODULE_PATH ${ARA_SDK_SOURCE_DIR}/Libraries/cmake/Modules)

include_directories(${ara_sdk_INCLUDE_DIRS})
include(UnitTestDependencies)

# add test source files
set(GLBASE_UT_SRC
    ContextSharing.cpp
    ContextSharingFbo.cpp
    CreateFbo.cpp
    CreateGLCtx.cpp
    CreateWindow.cpp
    DrawQuad.cpp
    FBOTest.cpp
    FreeImageTest.cpp
    GLBaseLifecycle.cpp
    GLRendererTest.cpp
    LoadTexture.cpp
    MemLeakTests/DrawQuadMemLeak.cpp
    NativeWindow.cpp
    PolygonSerialization.cpp
    PolygonSerializationHps.cpp
    PolygonTest.cpp
    ResourceFileLoading.cpp
    ThreadedWindow.cpp
    TypoGlyphMapTest.cpp
)

# per-class tests, grouped by area
foreach(area Asset GLUtils Geometry Math Window)
    file(GLOB AREA_SRC CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/${area}/*.cpp)
    list(APPEND GLBASE_UT_SRC ${AREA_SRC})
endforeach()

add_executable(${PROJECT_NAME} ${GLBASE_UT_SRC})
target_include_directories(${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})


# automatically scan for gtest macros in target
gtest_add_tests(TARGET ${PROJECT_NAME}
        TEST_SUFFIX .noArgs
        TEST_LIST noArgsTests
)

set(TARGET_LIBS ${ara_sdk_LIBRARIES} gmock_main gtest_main GLBase Utilities)

if (NOT ${CMAKE_BUILD_TYPE} MATCHES Debug OR ANDROID)
    list(APPEND TARGET_LIBS resources)
endif ()

target_link_libraries(${PROJECT_NAME} ${TARGET_LIBS})

include(ResCompInclude)

# copy test data to the executable dir
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/data ${CMAKE_CURRENT_BINARY_DIR}
)

FOREACH(binary ${ara_sdk_BINARIES})
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy ${binary} ${CMAKE_CURRENT_BINARY_DIR})
ENDFOREACH()

INSTALL(TARGETS ${PROJECT_NAME}
        DESTINATION ${CMAKE_CURRENT_BINARY_DIR} COMPONENT ${PROJECT_NAME} OPTIONAL)