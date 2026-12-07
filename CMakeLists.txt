cmake_minimum_required(VERSION 3.16)
project(FaceExpressions VERSION 0.1.0 LANGUAGES CXX)

# Native build of the library core: used by the tests, the simulator and the live preview.
add_library(faceexpressions src/Face.cpp src/Shapes.cpp src/Render.cpp)
target_include_directories(faceexpressions PUBLIC src)
set_target_properties(faceexpressions PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED YES CXX_EXTENSIONS NO)
if(MSVC)
    target_compile_options(faceexpressions PRIVATE /W4 /WX /wd4244)
else()
    target_compile_options(faceexpressions PRIVATE -Wall -Wextra -Werror)
endif()

enable_testing()
add_executable(faceexpressions_tests tests/test_face.cpp)
target_link_libraries(faceexpressions_tests PRIVATE faceexpressions)
target_compile_features(faceexpressions_tests PRIVATE cxx_std_17)
add_test(NAME animation_and_rendering COMMAND faceexpressions_tests)

add_subdirectory(tools/simulator)
