# Keep the release flags and the independent checkout build in one place.
include Tools/Native.mk
CXX := clang++ -DSOUTH_DOWNS_PILOT
LDLIBS := -framework UniformTypeIdentifiers -lcompression -lz -framework Cocoa -framework AVFoundation -framework Metal -framework MetalKit -framework MetalFX -framework QuartzCore -framework ImageIO
.DELETE_ON_ERROR:
.PHONY: app test
app: all
	python3 Tools/Bundle.py
test: app
	bash Tests/check.sh

build/bake: Bake/Bake.cpp Bake/Light.hpp Bake/Form.hpp src/NimbusFormat.hpp
	mkdir -p build
	clang++ -std=c++17 -O3 -Wall -ffast-math -pthread Bake/Bake.cpp -lz -o $@

build/Nimbus.bin: build/bake
	build/bake $@ > build/bake.csv

app: build/Nimbus.bin

build/eddies: Bake/Eddies.cpp Bake/Form.hpp src/NimbusFormat.hpp
	mkdir -p build
	clang++ -std=c++17 -O3 -Wall -ffast-math Bake/Eddies.cpp -o $@

build/Nimbus.eddy: build/eddies
	build/eddies $@

app: build/Nimbus.eddy

.PHONY: starts
starts: common
	mkdir -p build/tests
	clang++ -O2 -std=c++17 -mmacosx-version-min=13.0 -fblocks -DSOUTH_DOWNS_PILOT -Isrc Tests/CloudStarts.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CloudStarts
	build/tests/CloudStarts "build/South Downs Open Sky.app/Contents/Resources" $(CASES) > build/tests/CloudStarts.txt
	cat build/tests/CloudStarts.txt

.PHONY: controls cloudbase
controls: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/Controls.mm $(objects) $(LDLIBS) -o build/tests/Controls
	build/tests/Controls
cloudbase: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/CloudBase.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CloudBase
	build/tests/CloudBase "build/South Downs Open Sky.app/Contents/Resources"

.PHONY: forecast keys
forecast keys: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/$(if $(filter keys,$@),FlightKeys,DayForecast).cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/$@
	build/tests/$@ "build/South Downs Open Sky.app/Contents/Resources"

.PHONY: weatherflow
weatherflow: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/WeatherFlow.mm $(objects) $(LDLIBS) -o build/tests/WeatherFlow
	build/tests/WeatherFlow

.PHONY: markers
markers: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/Markers.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/Markers
	build/tests/Markers "build/South Downs Open Sky.app/Contents/Resources" $(CASES)

.PHONY: arrival airmass
arrival airmass: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/$(if $(filter arrival,$@),Arrival,AirMass).cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/$@
	build/tests/$@ "build/South Downs Open Sky.app/Contents/Resources" $(CASES)

.PHONY: marine coast
marine:
	mkdir -p build/tests
	$(CXX) -std=c++17 -O2 -fblocks -Isrc Tests/Marine.cpp -o build/tests/Marine
	build/tests/Marine

coast: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/CoastProbe.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CoastProbe
	build/tests/CoastProbe "build/South Downs Open Sky.app/Contents/Resources" $(CASES)

.PHONY: haze
haze:
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/Haze.cpp -o build/tests/Haze
	build/tests/Haze

.PHONY: weatherlayout
weatherlayout:
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -Isrc Tests/WeatherLayout.cpp -o build/tests/WeatherLayout
	build/tests/WeatherLayout
