# Independent diagnostics for G-CHIG. Run make -j4 touring-check from sky.
# No game settings, user graphics, recordings or scenery are needed.
bench := $(out)/touring
trio := $(out)/Flight.cpp.o $(out)/Land.cpp.o $(out)/Weather.cpp.o
nativecases := Contacts Glide Replay Session Tunnel
flatcases := Flight Strike
cases := Engine Sound $(nativecases) $(flatcases)
checks := $(addprefix $(bench)/,$(cases))
$(bench):
	mkdir -p $@
$(bench)/%: Tests/Grob%.cpp | $(bench)
	$(CXX) $(CXXFLAGS) -Isrc $< $(filter %.o,$^) $(LDLIBS) -o $@
$(addprefix $(bench)/,$(flatcases)): $(out)/Flight.cpp.o
$(addprefix $(bench)/,$(nativecases)): $(trio)
$(bench)/Sound: Tests/GrobSound.mm | $(bench)
	$(CXX) $(CXXFLAGS) -Isrc $< $(LDLIBS) -o $@
$(bench)/UI: Tests/GrobUI.mm $(objects) | $(bench)
	$(CXX) $(CXXFLAGS) -Isrc $< $(filter %.o,$^) $(LDLIBS) -o $@
.PHONY: touring-check touring-ui
touring-check: $(checks)
	@set -e; for test in $(cases); do echo "Testing $$test"; args=''; if [ "$$test" = Replay ]; then args="$(bench)"; fi; $(bench)/$$test $$args > $(bench)/$$test.log; tail -1 $(bench)/$$test.log; done
	@$(bench)/Flight runway 48 > $(bench)/runway.txt
	@$(bench)/Flight grass 48 > $(bench)/grass.txt
	@tail -1 $(bench)/runway.txt
	@tail -1 $(bench)/grass.txt
touring-ui: $(bench)/UI
	@if test -s Data/Tourer.jpg && test -s Data/Sailplane.jpg; then cp Data/Tourer.jpg Data/Sailplane.jpg $(bench)/; fi
	@$(bench)/UI $(bench)
-include $(wildcard $(bench)/*.d)
# Optional regional trials require the full installation, including Lasham.
$(bench)/Operations: Tests/GrobOperations.cpp $(objects) | $(bench)
	$(CXX) $(CXXFLAGS) -DFULL_CONTACT -Isrc $< $(filter %.o,$^) $(LDLIBS) -o $@
.PHONY: touring-field
touring-field: $(bench)/Operations
	@test -s "$(SKY_RESOURCES)/Downs.bin" || { echo "Supply SKY_RESOURCES for the mapped field trials."; exit 2; }
	@set -e; for series in runway cruise relight; do $(bench)/Operations "$(SKY_RESOURCES)" $$series > $(bench)/$$series-field.log; done


.PHONY: touring-lasham
$(bench)/Lasham: Tests/GrobLasham.mm $(objects) | $(bench)
	$(CXX) $(CXXFLAGS) -Isrc $< $(filter %.o,$^) $(LDLIBS) -o $@
touring-lasham: $(bench)/Lasham
	@test -s "$(SKY_RESOURCES)/Downs.bin" || { echo "Supply SKY_RESOURCES for Lasham."; exit 2; }
	@$(bench)/Lasham "$(SKY_RESOURCES)"
