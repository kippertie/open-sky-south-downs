# Keep the release flags and the independent checkout build in one place.
include Tools/Native.mk
CXX := clang++ -DSOUTH_DOWNS_PILOT
LDLIBS := -framework UniformTypeIdentifiers -lcompression -lz -framework Cocoa -framework AVFoundation -framework Metal -framework MetalKit -framework MetalFX -framework QuartzCore -framework ImageIO
.PHONY: app test
app: all
	python3 Tools/Bundle.py
test: app
	bash Tests/check.sh
