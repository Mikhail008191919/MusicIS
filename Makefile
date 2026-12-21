CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall -Wextra -Wpedantic
LDLIBS = -lcrypto
SOURCES = src/main.cpp src/catalog.cpp src/storage.cpp src/auth.cpp src/midi.cpp

main: $(SOURCES) src/music.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(LDFLAGS) $(SOURCES) -o $@ $(LDLIBS)

check: main
	bash tests/check.sh

clean:
	rm -f main MusicIS gui-test

.PHONY: check clean

QTFLAGS ?= $(shell pkg-config --cflags --libs Qt6Widgets)
CORE = $(filter-out src/main.cpp,$(SOURCES))
gui: MusicIS

MusicIS: gui/window.cpp gui/forms.hpp $(CORE) src/music.hpp
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fPIC -Isrc gui/window.cpp $(CORE) -o $@ $(LDFLAGS) $(QTFLAGS) $(LDLIBS)

.PHONY: gui

check-gui:
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -UNDEBUG -fPIC -Isrc tests/gui.cpp $(CORE) -o gui-test $(LDFLAGS) $(QTFLAGS) $(LDLIBS)
	QT_QPA_PLATFORM=offscreen timeout 30 ./gui-test

.PHONY: check-gui
