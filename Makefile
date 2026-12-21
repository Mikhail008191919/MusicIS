CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic
LDLIBS = -lcrypto
SOURCES = src/main.cpp src/catalog.cpp src/storage.cpp src/auth.cpp src/midi.cpp

main: $(SOURCES) src/music.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $(SOURCES) -o $@ $(LDLIBS)

check: main
	bash tests/check.sh

clean:
	rm -f main

.PHONY: check clean
