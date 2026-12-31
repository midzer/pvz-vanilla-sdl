#!/bin/bash
# Builds the web version into dist/
# usage: web/build.sh [more CMake options, e.g. -DPVZ_TEST_HELPER=ON]
#
# EMSDK        the Emscripten SDK
# OPENMPT_SRC  the source of libopenmpt 0.8 or later, only needed for the first build
# BUILD, DIST  other folders than build-web and dist
set -e
cd "$(dirname "$0")/.."

EMSDK=${EMSDK:-$HOME/git/vendor/emsdk}
BUILD=${BUILD:-build-web}
DIST=${DIST:-dist}
OPENMPT=$PWD/build-web/openmpt
EMSDK_QUIET=1 source "$EMSDK/emsdk_env.sh"

if [ ! -f "$OPENMPT/bin/libopenmpt.a" ]; then
	if [ ! -d "$OPENMPT" ]; then
		if [ ! -d "$OPENMPT_SRC" ]; then
			echo "Please set OPENMPT_SRC to the source of libopenmpt (https://lib.openmpt.org)" >&2
			exit 1
		fi
		mkdir -p "$OPENMPT"
		tar -C "$OPENMPT_SRC" --exclude=.git --exclude=./bin --exclude='*.o' --exclude='./*/*.d' -cf - . | tar -C "$OPENMPT" -xf -
	fi
	# As fast as possible, with the exceptions of WebAssembly and without the MP3 decoder
	sed -i 's/ --use-port=mpg123//; s/ -DMPT_WITH_MPG123//; /^NO_MINIMP3=1/d; /DISABLE_EXCEPTION_CATCHING=0/d;
		s/ += -Oz/ += -O3 -msimd128 -fwasm-exceptions/' "$OPENMPT/build/make/config-emscripten.mk"
	mkdir -p "$OPENMPT/bin"
	emmake make -C "$OPENMPT" -j4 CONFIG=emscripten EMSCRIPTEN_PORTS=1 STATIC_LIB=1 SHARED_LIB=0 EXAMPLES=0 OPENMPT123=0 TEST=0 \
		NO_PORTAUDIO=1 NO_PORTAUDIOCPP=1 NO_PULSEAUDIO=1 NO_SDL2=1 NO_FLAC=1 NO_SNDFILE=1 NO_MPG123=1
fi

# Only the files that the game reads
mkdir -p "$BUILD"
CHANGES=$(rsync -ai --delete --exclude='*.js' --exclude='*.swf' --exclude='*.sig' --exclude=PATCH "${ASSETS:-res}/" "$BUILD/res/")
[ -z "$CHANGES" ] || rm -f "$BUILD/index.js"

emcmake cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=Release -DWEB_ASSETS="$PWD/$BUILD/res" -DOPENMPT_DIR="$OPENMPT" "$@"
ninja -C "$BUILD"

mkdir -p "$DIST"
cp "$BUILD"/index.{js,wasm,data} "$DIST/"
SIZE=$(cat "$DIST"/index.{js,wasm,data} | wc -c)
sed "s/@DOWNLOAD_SIZE@/$((SIZE / 1000000))/" web/index.html > "$DIST/index.html"
ls -l "$DIST"
