#include "music.hpp"
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <stdexcept>
#include <termios.h>
#include <unistd.h>
using namespace std;
using Salt = array<unsigned char, 16>;
using Hash = array<unsigned char, 32>;

// Параметры вычисления хеша для формата PWD1.
static Hash derive(const string& password, const Salt& salt) {
    if (password.size() > static_cast<size_t>(numeric_limits<int>::max()))
        throw runtime_error("Слишком длинный пароль.");
    Hash h{};
    if (PKCS5_PBKDF2_HMAC(password.data(), password.size(), salt.data(), salt.size(),
                          210000, EVP_sha256(), h.size(), h.data()) != 1)
        throw runtime_error("Ошибка проверки пароля.");
    return h;
}

// На время ввода отключаем вывод символов на экран.
static string password(const char* prompt) {
    cout << prompt << flush;
    termios old{};
    bool terminal = tcgetattr(STDIN_FILENO, &old) == 0;
    if (terminal) {
        auto mode = old;
        mode.c_lflag &= ~(ECHO | ECHONL);
        if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) != 0)
            throw runtime_error("Не удалось отключить отображение пароля.");
    }
    string s;
    getline(cin, s);
    if (terminal) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old);
        cout << '\n';
    }
    return s;
}

// Создание auth.bin при первом запуске и проверка пароля при входе.
bool login(const function<string(const char*)>& request) {
    const string path = "auth.bin";
    Salt salt{};
    Hash expected{};
    if (!filesystem::exists(path)) {
        if (filesystem::exists(catalog) || filesystem::exists(selection))
            throw runtime_error(
                "Нет файла учётных данных. Восстановите его из резервной копии.");
        string p = request("Задайте пароль (8–128 печатных символов ASCII): ");
        bool printable = all_of(p.begin(), p.end(),
                                [](unsigned char c) { return c >= 32 && c <= 126; });
        if (p.size() < 8 || p.size() > 128 || !printable) {
            cout << "Пароль должен содержать 8–128 печатных символов ASCII.\n";
            return false;
        }
        if (p != request("Повторите пароль: ")) {
            cout << "Пароли при настройке различаются.\n";
            return false;
        }
        if (RAND_bytes(salt.data(), salt.size()) != 1)
            throw runtime_error("Ошибка создания соли.");
        expected = derive(p, salt);
        saveFile(path, [&](ostream& out) {
            out.write("PWD1", 4);
            out.write(reinterpret_cast<const char*>(salt.data()), salt.size());
            out.write(reinterpret_cast<const char*>(expected.data()),
                      expected.size());
        });
    } else {
        ifstream in(path, ios::binary);
        char magic[4];
        if (!in.read(magic, 4) || string(magic, 4) != "PWD1" ||
            !in.read(reinterpret_cast<char*>(salt.data()), salt.size()) ||
            !in.read(reinterpret_cast<char*>(expected.data()), expected.size()) ||
            in.peek() != EOF || in.bad())
            throw runtime_error("Ошибка чтения учётных данных.");
    }
    auto actual = derive(request("Пароль для входа: "), salt);
    return CRYPTO_memcmp(expected.data(), actual.data(), actual.size()) == 0;
}

bool login() { return login(password); }
