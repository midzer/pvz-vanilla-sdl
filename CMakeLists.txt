cmake_minimum_required(VERSION 3.16)
project(PlantsVsZombies CXX)

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
option(PVZ_TEST_HELPER "Take commands (clicks, screenshots, statistics) from a pipe, for tests" OFF)
option(PVZ_SANITIZE "Build with address and undefined behaviour sanitizers" OFF)

file(GLOB SOURCES CONFIGURE_DEPENDS
	main.cpp LawnApp.cpp Resources.cpp TestHelper.cpp
	Lawn/*.cpp Lawn/System/*.cpp Lawn/Widget/*.cpp
	SexyAppFramework/*.cpp Sexy.TodLib/*.cpp
	PakLib/*.cpp ImageLib/*.cpp)
# These are included by other files
list(FILTER SOURCES EXCLUDE REGEX "/(SWTri_|TodDrawTriangle)[^/]*\\.cpp$")
if(NOT EMSCRIPTEN)
	list(FILTER SOURCES EXCLUDE REGEX "/WebPage\\.cpp$")
endif()

add_executable(pvz ${SOURCES})
target_compile_options(pvz PRIVATE -fno-strict-aliasing -fwrapv)
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
	# DataArray and others clear the memory before they call the constructor
	target_compile_options(pvz PRIVATE -fno-lifetime-dse)
endif()
target_compile_definitions(pvz PRIVATE $<$<CONFIG:Debug>:_DEBUG>)
if(PVZ_TEST_HELPER)
	target_compile_definitions(pvz PRIVATE PVZ_TEST_HELPER)
endif()
if(PVZ_SANITIZE)
	target_compile_options(pvz PRIVATE -fsanitize=address,undefined -fno-sanitize=vptr -fsanitize-recover=address -fno-omit-frame-pointer)
	target_link_options(pvz PRIVATE -fsanitize=address,undefined)
endif()

find_package(PkgConfig REQUIRED)
pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET sdl2 glesv2 libpng libjpeg zlib vorbisfile libopenmpt)
target_link_libraries(pvz PRIVATE PkgConfig::DEPS)
