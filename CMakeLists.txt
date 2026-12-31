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

if(NOT EMSCRIPTEN)
	find_package(PkgConfig REQUIRED)
	pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET sdl2 glesv2 libpng libjpeg zlib vorbisfile libopenmpt)
	target_link_libraries(pvz PRIVATE PkgConfig::DEPS)
	return()
endif()

# The web version, see web/build.sh
set(OPENMPT_DIR "${CMAKE_BINARY_DIR}/openmpt" CACHE PATH "libopenmpt with bin/libopenmpt.a, built with the same Emscripten")
set(WEB_ASSETS "${CMAKE_SOURCE_DIR}/res" CACHE PATH "The folder that is packed into index.data")
set(WEB_FLAGS -fwasm-exceptions -msimd128 --use-port=sdl2 --use-port=libpng --use-port=libjpeg --use-port=zlib --use-port=ogg --use-port=vorbis)
target_compile_options(pvz PRIVATE ${WEB_FLAGS} $<$<CONFIG:Release>:-O3 -flto>)
target_include_directories(pvz PRIVATE ${OPENMPT_DIR})
target_link_libraries(pvz PRIVATE ${OPENMPT_DIR}/bin/libopenmpt.a)
target_link_options(pvz PRIVATE ${WEB_FLAGS}
	$<$<CONFIG:Release>:-O3 -flto --closure=1 --closure-args=--externs=${CMAKE_SOURCE_DIR}/web/externs.js>
	-sSUPPORT_LONGJMP=wasm
	-sENVIRONMENT=web
	-sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=128MB
	-sSTACK_SIZE=1MB
	-sEXPORTED_RUNTIME_METHODS=stringToNewUTF8
	--preload-file ${WEB_ASSETS}@/res)
if(PVZ_TEST_HELPER)
	target_link_options(pvz PRIVATE --profiling-funcs)	# readable names in the browser's profiler
endif()
set_target_properties(pvz PROPERTIES OUTPUT_NAME index SUFFIX .js LINK_DEPENDS ${OPENMPT_DIR}/bin/libopenmpt.a)
