#include "music.hpp"
#include <charconv>
#include <fcntl.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <sys/file.h>
#include <unistd.h>
using namespace std;
struct Cancel {};
struct End {};

// Символ / отменяет текущую команду.
static string ask(const string& prompt) {
    cout << prompt << ": " << flush;
    string s;
    if (!getline(cin, s))
        throw End{};
    if (s == "/")
        throw Cancel{};
    return s;
}

// Повторяем ввод, пока вся строка не задаёт число из нужного диапазона.
static int number(const string& label, int low, int high) {
    while (true) {
        string s = ask(label + " (" + to_string(low) + "–" + to_string(high) + ")");
        int n = 0;
        auto result = from_chars(s.data(), s.data() + s.size(), n);
        if (result.ec == errc{} && result.ptr == s.data() + s.size() && n >= low &&
            n <= high)
            return n;
        cout << "Неверное значение поля «" << label
             << "». Повторите или введите /.\n";
    }
}

// Ввод одного поля по его номеру в меню.
static void field(Song& s, int f) {
    switch (f) {
    case 1:
        while (true) {
            s.title = ask("Название (1–100 байт)");
            try {
                validate(s);
                return;
            } catch (const runtime_error& e) {
                cout << e.what() << '\n';
            }
        }
    case 2:
        s.bpm = number("Темп", 40, 240);
        break;
    case 3:
        s.key = number("Тональность: 1 До мажор, 2 Ля минор", 1, 2);
        break;
    case 4:
        s.bars = number("Такты", 1, 64);
        break;
    case 5:
        s.seed = number("Начальное число", 0, 65535);
        break;
    }
}

// Строка каталога в порядке полей записи.
static void show(const Song& s) {
    cout << s.title << " | " << s.bpm << " | "
         << (s.key == 1 ? "До мажор" : "Ля минор") << " | " << s.bars << " | "
         << s.seed << '\n';
}

// Вывод записей, которые прошли фильтр match.
static void listSongs(const string& path, const function<bool(const Song&)>& match,
                      const char* emptyMessage) {
    cout << "Название | Темп | Тональность | Такты | Начальное число\n";
    bool any = false;
    scan(path, [&](const Song& s) {
        if (match(s)) {
            show(s);
            any = true;
        }
    });
    if (!any)
        cout << emptyMessage << '\n';
}

// Для просмотра всего каталога подходят все записи.
static bool all(const Song&) {
    return true;
}

// Создание файла после ввода всех начальных записей.
static void createCatalog() {
    if (filesystem::exists(catalog)) {
        cout << "Каталог уже существует.\n";
        return;
    }
    int count = number("Число начальных записей (0 — пустой каталог)", 0, 1000);
    vector<Song> songs;
    for (int index = 0; index < count; ++index) {
        cout << "Запись " << index + 1 << " из " << count << '\n';
        Song song;
        while (true) {
            field(song, 1);
            bool duplicate = false;
            for (const Song& entry : songs)
                if (entry.title == song.title)
                    duplicate = true;
            if (!duplicate)
                break;
            cout << "Название уже занято.\n";
        }
        for (int f = 2; f <= 5; ++f)
            field(song, f);
        songs.push_back(song);
    }
    writeCatalog(catalog, [&](ostream& out) {
        for (const Song& song : songs)
            writeSong(out, song);
    });
    cout << "Каталог создан.\n";
}

// Команды 3–5: добавление, изменение и удаление.
static void change(int command) {
    Song song, existing;
    string old;
    if (command == 3) {
        for (int f = 1; f <= 5; ++f)
            field(song, f);
    } else {
        old = ask("Точное название");
        if (!lookup(old, song)) {
            cout << "Совпадений нет.\n";
            return;
        }
        show(song);
        if (command == 4)
            field(
                song,
                number(
                    "Поле: 1 название, 2 темп, 3 тональность, 4 такты, 5 начальное число",
                    1, 5));
    }
    if (command != 5 && song.title != old && lookup(song.title, existing)) {
        cout << "Название уже занято.\n";
        return;
    }
    if (command != 3 && ask("Подтвердите словом да") != "да")
        throw Cancel{};
    updateCatalog(old, command == 5 ? nullptr : &song);
    cout << "Изменения сохранены.\n";
}

// Обработка выбранной команды меню.
static void operation(int c) {
    if (c == 1)
        createCatalog();
    else if (c == 2 || c == 10)
        listSongs(c == 2 ? catalog : selection, all, "Список пуст.");
    else if (c >= 3 && c <= 5)
        change(c);
    else if (c == 6 || c == 11) {
        Song s;
        if (!lookup(ask("Точное название"), s)) {
            cout << "Совпадений нет.\n";
            return;
        }
        if (c == 6)
            show(s);
        else {
            generate(s);
            cout << "Создан composition.mid, тактов: " << s.bars << "\n";
        }
    } else if (c == 7) {
        int f = number("Поле: 1 название, 2 темп", 1, 2);
        int direction = number("1 по возрастанию, 2 по убыванию", 1, 2);
        auto songs = sortedCatalog(f == 1, direction == 1);
        if (songs.empty())
            cout << "Список пуст.\n";
        for (const auto& song : songs)
            show(song);
    } else if (c == 8) {
        int low = number("Минимальный темп", 40, 240),
            high = number("Максимальный темп", low, 240);
        listSongs(
            catalog, [&](const Song& s) { return s.bpm >= low && s.bpm <= high; },
            "Совпадений нет.");
    } else if (c == 9) {
        int key = number("Тональность: 1 До мажор, 2 Ля минор", 1, 2);
        auto count = selectByKey(key);
        cout << "Отобрано записей: " << count << '\n';
    }
}

// На время сеанса блокируем рабочую папку для второго экземпляра.
int main() {
    cout << "Генератор музыкальных композиций\n";
    int lock = open(".music.lock", O_CREAT | O_RDWR, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0) {
        if (lock >= 0)
            close(lock);
        cerr << "Рабочая папка недоступна или занята другим экземпляром.\n";
        return 1;
    }
    int result = 0;
    try {
        if (!login()) {
            cout << "Вход отклонён.\n";
            close(lock);
            return 1;
        }
        while (true) {
            cout
                << "\n1 Создать каталог   2 Просмотр   3 Добавить   4 Изменить   5 Удалить\n"
                   "6 Поиск   7 Сортировка   8 Фильтр темпа   9 Отбор в файл\n"
                   "10 Просмотр отбора   11 Генерация MIDI   0 Выход   / Отмена\n";
            try {
                int c = number("Команда", 0, 11);
                if (c == 0)
                    break;
                operation(c);
            } catch (const Cancel&) {
                cout << "Операция отменена.\n";
            } catch (const exception& e) {
                cout << "Ошибка: " << e.what() << '\n';
            }
        }
    } catch (const End&) {
    } catch (const exception& e) {
        cerr << e.what() << '\n';
        result = 1;
    }
    close(lock);
    return result;
}
