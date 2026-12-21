#pragma once
#include <functional>
#include <ostream>
#include <string>
#include <vector>

struct Song {
    std::string title;
    int bpm = 120; // Число четвертей в минуту
    int key = 1;   // 1 — до мажор, 2 — ля минор
    int bars = 4;
    int seed = 0; // Начальное число для mt19937
};
using Visitor = std::function<void(const Song&)>;
inline constexpr auto catalog = "catalog.bin";
inline constexpr auto selection = "selection.bin";
void validate(const Song& song);
void scan(const std::string& path, const Visitor& visit);
void writeSong(std::ostream& out, const Song& song);
void saveFile(const std::string& path,
              const std::function<void(std::ostream&)>& fill);
void writeCatalog(const std::string& path,
                  const std::function<void(std::ostream&)>& fill);
std::vector<int> generate(const Song& song, const std::string& path = "composition.mid");
bool login(const std::function<std::string(const char*)>& request);
bool login();
bool lookup(const std::string& title, Song& found);
void updateCatalog(const std::string& oldTitle, const Song* replacement);
std::vector<Song> sortedCatalog(bool byTitle, bool ascending);
std::size_t selectByKey(int key);
