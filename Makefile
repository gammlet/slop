# VOIDHAUL build (macOS / Linux). Requires raylib 5.5 built in vendor/raylib/src.
CXX      ?= clang++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wno-unused-parameter -Wno-misleading-indentation
RAYLIB   := vendor/raylib/src
INC      := -I$(RAYLIB)
SRC      := $(wildcard src/*.cpp)
OBJ      := $(SRC:src/%.cpp=build/%.o)
# engine: model/level/data code shared by the game (--mod/--level) and the editor
ENG_CORE := engine/vmodel.cpp engine/json.cpp engine/gamedata.cpp engine/level.cpp engine/modhooks.cpp
ENG_CORE_OBJ := $(ENG_CORE:engine/%.cpp=build/eng/%.o)
ENG_ED   := engine/ui.cpp engine/ed_model.cpp engine/ed_level.cpp engine/ed_data.cpp engine/playtest.cpp engine/editor_main.cpp
ENG_ED_OBJ := $(ENG_ED:engine/%.cpp=build/eng/%.o)
GAME_NOMAIN := $(filter-out build/main.o,$(OBJ))
UNAME    := $(shell uname -s)

ifeq ($(UNAME),Darwin)
  LIBS := $(RAYLIB)/libraylib.a -framework Cocoa -framework IOKit -framework CoreVideo -framework OpenGL -framework CoreAudio -framework AudioToolbox
else
  LIBS := $(RAYLIB)/libraylib.a -lGL -lm -lpthread -ldl -lrt -lX11
endif

all: voidhaul

$(RAYLIB)/libraylib.a:
	$(MAKE) -C $(RAYLIB) PLATFORM=PLATFORM_DESKTOP

build/%.o: src/%.cpp src/core.h | build
	$(CXX) $(CXXFLAGS) $(INC) -c $< -o $@

build/main.o: src/talk.inc src/trailer.inc
build/render3d.o: src/chars3d.inc

build:
	mkdir -p build

voidhaul: $(RAYLIB)/libraylib.a $(OBJ) $(ENG_CORE_OBJ)
	$(CXX) $(OBJ) $(ENG_CORE_OBJ) -o $@ $(LIBS)

build/eng/%.o: engine/%.cpp src/core.h $(wildcard engine/*.h) | build/eng
	$(CXX) $(CXXFLAGS) $(INC) -c $< -o $@

build/eng:
	mkdir -p build/eng

# level / model / data editor (links the game's rules + renderer, everything except main.cpp)
editor: voidhaul_editor
voidhaul_editor: $(RAYLIB)/libraylib.a $(GAME_NOMAIN) $(ENG_CORE_OBJ) $(ENG_ED_OBJ)
	$(CXX) $(GAME_NOMAIN) $(ENG_CORE_OBJ) $(ENG_ED_OBJ) -o $@ $(LIBS)

# macOS .app bundle (what you'd upload to Steam for Mac)
app: voidhaul
	mkdir -p Voidhaul.app/Contents/MacOS
	cp voidhaul Voidhaul.app/Contents/MacOS/Voidhaul
	printf '<?xml version="1.0" encoding="UTF-8"?>\n<plist version="1.0"><dict><key>CFBundleExecutable</key><string>Voidhaul</string><key>CFBundleIdentifier</key><string>com.example.voidhaul</string><key>CFBundleName</key><string>Voidhaul</string><key>NSHighResolutionCapable</key><true/></dict></plist>\n' > Voidhaul.app/Contents/Info.plist

# render the in-game trailer to build/voidhaul_trailer.mp4 (frames + audio captured offline, encoded with AVFoundation)
trailer: voidhaul
	rm -rf build/trailer && mkdir -p build/trailer
	./voidhaul --record-trailer build/trailer
	swiftc -O tools/encode_trailer.swift -o build/encode_trailer
	./build/encode_trailer build/trailer build/trailer/audio.wav build/voidhaul_trailer.mp4 30

clean:
	rm -rf build voidhaul voidhaul_editor Voidhaul.app

.PHONY: all clean app editor
