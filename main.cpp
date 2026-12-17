#include <QApplication>
#include <QFont>
#include "pricewidget.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);

    // Enable high-DPI scaling (relevant for Qt 5; enabled by default in Qt 6)
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif

    // Set a clean default font
    QFont defaultFont("Segoe UI", 9);
    QApplication::setFont(defaultFont);

    // Instantiate and show our price widget
    PriceWidget widget;
    widget.show();


    return app.exec();
}
