#!/usr/bin/env bash
# Испытания штатного меню. Все изменяемые файлы лежат во временной папке.
set -euo pipefail
export LC_ALL=C.UTF-8
project=$(cd "$(dirname "$0")/.." && pwd)
examples="$project/examples"
app="$project/main"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cd "$work"
password=TestMusic26

require() {
    if ! "$@"; then
        printf 'Проверка не прошла (%s)\n' "$step" >&2
        cat output >&2
        exit 1
    fi
}

session() {
    local expected=$1 status=0
    shift
    printf '%s\n' "$@" | timeout 10 "$app" > output 2>&1 || status=$?
    require test "$status" -eq "$expected"
}

contains() { require grep -Fq -- "$1" output; }
absent() { require test "$(grep -Fc -- "$1" output || true)" -eq 0; }
ok() { printf '%s — %s\n' "$step" "$1"; }

step=К01
session 0 "$password" "$password" "$password" 0
contains 'Генератор музыкальных композиций'
contains 'Команда'
require test "$(wc -c < auth.bin)" -eq 52
require test "$(head -c 4 auth.bin)" = PWD1
require test "$(grep -aFc "$password" auth.bin || true)" -eq 0
ok 'Первичная настройка выполнена.'

step=К02
session 1 wrong
contains 'Вход отклонён'
absent 'Команда'
session 0 "$password" 0
contains 'Команда'
ok 'Ошибочный пароль отклонён, правильный открывает меню.'

step=К03
session 0 "$password" 1 2 Утро 120 1 4 7 / 0
require test ! -e catalog.bin
session 0 "$password" 1 2 Утро 120 1 4 7 Утро Вечер 90 2 8 13 2 0
contains 'Название уже занято'
contains 'Каталог создан'
contains 'Вечер | 90'
require cmp -s catalog.bin "$examples/catalog.bin"
mv catalog.bin initial.bin
session 0 "$password" 1 0 2 3 Утро 120 1 4 7 3 Вечер 90 2 8 13 2 0
require cmp -s catalog.bin initial.bin
ok 'Проверены отмена, повтор имени, начальный ввод двух записей и создание пустого файла.'

step=К04
contains 'Список пуст'
contains 'Утро | 120'
contains 'Вечер | 90'
ok 'Выведены пустой каталог и обе введённые записи.'

step=К05
session 0 "$password" 4 Утро 2 130 нет 5 Вечер нет 0
require cmp -s catalog.bin initial.bin
session 0 "$password" 4 Утро 1 Вечер 0
contains 'Название уже занято'
require cmp -s catalog.bin initial.bin
session 0 "$password" 4 Утро 2 130 да 5 Вечер да 2 0
contains 'Утро | 130'
require test "$(grep -Fc 'Вечер |' output || true)" -eq 1
session 0 "$password" 4 Утро 2 120 да 3 Вечер 90 2 8 13 0
require cmp -s catalog.bin initial.bin
ok 'Изменение, удаление и обе отмены проверены.'

step=К06
session 0 "$password" 6 Утро 6 Нет 0
contains 'Утро | 120'
contains 'Совпадений нет.'
ok 'Поиск вернул строку по названию и сообщение для отсутствующего ключа.'

step=К07
session 0 "$password" 9 1 0
contains 'Отобрано записей: 1'
require cmp -s selection.bin "$examples/selection.bin"
require cmp -s catalog.bin initial.bin
ok 'Отобрана одна запись, исходные байты сохранены.'

step=К08
session 0 "$password" 10 0
contains 'Утро | 120'
absent 'Вечер |'
ok 'После повторного открытия показано только «Утро».'

step=К09
for field in 1 2; do
    for direction in 1 2; do
        session 0 "$password" 7 "$field" "$direction" 0
        contains 'Утро | 120'
        contains 'Вечер | 90'
        first=$(grep -m1 -E 'Утро \||Вечер \|' output)
        first=${first##*: }
        if [[ $direction -eq 1 ]]; then
            require test "${first%% |*}" = Вечер
        else
            require test "${first%% |*}" = Утро
        fi
    done
done
session 0 "$password" 8 100 140 0
contains 'Утро | 120'
absent 'Вечер |'
require cmp -s catalog.bin initial.bin
ok 'Оба поля, оба направления и диапазон темпа дали ожидаемые строки.'

step=К10
mv catalog.bin backup.bin
session 0 "$password" 2 99 3 / 0
contains 'открыть catalog.bin'
contains 'Неверное значение'
printf WRONG > catalog.bin
session 0 "$password" 2 0
contains 'Неверный формат'
size=$(wc -c < initial.bin)
head -c "$((size - 1))" initial.bin > catalog.bin
cp catalog.bin truncated.bin
session 0 "$password" 9 1 0
contains 'Ошибка чтения'
require cmp -s catalog.bin truncated.bin
require cmp -s selection.bin "$examples/selection.bin"
mv backup.bin catalog.bin
chmod 000 catalog.bin
if [[ ! -r catalog.bin ]]; then
    session 0 "$password" 2 0
    contains 'Не удалось открыть'
    access_result='отказ в доступе'
else
    access_result='проверка прав пропущена для привилегированного пользователя'
fi
chmod 600 catalog.bin
rm selection.bin
mkdir selection.bin
session 0 "$password" 9 1 0
contains 'Ошибка замены файла'
require test -d selection.bin
require test -z "$(find . -maxdepth 1 -name '*.tmp.*' -print)"
rmdir selection.bin
session 0 "$password" 3 Тест 241 100 3 1 0 1 -1 65536 0 5 Тест да 0
require test "$(grep -Fc 'Неверное значение' output)" -eq 5
require cmp -s catalog.bin initial.bin
ok "Проверены неверная команда и поля, отсутствие файла, неверная сигнатура, обрыв записи, $access_result и отказ замены."

step=К11
session 0 "$password" 2 0
contains 'Утро | 120'
ok 'После выхода и повторного входа каталог прочитан.'

step=К12
session 0 "$password" 2 9 1 10 11 Утро 0
contains 'Создан composition.mid'
contains 'Отобрано записей: 1'
require cmp -s composition.mid "$examples/composition.mid"
cp composition.mid morning.mid
session 0 "$password" 11 Вечер 0
contains 'Создан composition.mid, тактов: 8'
require cmp -s composition.mid "$examples/evening.mid"
session 0 "$password" 11 Утро 0
require cmp -s composition.mid morning.mid
ok 'MIDI для до мажора и ля минора побайтно совпали с образцами. Повторный экспорт совпал.'
