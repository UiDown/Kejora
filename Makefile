# make            : engine for this computer
# make release    : binaries for Linux, Windows, Android and macOS (needs: pip install ziglang)
# make test       : perft test
# make train      : network trainer
CXX      ?= clang++
NET       = net/kejora.net
FLAGS     = -O3 -std=c++17 -pthread -DJARINGAN='"$(NET)"'
SRC       = src/kejora.cpp
DEPS      = $(wildcard src/*) $(NET)
ZIG       = python3 -m ziglang c++
STACK     = -Wl,-z,stack-size=8388608

kejora: $(DEPS)
	$(CXX) $(FLAGS) -march=native $(SRC) -o $@

release: $(DEPS)
	mkdir -p dist
	$(ZIG) $(FLAGS) -s -static $(STACK) -target x86_64-linux-musl -mcpu=x86_64_v3 $(SRC) -o dist/kejora-linux-x86-64-avx2
	$(ZIG) $(FLAGS) -s -static $(STACK) -target x86_64-linux-musl -mcpu=x86_64 $(SRC) -o dist/kejora-linux-x86-64
	$(ZIG) $(FLAGS) -s -static -target x86_64-windows-gnu -mcpu=x86_64_v3 -Wl,--stack,8388608 $(SRC) -o dist/kejora-windows-x86-64-avx2.exe
	$(ZIG) $(FLAGS) -s -static -target x86_64-windows-gnu -mcpu=x86_64 -Wl,--stack,8388608 $(SRC) -o dist/kejora-windows-x86-64.exe
	$(ZIG) $(FLAGS) -s -static $(STACK) -target aarch64-linux-musl $(SRC) -o dist/kejora-android-arm64
	$(ZIG) $(FLAGS) -s -static -target arm-linux-musleabihf -mcpu=cortex_a7+neon $(SRC) -o dist/kejora-android-armv7
	$(ZIG) $(FLAGS) -s -static $(STACK) -target x86_64-linux-musl -mcpu=x86_64 $(SRC) -o dist/kejora-android-x86-64
	$(ZIG) $(FLAGS) -target aarch64-macos $(SRC) -o dist/kejora-macos-arm64

test: kejora
	sh tests/perft.sh ./kejora

train: tools/train.cpp src/nilai.h src/papan.h
	$(CXX) -O3 -march=native -ffast-math -std=c++17 -pthread -Isrc tools/train.cpp -o $@

clean:
	rm -rf kejora train dist

.PHONY: release test clean
