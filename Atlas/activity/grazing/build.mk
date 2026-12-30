# Use from sky, e.g. make -f ../activity/grazing/build.mk fieldscan
include Makefile
fieldscan: common
	$(CXX) $(CXXFLAGS) -Isrc ../activity/grazing/fieldscan.cpp $(objects) $(LDLIBS) -o build/FieldScan
