# Keep the release flags and the independent checkout build in one place.
include Tools/Native.mk
CXX := clang++ -DSOUTH_DOWNS_PILOT
LDLIBS := -lxml2 -framework UniformTypeIdentifiers -lcompression -lz -framework Cocoa -framework AVFoundation -framework Metal -framework MetalKit -framework MetalFX -framework QuartzCore -framework ImageIO
.DELETE_ON_ERROR:
ATLAS_DESTINATION ?= $(CURDIR)/build/Open Sky Atlas.app
resources := $(ATLAS_DESTINATION)/Contents/Resources
.PHONY: app test
app: all
	ATLAS_DESTINATION="$(ATLAS_DESTINATION)" ATLAS_EXECUTABLE="$(out)/SouthDowns" python3 Tools/Bundle.py
test: app
	bash Tests/check.sh "$(resources)" "$(out)"

build/bake: Bake/Bake.cpp Bake/Light.hpp Bake/Form.hpp src/NimbusFormat.hpp
	mkdir -p build
	clang++ -std=c++17 -O3 -Wall -ffast-math -pthread Bake/Bake.cpp -lz -o $@

build/Nimbus.bin: build/bake
	build/bake $@ > build/bake.csv


build/eddies: Bake/Eddies.cpp Bake/Form.hpp src/NimbusFormat.hpp
	mkdir -p build
	clang++ -std=c++17 -O3 -Wall -ffast-math Bake/Eddies.cpp -o $@

build/Nimbus.eddy: build/eddies
	build/eddies $@


.PHONY: starts
starts: common
	mkdir -p build/tests
	clang++ -O2 -std=c++17 -mmacosx-version-min=13.0 -fblocks -DSOUTH_DOWNS_PILOT -Isrc Tests/CloudStarts.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CloudStarts
	build/tests/CloudStarts "$(resources)" $(CASES) > build/tests/CloudStarts.txt
	cat build/tests/CloudStarts.txt

.PHONY: controls cloudbase
controls: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/Controls.mm $(objects) $(LDLIBS) -o build/tests/Controls
	build/tests/Controls
cloudbase: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/CloudBase.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CloudBase
	build/tests/CloudBase "$(resources)"

.PHONY: forecast keys
forecast keys: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/$(if $(filter keys,$@),FlightKeys,DayForecast).cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/$@
	build/tests/$@ "$(resources)"

.PHONY: weatherflow
weatherflow: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/WeatherFlow.mm $(objects) $(LDLIBS) -o build/tests/WeatherFlow
	build/tests/WeatherFlow

.PHONY: markers
markers: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/Markers.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/Markers
	build/tests/Markers "$(resources)" $(CASES)

.PHONY: arrival airmass
arrival airmass: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/$(if $(filter arrival,$@),Arrival,AirMass).cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/$@
	build/tests/$@ "$(resources)" $(CASES)

.PHONY: marine coast
marine:
	mkdir -p build/tests
	$(CXX) -std=c++17 -O2 -fblocks -Isrc Tests/Marine.cpp -o build/tests/Marine
	build/tests/Marine

coast: common
	mkdir -p build/tests
	$(CXX) -O2 -std=c++17 -fblocks -Isrc Tests/CoastProbe.cpp $(out)/Land.cpp.o $(out)/Flight.cpp.o $(out)/Weather.cpp.o $(out)/Life.cpp.o -lz -o build/tests/CoastProbe
	build/tests/CoastProbe "$(resources)" $(CASES)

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

.PHONY: xcviews
xcviews: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCViews.cpp $(objects) $(LDLIBS) -o build/XCViews

.PHONY: xcmetal shaders
xcmetal: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCMetalViews.mm $(filter-out $(out)/Display.mm.o,$(objects)) $(LDLIBS) -o build/XCMetalViews
shaders:
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCShaders.mm $(LDLIBS) -o build/shaders

.PHONY: plan-relief
plan-relief: $(out)/Land.cpp.o
	$(CXX) $(CXXFLAGS) -Isrc Tools/PlanRelief.mm $(out)/Land.cpp.o -framework Cocoa -lcompression -lz -o build/PlanRelief
.PHONY: xcplanner
xcplanner: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCPlanner.mm $(objects) $(LDLIBS) -o build/XCPlanner

.PHONY: xcoutlook
xcoutlook: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCOutlook.cpp $(objects) $(LDLIBS) -o build/XCOutlook

.PHONY: xcdepartures
xcdepartures: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCDepartures.cpp $(objects) $(LDLIBS) -o build/XCDepartures

.PHONY: xcdetail
xcdetail: $(out)/Land.cpp.o
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCDetail.cpp $(out)/Land.cpp.o -lz -o build/XCDetail

.PHONY: xcairspace
xcairspace: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/XCAirspace.mm $(objects) $(LDLIBS) -o build/XCAirspace

.PHONY: aipcheck
aipcheck:
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Wall -Isrc src/AtlasAIP.mm Tests/AtlasAIP.mm -lz -lxml2 -framework Cocoa -o build/tests/AtlasAIP

.PHONY: streetcheck
streetcheck: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasStreets.cpp $(out)/Land.cpp.o -lcompression -lz -o build/tests/AtlasStreets
	build/tests/AtlasStreets

.PHONY: pavecheck
pavecheck: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasPavements.cpp $(out)/Land.cpp.o -lcompression -lz -o build/tests/AtlasPavements

.PHONY: cropcheck
cropcheck: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasCereals.cpp $(objects) $(LDLIBS) -o build/AtlasCereals

.PHONY: prefetchcheck
prefetchcheck: common
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasPrefetch.cpp $(objects) $(LDLIBS) -o build/tests/AtlasPrefetch

.PHONY: edgecheck
edgecheck: $(out)/Land.cpp.o
	mkdir -p build/tests
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasRoadEdges.cpp $(out)/Land.cpp.o -lcompression -lz -o build/tests/AtlasRoadEdges
.PHONY: activityviews
activityviews: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/ActivityViews.mm $(filter-out $(out)/Display.mm.o,$(objects)) $(LDLIBS) -o build/ActivityViews
.PHONY: frame-survey atlas-prefetch
frame-survey: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/FrameSurvey.mm $(filter-out $(out)/Display.mm.o,$(objects)) $(LDLIBS) -o build/FrameSurvey
atlas-prefetch: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/AtlasPrefetch.cpp $(objects) $(LDLIBS) -o build/AtlasPrefetch
.PHONY: field-film
$(out)/FilmPanels.mm.o: Tests/FilmPanels.mm Tests/FilmPanels.h Tests/FilmPage.hpp $(wildcard src/*.hpp src/*.h) src/Main.mm
	@mkdir -p $(out)
	$(CXX) $(CXXFLAGS) -Isrc -c $< -o $@
field-film: common $(out)/FilmPanels.mm.o
	$(CXX) $(CXXFLAGS) -Isrc Tests/FieldFilm.mm $(out)/FilmPanels.mm.o $(filter-out $(out)/Display.mm.o,$(objects)) $(LDLIBS) -o build/FieldFilm
.PHONY: film-sound
film-sound: common
	$(CXX) $(CXXFLAGS) -Isrc Tests/FilmSound.mm $(filter-out $(out)/Sound.mm.o,$(objects)) $(LDLIBS) -o build/FilmSound

include Tests/Grob.mk
