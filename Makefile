CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall
LDFLAGS = -lglfw -lGL -lm

all: gta

gta: main.cpp
	$(CXX) $(CXXFLAGS) -o gta main.cpp $(LDFLAGS)

clean:
	rm -f gta

.PHONY: all clean
