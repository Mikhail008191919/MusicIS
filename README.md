# MusicIS

Консольная программа на C++17 для хранения параметров композиций и генерации MIDI. Мелодия и аккорды зависят от тональности, темпа, числа тактов и начального числа.

## Ubuntu

```bash
sudo apt install build-essential libssl-dev
make
./main
```

При первом запуске задайте пароль из 8–128 печатных символов ASCII, повторите его и войдите.

Для примера создайте пустой каталог (команда 1, затем 0). Выберите 3 и введите по строкам:

```text
Утро
120
1
4
7
```

Выберите 11 и введите Утро. В рабочей папке появится `composition.mid`. Следующая генерация заменит этот файл. Для выхода введите 0.

Если установлен TiMidity++, прослушать результат можно командой `timidity composition.mid`.

## Docker

```bash
docker build -t musicis .
mkdir -p "$HOME/musicis-data"
docker run --rm -it --network none \
  --user "$(id -u):$(id -g)" \
  --mount "type=bind,src=$HOME/musicis-data,dst=/data" musicis
```

Данные и MIDI сохраняются в `~/musicis-data`.

## Проверка

`make check` запускает тесты в отдельной временной папке. Образцы файлов находятся в `examples/`.
