#include "forms.hpp"
#include <QApplication>
#include <QHeaderView>
#include <QTableWidget>
#include <QFileDialog>
#include <QTemporaryDir>
#include <QProcess>
#include <QPainter>
#include <QSaveFile>
#include <sys/file.h>
#include <unistd.h>

class Roll : public QWidget {
  public:
    std::vector<int> notes;
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#19243b"));
        p.setPen(QColor("#aebed9"));
        if (notes.empty()) {
            p.drawText(rect(), Qt::AlignCenter, "Выберите композицию и нажмите «Сгенерировать»");
            return;
        }
        double step = (width() - 54.0) / notes.size();
        double dy = (height() - 22.0) / 16;
        for (int i = 0; i <= 15; ++i) {
            int y = 8 + i * dy;
            p.setPen(QColor("#30405b"));
            p.drawLine(44, y, width() - 10, y);
            if (i % 4 == 0) {
                p.setPen(QColor("#b2c7df"));
                p.drawText(10, y + 9, QString::number(72 - i));
            }
        }
        for (size_t i = 0; i < notes.size(); ++i) {
            double x = 44 + i * step;
            if (i % 4 == 0) {
                p.setPen(QColor("#4d5f7c"));
                p.drawLine(x, 6, x, height() - 12);
            }
            p.fillRect(QRectF(x + 0.5, 8 + (72 - notes[i]) * dy, qMax(1., step - 1.5), dy),
                       QColor(i % 4 == 0 ? "#ffc77a" : "#65ddce"));
        }
    }
};

class Window : public QWidget {
    QTemporaryDir temp;
    QProcess player;
    QTableWidget *grid = new QTableWidget(0, 5);
    QLineEdit *search = new QLineEdit;
    QSpinBox *low = spinner(40, 240, 40), *high = spinner(40, 240, 240);
    QComboBox *tone = new QComboBox, *order = new QComboBox;
    QLabel *status = new QLabel, *track = new QLabel;
    Roll *roll = new Roll;
    bool subset = false;
    QString file() const { return temp.filePath("preview.mid"); }

    void button(QHBoxLayout *row, QString label, std::function<void()> action,
                bool primary = false) {
        auto b = new QPushButton(label);
        if (primary)
            b->setObjectName("primary");
        row->addWidget(b);
        connect(b, &QPushButton::clicked, this, [this, action] {
            try {
                action();
            } catch (const std::exception &e) {
                QMessageBox::warning(this, "MusicIS", e.what());
            }
        });
    }
    void reset() {
        low->setValue(40);
        high->setValue(240);
        order->setCurrentIndex(0);
        search->clear();
    }
    void clearPreview() {
        if (player.state() != QProcess::NotRunning) {
            player.kill();
            player.waitForFinished(1000);
        }
        roll->notes.clear();
        roll->update();
        track->setText("Мелодия");
    }
    Song selected() {
        int i = grid->currentRow();
        if (i < 0)
            throw std::runtime_error("Сначала выберите строку.");
        auto cell = [&](int c) { return grid->item(i, c)->text(); };
        return {cell(0).toStdString(), cell(1).toInt(), keys.indexOf(cell(2)) == 0 ? 1 : 2,
                cell(3).toInt(), cell(4).toInt()};
    }
    void refresh(bool second = false, QString focus = {}) {
        if (low->value() > high->value())
            throw std::runtime_error("Проверьте границы темпа.");
        clearPreview();
        grid->setRowCount(0);
        subset = second;
        auto path = second ? selection : catalog;
        if (!QFile::exists(path)) {
            status->setText(second ? "Сначала выполните отбор."
                                   : "Нажмите «Создать каталог» для начала работы.");
            return;
        }
        int index = 0;
        auto showSong = [&](const Song &s) {
            QString title = QString::fromStdString(s.title);
            if ((!search->text().isEmpty() && title != search->text()) || s.bpm < low->value() ||
                s.bpm > high->value())
                return;
            int row = grid->rowCount();
            if (title == focus)
                index = row;
            grid->insertRow(row);
            QStringList cells{title, QString::number(s.bpm), keys[s.key - 1],
                              QString::number(s.bars), QString::number(s.seed)};
            for (int j = 0; j < 5; ++j)
                grid->setItem(row, j, new QTableWidgetItem(cells[j]));
        };
        int mode = order->currentIndex();
        try {
            if (!second && mode) {
                for (const auto &s : sortedCatalog(mode < 3, mode % 2))
                    showSong(s);
            } else
                scan(path, showSong);
        } catch (...) {
            grid->setRowCount(0);
            status->setText("Не удалось открыть список.");
            throw;
        }
        if (grid->rowCount())
            grid->selectRow(index);
        status->setText(
            QString(second ? "Отбор   /   selection.bin" : "Каталог   /   catalog.bin") +
            "      •      " +
            (grid->rowCount()
                 ? QString("Записей: %1").arg(grid->rowCount())
                 : (search->text().isEmpty() && low->value() == 40 && high->value() == 240
                        ? "Список пуст"
                        : "Совпадений нет")));
    }
    void change(int operation) {
        if (subset)
            throw std::runtime_error("Для изменения откройте исходный каталог.");
        if (!QFile::exists(catalog))
            throw std::runtime_error("Создайте каталог.");
        Song song = operation == 0 ? Song{} : selected();
        if (operation == 2) {
            QMessageBox box(QMessageBox::Question, "Удаление",
                            "Удалить «" + QString::fromStdString(song.title) + "»?",
                            QMessageBox::NoButton, this);
            box.setTextFormat(Qt::PlainText);
            auto yes = box.addButton("Удалить", QMessageBox::DestructiveRole);
            box.setDefaultButton(box.addButton("Отмена", QMessageBox::RejectRole));
            box.exec();
            if (box.clickedButton() != yes)
                return;
            updateCatalog(song.title, nullptr);
        } else if (!editSong(this, song))
            return;
        reset();
        refresh(false, QString::fromStdString(song.title));
    }
    void compose() {
        auto s = selected();
        clearPreview();
        if (!temp.isValid())
            throw std::runtime_error("Нет временной папки.");
        roll->notes = generate(s, file().toStdString());
        roll->update();
        track->setText(QString("%1    /    %2 BPM    /    %3 с")
                           .arg(QString::fromStdString(s.title))
                           .arg(s.bpm)
                           .arg(240. * s.bars / s.bpm, 0, 'f', 1));
    }
    void ready() {
        if (roll->notes.empty())
            throw std::runtime_error("Сначала сгенерируйте мелодию.");
    }
    void save() {
        ready();
        QString path =
            QFileDialog::getSaveFileName(this, "Сохранить MIDI", "composition.mid", "MIDI (*.mid)");
        if (path.isEmpty())
            return;
        if (!path.endsWith(".mid", Qt::CaseInsensitive))
            throw std::runtime_error("Укажите расширение .mid.");
        QFile in(file());
        QSaveFile out(path);
        if (!in.open(QIODevice::ReadOnly) || !out.open(QIODevice::WriteOnly) ||
            out.write(in.readAll()) != in.size() || in.error() != QFile::NoError || !out.commit())
            throw std::runtime_error("Не удалось сохранить MIDI.");
        status->setText("Сохранено   /   " + path);
    }

  public:
    Window() {
        setWindowTitle("MusicIS — Генератор музыкальных композиций");
        resize(942, 650);
        auto layout = new QVBoxLayout(this);
        layout->setContentsMargins(22, 16, 22, 16);
        layout->setSpacing(10);
        auto line = [&] {
            auto row = new QHBoxLayout;
            layout->addLayout(row);
            return row;
        };
        auto top = line();
        top->addWidget(new QLabel(
            "<b style='font-size:23px;color:#08776b'>♫ MusicIS</b>      Музыкальные композиции"));
        top->addStretch();
        button(top, "Создать каталог", [this] {
            if (QFile::exists(catalog))
                throw std::runtime_error("Каталог уже существует.");
            writeCatalog(catalog, [](std::ostream &) {});
            reset();
            refresh();
        });
        button(top, "Выход", [this] { close(); });
        auto row = line();
        button(row, "Каталог", [this] {
            reset();
            refresh();
        });
        button(row, "+ Добавить", [this] { change(0); }, true);
        button(row, "Изменить", [this] { change(1); });
        button(row, "Удалить", [this] { change(2); });
        row->addStretch();
        tone->addItems(keys);
        row->addWidget(tone);
        button(row, "Отобрать в файл", [this] {
            selectByKey(tone->currentIndex() + 1);
            reset();
            refresh(true);
        });
        button(row, "Открыть отбор", [this] {
            reset();
            refresh(true);
        });
        auto filters = line();
        search->setPlaceholderText("Точное название");
        filters->addWidget(search);
        filters->addWidget(new QLabel("Темп"));
        filters->addWidget(low);
        filters->addWidget(new QLabel("—"));
        filters->addWidget(high);
        order->addItems({"Порядок файла", "Название ↑", "Название ↓", "Темп ↑", "Темп ↓"});
        filters->addWidget(order);
        button(filters, "Применить", [this] {
            if (subset && order->currentIndex())
                throw std::runtime_error("Сортировка доступна в исходном каталоге.");
            refresh(subset);
        });
        button(filters, "Сбросить", [this] {
            reset();
            refresh(subset);
        });
        grid->setHorizontalHeaderLabels(
            {"Композиция", "Темп, BPM", "Тональность", "Такты", "Начальное число"});
        grid->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        grid->verticalHeader()->hide();
        grid->setSelectionBehavior(QAbstractItemView::SelectRows);
        grid->setSelectionMode(QAbstractItemView::SingleSelection);
        grid->setEditTriggers(QAbstractItemView::NoEditTriggers);
        grid->setShowGrid(false);
        grid->setAlternatingRowColors(true);
        layout->addWidget(grid, 1);
        status->setTextFormat(Qt::PlainText);
        layout->addWidget(status);
        track->setTextFormat(Qt::PlainText);
        track->setStyleSheet("font-weight:bold;font-size:16px");
        layout->addWidget(track);
        roll->setFixedHeight(146);
        layout->addWidget(roll);
        auto controls = line();
        button(controls, "Сгенерировать", [this] { compose(); }, true);
        button(controls, "▶  Слушать", [this] {
            ready();
            if (player.state() == QProcess::NotRunning)
                player.start("timidity", {file()});
        });
        button(controls, "■  Стоп", [this] { player.kill(); });
        controls->addStretch();
        button(controls, "Сохранить MIDI…", [this] { save(); });
        connect(grid, &QTableWidget::currentCellChanged, this, [this] { clearPreview(); });
        connect(&player, &QProcess::started, this, [this] { status->setText("Воспроизведение…"); });
        connect(&player, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            if (e == QProcess::FailedToStart)
                status->setText("Установите timidity и банк звуков.");
        });
        connect(&player, &QProcess::finished, this, [this](int code, QProcess::ExitStatus how) {
            status->setText(code && how == QProcess::NormalExit
                                ? "Проверьте звуковое устройство и настройки TiMidity++."
                                : "Воспроизведение завершено.");
        });
        try {
            refresh();
        } catch (const std::exception &e) {
            status->setText(e.what());
        }
    }
    ~Window() override { clearPreview(); }
};

static void style(QApplication &app) {
    app.setStyle("Fusion");
    app.setStyleSheet(R"(
        QWidget {font:14px 'DejaVu Sans'; color:#192942; background:#f3f6fa;}
        QLineEdit,QPushButton {background:white;border:1px solid #cbd6e3;
            border-radius:6px; padding:7px 10px; min-height:18px;}
        QSpinBox,QComboBox {min-height:32px;min-width:78px;background:white;}
        QPushButton:hover {background:#dcefe9;}
        QPushButton#primary {background:#08786e;color:white;border:1px solid #08786e;}
        QPushButton#primary:hover {background:#095e58;}
        QTableWidget {background:white;alternate-background-color:#f8fafc;border:1px solid #d5dfeb;
            selection-background-color:#c8eee7;selection-color:#124c47;}
        QHeaderView::section {background:#263751;color:white;padding:8px;border:0;}
        QTableWidget::item {padding-left:9px;}
    )");
}

#ifndef MUSICIS_TEST
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    style(app);
    int lock = open(".music.lock", O_CREAT | O_RDWR, 0600);
    if (lock < 0 || flock(lock, LOCK_EX | LOCK_NB) != 0) {
        QMessageBox::warning(nullptr, "MusicIS", "Папка недоступна или занята другим экземпляром.");
        return 1;
    }
    try {
        if (!signIn())
            return 1;
        Window window;
        window.show();
        return app.exec();
    } catch (const std::exception &e) {
        QMessageBox::critical(nullptr, "MusicIS", e.what());
        return 1;
    }
}
#endif
