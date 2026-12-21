#include "music.hpp"
#include <algorithm>
#include <stdexcept>
using namespace std;

// Поиск по точному названию с учётом регистра.
bool lookup(const string& title, Song& found) {
    bool exists = false;
    scan(catalog, [&](const Song& song) {
        if (song.title != title)
            return;
        if (exists)
            throw runtime_error("В каталоге повторяется ключ: " + title);
        found = song;
        exists = true;
    });
    return exists;
}

// Пустой oldTitle означает добавление, nullptr вместо записи — удаление.
void updateCatalog(const string& oldTitle, const Song* replacement) {
    writeCatalog(catalog, [&](ostream& out) {
        scan(catalog, [&](const Song& s) {
            if (s.title != oldTitle)
                writeSong(out, s);
            else if (replacement)
                writeSong(out, *replacement);
        });
        if (oldTitle.empty() && replacement)
            writeSong(out, *replacement);
    });
}

// Сортируем копию каталога, сохраняя порядок равных элементов.
vector<Song> sortedCatalog(bool byTitle, bool ascending) {
    vector<Song> songs;
    scan(catalog, [&](const Song& s) { songs.push_back(s); });
    stable_sort(songs.begin(), songs.end(), [&](const Song& a, const Song& b) {
        const auto& x = ascending ? a : b;
        const auto& y = ascending ? b : a;
        return byTitle ? x.title < y.title : x.bpm < y.bpm;
    });
    return songs;
}

// Запись композиций выбранной тональности во второй файл.
size_t selectByKey(int key) {
    size_t count = 0;
    writeCatalog(selection, [&](ostream& out) {
        scan(catalog, [&](const Song& song) {
            if (song.key == key) {
                writeSong(out, song);
                ++count;
            }
        });
    });
    return count;
}
