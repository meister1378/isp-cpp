cmake_minimum_required(VERSION 3.13)
project(isp_cpp VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# OpenMP가 있으면 화소 루프를 멀티코어로 돌린다(없어도 빌드된다).
find_package(OpenMP)

add_library(isp
  src/raw_io.cpp
  src/black_level.cpp
  src/defect_pixel.cpp
  src/row_noise.cpp
  src/lens_shading.cpp
  src/white_balance.cpp
  src/demosaic.cpp
  src/color.cpp
  src/noise_reduction.cpp
  src/sharpen.cpp
  src/hdr.cpp
  src/lens_distortion.cpp
  src/auto_exposure.cpp
  src/config.cpp
  src/pipeline.cpp)
target_include_directories(isp PUBLIC include)
target_compile_options(isp PRIVATE -Wall -Wextra)
if(OpenMP_CXX_FOUND)
  target_link_libraries(isp PUBLIC OpenMP::OpenMP_CXX)
endif()

add_executable(isp_run apps/isp_run.cpp)
target_link_libraries(isp_run PRIVATE isp)

enable_testing()
add_executable(isp_tests tests/test_isp.cpp)
target_link_libraries(isp_tests PRIVATE isp)
add_test(NAME isp_tests COMMAND isp_tests)
