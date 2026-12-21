#define MUSICIS_TEST
#include "../gui/window.cpp"
#include <QDir>
#include <QTimer>
#include <cassert>

static void click(QWidget &window, QString label) {
    for (auto button : window.findChildren<QPushButton *>()) {
        if (button->text() == label) {
            button->click();
            return;
        }
    }
    qFatal("Кнопка не найдена");
}

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    style(app);
    QTemporaryDir work;
    if (!work.isValid() || !QDir::setCurrent(work.path()))
        return 1;

    QTimer input;
    QObject::connect(&input, &QTimer::timeout, [] {
        auto dialog = dynamic_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            return;
        auto field = dialog->findChild<QLineEdit *>();
        if (!field)
            qFatal("Ошибка при входе");
        field->setText("TestMusic26");
        dialog->accept();
    });
    input.start(50);
    if (!signIn())
        return 1;
    input.stop();

    Window window;
    window.show();
    click(window, "Создать каталог");
    QTimer::singleShot(50, [] {
        auto dialog = QApplication::activeModalWidget();
        dialog->findChild<QLineEdit *>()->setText("Утро");
        dialog->findChildren<QSpinBox *>().last()->setValue(7);
        click(*dialog, "Сохранить");
    });
    click(window, "+ Добавить");
    auto grid = window.findChild<QTableWidget *>();
    assert(grid->rowCount() == 1);
    click(window, "Сгенерировать");
    Roll *roll = nullptr;
    for (auto child : window.children())
        if (auto view = dynamic_cast<Roll *>(child))
            roll = view;
    assert(roll && roll->notes == std::vector<int>({60, 69, 71, 71, 65, 62, 62, 67, 67, 71, 62, 65,
                                                    60, 65, 65, 60}));
    click(window, "Отобрать в файл");
    click(window, "Открыть отбор");
    assert(grid->rowCount() == 1 && grid->item(0, 0)->text() == "Утро");
    click(window, "Каталог");
    window.findChild<QLineEdit *>()->setText("утро");
    click(window, "Применить");
    assert(grid->rowCount() == 0);
    click(window, "Сбросить");
    assert(grid->rowCount() == 1);
    qInfo("Проверка окна MusicIS пройдена.");
}
