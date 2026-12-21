#include "music.hpp"
#include <random>
#include <vector>

using namespace std;
using Bytes = vector<unsigned char>;

static constexpr int ticksPerBeat = 480;

// Интервал в MIDI занимает по 7 бит в каждом байте.
static void appendDelay(Bytes& track, int ticks) {
    if (ticks >= 128) {
        track.push_back(128 | (ticks >> 7));
    }
    track.push_back(ticks & 127);
}

// Событие включения или выключения ноты.
static void appendNote(Bytes& track, int delay, int status, int pitch, int velocity) {
    appendDelay(track, delay);
    track.push_back(static_cast<unsigned char>(status));
    track.push_back(static_cast<unsigned char>(pitch));
    track.push_back(static_cast<unsigned char>(velocity));
}

// Один трек MIDI с отдельными каналами мелодии и аккордов.
void generate(const Song& song) {
    validate(song);
    const int major[] = {0, 2, 4, 5, 7, 9, 11};
    const int minor[] = {0, 2, 3, 5, 7, 8, 10};
    const int* scale = song.key == 1 ? major : minor;
    const int base = song.key == 1 ? 60 : 57;
    const auto pitch = [&](int degree) {
        return base + scale[degree % 7] + 12 * (degree / 7);
    };
    // Ступени I–IV–V–I при нумерации с нуля.
    const int chordRoots[] = {0, 3, 4, 0};

    const int tempo = 60000000 / song.bpm;
    Bytes track = {
        0,
        0xff,
        0x51,
        3, // Темп в микросекундах на четверть
        static_cast<unsigned char>(tempo >> 16),
        static_cast<unsigned char>(tempo >> 8),
        static_cast<unsigned char>(tempo),
        0,
        0xff,
        0x58,
        4,
        4,
        2,
        24,
        8 // Размер 4/4
    };

    mt19937 random(song.seed);
    for (int bar = 0; bar < song.bars; ++bar) {
        const int root = chordRoots[bar % 4];
        // Трезвучие звучит на октаву ниже мелодии весь такт.
        for (int offset : {0, 2, 4}) {
            appendNote(track, 0, 0x91, pitch(root + offset) - 12, 54);
        }
        for (int beat = 0; beat < 4; ++beat) {
            int degree = beat == 0 ? root : static_cast<int>(random() % 7);
            if (bar == song.bars - 1 && beat == 3) {
                degree = 0;
            }
            const int melodyNote = pitch(degree);
            appendNote(track, 0, 0x90, melodyNote, 88);
            appendNote(track, ticksPerBeat, 0x80, melodyNote, 0);
        }
        for (int offset : {0, 2, 4}) {
            appendNote(track, 0, 0x81, pitch(root + offset) - 12, 0);
        }
    }
    track.insert(track.end(), {0, 0xff, 0x2f, 0});

    // Перед данными трека записываем его длину старшим байтом вперёд.
    saveFile("composition.mid", [&](ostream& out) {
        const unsigned char header[] = {'M',
                                        'T',
                                        'h',
                                        'd',
                                        0,
                                        0,
                                        0,
                                        6,
                                        0,
                                        0,
                                        0,
                                        1,
                                        ticksPerBeat >> 8,
                                        ticksPerBeat & 255,
                                        'M',
                                        'T',
                                        'r',
                                        'k'};
        out.write(reinterpret_cast<const char*>(header), sizeof(header));
        for (int shift : {24, 16, 8, 0}) {
            out.put(static_cast<char>((track.size() >> shift) & 255));
        }
        out.write(reinterpret_cast<const char*>(track.data()), track.size());
    });
}
