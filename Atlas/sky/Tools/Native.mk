# macOS C++17 and Objective-C++ build shared by the release and checks.
# Invoke at the root of the source folder. Headers stay in the dependency graph.
CXX := clang++
CXXFLAGS := -isystem $(shell xcrun --show-sdk-path)/usr/include/libxml2 -O3 -std=c++17 -fobjc-arc -Wno-deprecated-declarations -mmacosx-version-min=13.0 -MMD -MP
LDLIBS := -lxml2 -lz -framework Cocoa -framework AVFoundation -framework Metal -framework MetalKit -framework QuartzCore -framework ImageIO
out := build/verify
sources := src/AtlasAIP.mm src/Land.cpp src/Weather.cpp src/Flight.cpp src/CPU.cpp src/Scene.cpp src/Life.cpp src/Lab.cpp src/Image.mm src/Display.mm src/Overlay.mm src/Sound.mm src/Panel.mm src/Cockpit.cpp src/Aircraft.cpp
objects := $(patsubst src/%,$(out)/%.o,$(sources))
all: $(out)/SouthDowns
common: $(objects)
.PHONY: all common
$(out)/%.o: src/% Tools/Native.mk
	@mkdir -p $(out)
	@echo Compile $<
	@$(CXX) $(CXXFLAGS) -c $< -o $@
$(out)/SouthDowns: $(objects) $(out)/Main.mm.o
	@$(CXX) $(CXXFLAGS) $^ $(LDLIBS) -o $@
-include $(objects:.o=.d) $(out)/Main.mm.d
