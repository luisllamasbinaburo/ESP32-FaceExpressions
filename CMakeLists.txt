cmake_minimum_required(VERSION 3.16)
project(FaceExpression VERSION 0.1.0 LANGUAGES CXX)

# Native build of the library core: used by the tests, the simulator and the live preview.
add_library(faceexpression src/Face.cpp src/Shapes.cpp src/Render.cpp)
target_include_directories(faceexpression PUBLIC src)
set_target_properties(faceexpression PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(faceexpression PRIVATE /W4 /WX /wd4244)
else()
    target_compile_options(faceexpression PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_executable(faceexpression_tests tests/test_face.cpp)
target_link_libraries(faceexpression_tests PRIVATE faceexpression)
target_compile_features(faceexpression_tests PRIVATE cxx_std_17)
add_test(NAME animation_and_rendering COMMAND faceexpression_tests)

add_subdirectory(tools/simulator)
