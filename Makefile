# Simple build without CMake:  make        -> ./nester and ./validate
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -Iinclude
LDFLAGS  ?= -pthread

CORE = src/problem.cpp src/raster.cpp src/packer.cpp src/validator.cpp src/svg.cpp
HDRS = $(wildcard include/*.hpp)

all: nester validate

nester: $(CORE) src/main.cpp $(HDRS)
	$(CXX) $(CXXFLAGS) $(CORE) src/main.cpp -o $@ $(LDFLAGS)

validate: $(CORE) src/validate_main.cpp $(HDRS)
	$(CXX) $(CXXFLAGS) $(CORE) src/validate_main.cpp -o $@ $(LDFLAGS)

clean:
	rm -f nester validate

.PHONY: all clean
