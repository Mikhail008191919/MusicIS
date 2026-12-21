#pragma once
#include "music.hpp"
#include <QDialog>
#include <QFormLayout>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QFile>
#include <QMessageBox>
#include <stdexcept>

inline const QStringList keys{"До мажор", "Ля минор"};

inline QSpinBox *spinner(int from, int to, int value) {
    auto field = new QSpinBox;
    field->setRange(from, to);
    field->setValue(value);
    return field;
}

inline void actions(QDialog &dialog, QFormLayout *form, QString text) {
    auto buttons = new QHBoxLayout;
    auto cancel = new QPushButton("Отмена");
    auto ok = new QPushButton(text);
    ok->setObjectName("primary");
    ok->setDefault(true);
    buttons->addWidget(cancel);
    buttons->addWidget(ok);
    form->addRow(buttons);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    QObject::connect(ok, &QPushButton::clicked, &dialog, &QDialog::accept);
}

inline bool signIn() {
    struct Cancel {};
    try {
        bool ok = login([](const char *prompt) {
            QDialog dialog;
            dialog.setWindowTitle("MusicIS");
            dialog.setMinimumWidth(420);
            auto form = new QFormLayout(&dialog);
            form->setContentsMargins(26, 24, 26, 24);
            form->setSpacing(14);
            form->addRow(new QLabel("<b>MusicIS</b>  /  Генератор музыкальных композиций"));
            form->addRow(new QLabel(QString::fromUtf8(prompt)));
            auto input = new QLineEdit;
            input->setEchoMode(QLineEdit::Password);
            form->addRow(input);
            actions(dialog, form, "Продолжить");
            if (!dialog.exec())
                throw Cancel{};
            return input->text().toStdString();
        });
        if (!ok)
            QMessageBox::warning(nullptr, "MusicIS",
                                 "Вход отклонён. Проверьте пароль и его подтверждение.\nДопустимы "
                                 "8–128 печатных символов ASCII.");
        return ok;
    } catch (Cancel &) {
        return false;
    }
}

inline bool editSong(QWidget *parent, Song &song) {
    QDialog dialog(parent);
    bool adding = song.title.empty();
    dialog.setWindowTitle(adding ? "Добавление" : "Изменение");
    dialog.setMinimumWidth(420);
    auto form = new QFormLayout(&dialog);
    form->setContentsMargins(22, 20, 22, 20);
    form->setSpacing(12);
    form->addRow(new QLabel(adding ? "<b>Новая композиция</b>" : "<b>Параметры композиции</b>"));
    auto name = new QLineEdit(QString::fromStdString(song.title));
    name->setPlaceholderText("До 100 байт UTF-8");
    auto tempo = spinner(40, 240, song.bpm);
    auto key = new QComboBox;
    key->addItems(keys);
    key->setCurrentIndex(song.key - 1);
    auto bars = spinner(1, 64, song.bars);
    auto seed = spinner(0, 65535, song.seed);
    form->addRow("Название", name);
    form->addRow("Темп (40–240)", tempo);
    form->addRow("Тональность", key);
    form->addRow("Такты (1–64)", bars);
    form->addRow("Число (0–65535)", seed);
    actions(dialog, form, "Сохранить");
    while (dialog.exec()) {
        Song next{name->text().toStdString(), tempo->value(), key->currentIndex() + 1,
                  bars->value(), seed->value()};
        try {
            validate(next);
        } catch (const std::exception &e) {
            QMessageBox::warning(parent, "Название", e.what());
            continue;
        }
        Song other;
        if (next.title != song.title && lookup(next.title, other)) {
            QMessageBox::warning(parent, "Название", "Название уже занято.");
            continue;
        }
        updateCatalog(song.title, &next);
        song = next;
        return true;
    }
    return false;
}
