#include "music.hpp"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <unistd.h>
using namespace std;

// Ограничения одинаковы для ввода с клавиатуры и чтения из файла.
void validate(const Song& s) {
    if (s.title.empty() || s.title.size() > 100 ||
        s.title.find_first_not_of(' ') == string::npos ||
        any_of(s.title.begin(), s.title.end(),
               [](unsigned char c) { return c < 32 || c == 127; }))
        throw runtime_error(
            "Название должно содержать от 1 до 100 байт печатного текста.");
    if (s.bpm < 40 || s.bpm > 240 || s.key < 1 || s.key > 2 || s.bars < 1 ||
        s.bars > 64 || s.seed < 0 || s.seed > 65535)
        throw runtime_error("Недопустимые параметры композиции.");
}

// Заменяем исходный файл только после успешной записи и закрытия копии.
void saveFile(const string& path, const function<void(ostream&)>& fill) {
    string tmp = path + ".tmp.XXXXXX";
    int descriptor = mkstemp(tmp.data());
    if (descriptor < 0)
        throw runtime_error("Ошибка записи файла " + path);
    close(descriptor);

    try {
        ofstream out;
        out.exceptions(ios::failbit | ios::badbit);
        out.open(tmp, ios::binary | ios::trunc);
        fill(out);
        out.close();
        if (rename(tmp.c_str(), path.c_str()) != 0)
            throw runtime_error("Ошибка замены файла " + path);
    } catch (const ios_base::failure&) {
        unlink(tmp.c_str());
        throw runtime_error("Ошибка записи файла " + path);
    } catch (...) {
        unlink(tmp.c_str());
        throw;
    }
}

// Заголовок MUS1 обязателен и для пустого каталога.
void writeCatalog(const string& path, const function<void(ostream&)>& fill) {
    saveFile(path, [&](ostream& out) {
        out.write("MUS1", 4);
        fill(out);
    });
}

// Длина названия хранится в байтах, у seed первым идёт младший байт.
void writeSong(ostream& out, const Song& s) {
    validate(s);
    out.put(char(s.title.size()));
    out.write(s.title.data(), s.title.size());
    for (int n : {s.bpm, s.key, s.bars, s.seed & 255, s.seed >> 8})
        out.put(char(n));
}

// Читаем по одной записи и передаём её обработчику visit.
void scan(const string& path, const Visitor& visit) {
    ifstream in(path, ios::binary);
    if (!in)
        throw runtime_error("Не удалось открыть " + path);
    char header[4];
    if (!in.read(header, 4) || string(header, 4) != "MUS1")
        throw runtime_error("Неверный формат " + path);
    auto byte = [&]() {
        int n = in.get();
        if (n == EOF)
            throw runtime_error("Ошибка чтения записи из " + path);
        return n;
    };
    while (in.peek() != EOF) {
        Song s;
        s.title.resize(byte());
        if (!in.read(s.title.data(), s.title.size()))
            throw runtime_error("Неполная запись " + path);
        s.bpm = byte();
        s.key = byte();
        s.bars = byte();
        int low = byte();
        s.seed = low + 256 * byte();
        try {
            validate(s);
        } catch (const runtime_error& error) {
            throw runtime_error("Неверная запись в " + path + ": " + error.what());
        }
        visit(s);
    }
    if (in.bad() || !in.eof())
        throw runtime_error("Ошибка чтения " + path);
}
